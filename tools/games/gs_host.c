#include "gs_host.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <zlib.h>

#include "fonts/fonts.h"
#include "gs_port.h"

enum {
    PATH_MAX_BYTES = 1024,
    LINE_BYTES = 256,
    LZW_CODES = 4096,
    HOST_SEED = 1
};

typedef struct Host {
    const GsGame *game;
    char card[PATH_MAX_BYTES];
    uint32_t period_us;
    bool dark;
    bool quit;
    bool open;
    GsHostStats stats;
    FILE *gif;
    int gif_every;
    uint32_t gif_frames;
    uint32_t gif_due_us;
    bool gif_first;
} Host;

static Host host;
static GsColor screen[GS_W * GS_H];
static GsColor shown[GS_W * GS_H];
static uint16_t lzw_next[LZW_CODES][256];
static int16_t palette_index[65536];

static void card_path(char *out, const char *path)
{
    snprintf(out, PATH_MAX_BYTES, "%s%s", host.card, path);
}

void gs_port_write(int x, int y, int w, int h, const GsColor *pixels)
{
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > GS_W || y + h > GS_H) {
        fprintf(stderr, "gs_host: write outside the screen %d,%d %dx%d\n", x, y, w, h);
        abort();
    }
    for (int row = 0; row < h; row++) {
        memcpy(&screen[(y + row) * GS_W + x], &pixels[row * w], (size_t)w * sizeof(GsColor));
    }
    host.stats.writes++;
    host.stats.pixels += (uint32_t)(w * h);
    host.stats.frame_pixels += (uint32_t)(w * h);
}

uint32_t gs_port_size(const char *path)
{
    char full[PATH_MAX_BYTES];
    card_path(full, path);
    struct stat info;
    return stat(full, &info) == 0 && S_ISREG(info.st_mode) ? (uint32_t)info.st_size : 0;
}

bool gs_port_read(const char *path, uint32_t offset, void *buffer, uint32_t length)
{
    char full[PATH_MAX_BYTES];
    card_path(full, path);
    FILE *file = fopen(full, "rb");
    if (file == NULL) {
        return false;
    }
    bool read = fseek(file, (long)offset, SEEK_SET) == 0 && fread(buffer, 1, length, file) == length;
    fclose(file);
    return read;
}

static bool make_parents(char *full)
{
    for (char *slash = strchr(full + 1, '/'); slash != NULL; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        bool made = mkdir(full, 0755) == 0 || errno == EEXIST;
        *slash = '/';
        if (!made) {
            return false;
        }
    }
    return true;
}

bool gs_port_save(const char *path, const void *bytes, uint32_t length)
{
    char full[PATH_MAX_BYTES];
    card_path(full, path);
    uint32_t size = gs_port_size(path);
    FILE *file;
    if (size == 0) {
        if (!make_parents(full) || (file = fopen(full, "wb")) == NULL) {
            return false;
        }
    } else if (size < length || (file = fopen(full, "r+b")) == NULL) {
        return false;
    }
    bool written = fwrite(bytes, 1, length, file) == length;
    return fclose(file) == 0 && written;
}

static void capture(void);

void gs_host_open(const GsGame *game, const char *id, const char *card)
{
    gs_host_gif_end();
    host = (Host){.game = game, .open = true};
    snprintf(host.card, sizeof host.card, "%s", card != NULL ? card : ".");
    memset(screen, 0, sizeof screen);
    host.period_us = 1000000u / (game->fps != 0 ? game->fps : GS_DEFAULT_FPS);
    const char *language = getenv("GS_LANG");
    gs_core_set_italian(language != NULL && strcmp(language, "it") == 0);
    gs_core_open(game, id, &FONT_INTER_REGULAR_12, &FONT_INTER_SEMIBOLD_16, HOST_SEED);
}

void gs_host_frames(int count)
{
    for (int i = 0; i < count && host.open && !host.quit; i++) {
        host.stats.frame_pixels = 0;
        if (!host.dark) {
            gs_core_tick(host.period_us);
        }
        if (gs_core_quit_requested()) {
            gs_host_close();
        }
        capture();
    }
}

void gs_host_key(uint8_t button, bool pressed)
{
    if (host.open && !host.dark) {
        gs_core_key(button, pressed);
    }
}

void gs_host_tap(uint8_t button)
{
    gs_host_key(button, true);
    gs_host_frames(2);
    gs_host_key(button, false);
}

void gs_host_wheel(int32_t counts)
{
    if (host.open && !host.dark) {
        gs_core_wheel(counts);
    }
}

bool gs_host_power(void)
{
    if (host.open && !host.dark && gs_core_power()) {
        gs_host_close();
    }
    return host.quit;
}

void gs_host_sleep(void)
{
    if (host.open && !host.dark) {
        host.dark = true;
        gs_core_sleep();
    }
}

void gs_host_wake(void)
{
    if (host.open && host.dark) {
        host.dark = false;
        gs_core_wake();
    }
}

bool gs_host_quit(void)
{
    return host.quit;
}

void gs_host_close(void)
{
    if (host.open && !host.quit) {
        host.quit = true;
        gs_core_leave();
    }
}

GsColor gs_host_pixel(int x, int y)
{
    return x >= 0 && y >= 0 && x < GS_W && y < GS_H ? screen[y * GS_W + x] : 0;
}

const GsColor *gs_host_screen(void)
{
    return screen;
}

GsHostStats gs_host_stats(void)
{
    return host.stats;
}

int32_t gs_host_sample(void)
{
    return gs_core_sample();
}

static void rgb(GsColor color, uint8_t *out)
{
    out[0] = (uint8_t)((color >> 11) << 3 | (color >> 13));
    out[1] = (uint8_t)(((color >> 5) & 63) << 2 | ((color >> 9) & 3));
    out[2] = (uint8_t)((color & 31) << 3 | ((color >> 2) & 7));
}

static void put32(uint8_t *out, uint32_t value)
{
    out[0] = (uint8_t)(value >> 24);
    out[1] = (uint8_t)(value >> 16);
    out[2] = (uint8_t)(value >> 8);
    out[3] = (uint8_t)value;
}

static void png_chunk(FILE *file, const char *type, const uint8_t *data, uint32_t length)
{
    uint8_t head[8];
    put32(head, length);
    memcpy(head + 4, type, 4);
    fwrite(head, 1, 8, file);
    fwrite(data, 1, length, file);
    uLong crc = crc32(0, head + 4, 4);
    crc = crc32(crc, data, (uInt)length);
    uint8_t tail[4];
    put32(tail, (uint32_t)crc);
    fwrite(tail, 1, 4, file);
}

bool gs_host_png(const char *path)
{
    static uint8_t raw[GS_H * (GS_W * 3 + 1)];
    static uint8_t packed[GS_H * (GS_W * 3 + 1) + 1024];
    for (int y = 0; y < GS_H; y++) {
        uint8_t *row = &raw[y * (GS_W * 3 + 1)];
        row[0] = 0;
        for (int x = 0; x < GS_W; x++) {
            rgb(screen[y * GS_W + x], &row[1 + x * 3]);
        }
    }
    uLongf size = sizeof packed;
    if (compress2(packed, &size, raw, sizeof raw, 9) != Z_OK) {
        return false;
    }
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return false;
    }
    static const uint8_t SIGNATURE[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    uint8_t header[13] = {0};
    put32(header, GS_W);
    put32(header + 4, GS_H);
    header[8] = 8;
    header[9] = 2;
    fwrite(SIGNATURE, 1, 8, file);
    png_chunk(file, "IHDR", header, 13);
    png_chunk(file, "IDAT", packed, (uint32_t)size);
    png_chunk(file, "IEND", NULL, 0);
    return fclose(file) == 0;
}

typedef struct Bits {
    FILE *file;
    uint8_t block[256];
    int length;
    uint32_t value;
    int count;
} Bits;

static void bits_byte(Bits *bits, uint8_t byte)
{
    bits->block[1 + bits->length++] = byte;
    if (bits->length == 255) {
        bits->block[0] = 255;
        fwrite(bits->block, 1, 256, bits->file);
        bits->length = 0;
    }
}

static void bits_put(Bits *bits, uint32_t code, int size)
{
    bits->value |= code << bits->count;
    bits->count += size;
    while (bits->count >= 8) {
        bits_byte(bits, (uint8_t)bits->value);
        bits->value >>= 8;
        bits->count -= 8;
    }
}

static void bits_finish(Bits *bits)
{
    if (bits->count > 0) {
        bits_byte(bits, (uint8_t)bits->value);
    }
    if (bits->length > 0) {
        bits->block[0] = (uint8_t)bits->length;
        fwrite(bits->block, 1, (size_t)bits->length + 1, bits->file);
    }
    fputc(0, bits->file);
}

static void lzw(FILE *file, const uint8_t *indices, int count)
{
    enum { MIN_CODE = 8, CLEAR = 256 };
    Bits bits = {.file = file};
    fputc(MIN_CODE, file);
    memset(lzw_next, 0, sizeof lzw_next);
    int size = MIN_CODE + 1;
    int max_code = CLEAR + 1;
    bits_put(&bits, CLEAR, size);
    int current = -1;
    for (int i = 0; i < count; i++) {
        uint8_t index = indices[i];
        if (current < 0) {
            current = index;
        } else if (lzw_next[current][index] != 0) {
            current = lzw_next[current][index];
        } else {
            bits_put(&bits, (uint32_t)current, size);
            lzw_next[current][index] = (uint16_t)++max_code;
            if (max_code >= (1 << size)) {
                size++;
            }
            if (max_code == LZW_CODES - 1) {
                bits_put(&bits, CLEAR, size);
                memset(lzw_next, 0, sizeof lzw_next);
                size = MIN_CODE + 1;
                max_code = CLEAR + 1;
            }
            current = index;
        }
    }
    bits_put(&bits, (uint32_t)current, size);
    bits_put(&bits, CLEAR, size);
    bits_put(&bits, CLEAR + 1, MIN_CODE + 1);
    bits_finish(&bits);
}

static void put16(FILE *file, int value)
{
    fputc(value & 255, file);
    fputc((value >> 8) & 255, file);
}

static void gif_frame(void)
{
    static uint8_t indices[GS_W * GS_H];
    static GsColor colors[256];
    int x0 = GS_W, y0 = GS_H, x1 = -1, y1 = -1;
    for (int y = 0; y < GS_H; y++) {
        for (int x = 0; x < GS_W; x++) {
            if (host.gif_first || screen[y * GS_W + x] != shown[y * GS_W + x]) {
                x0 = x < x0 ? x : x0;
                x1 = x > x1 ? x : x1;
                y0 = y < y0 ? y : y0;
                y1 = y > y1 ? y : y1;
            }
        }
    }
    host.gif_first = false;
    if (x1 < 0) {
        x0 = x1 = y0 = y1 = 0;
    }
    int w = x1 - x0 + 1;
    int h = y1 - y0 + 1;
    memset(palette_index, -1, sizeof palette_index);
    int used = 0;
    bool reduced = false;
    for (int y = y0; y <= y1 && !reduced; y++) {
        for (int x = x0; x <= x1; x++) {
            GsColor color = screen[y * GS_W + x];
            if (palette_index[color] < 0) {
                if (used == 256) {
                    reduced = true;
                    break;
                }
                colors[used] = color;
                palette_index[color] = (int16_t)used++;
            }
        }
    }
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            GsColor color = screen[y * GS_W + x];
            shown[y * GS_W + x] = color;
            indices[(y - y0) * w + (x - x0)] =
                reduced ? (uint8_t)((color >> 13) << 5 | ((color >> 8) & 7) << 2 | ((color >> 3) & 3))
                        : (uint8_t)palette_index[color];
        }
    }
    host.gif_due_us += host.period_us * (uint32_t)host.gif_every;
    int delay = (int)(host.gif_due_us / 10000u);
    host.gif_due_us -= (uint32_t)delay * 10000u;
    FILE *file = host.gif;
    fputc(0x21, file);
    fputc(0xF9, file);
    fputc(4, file);
    fputc(0x04, file);
    put16(file, delay);
    fputc(0, file);
    fputc(0, file);
    fputc(0x2C, file);
    put16(file, x0);
    put16(file, y0);
    put16(file, w);
    put16(file, h);
    fputc(0x87, file);
    for (int i = 0; i < 256; i++) {
        uint8_t entry[3] = {0, 0, 0};
        if (reduced) {
            entry[0] = (uint8_t)((i >> 5) * 255 / 7);
            entry[1] = (uint8_t)(((i >> 2) & 7) * 255 / 7);
            entry[2] = (uint8_t)((i & 3) * 255 / 3);
        } else if (i < used) {
            rgb(colors[i], entry);
        }
        fwrite(entry, 1, 3, file);
    }
    lzw(file, indices, w * h);
}

static void capture(void)
{
    if (host.gif != NULL && host.gif_frames++ % (uint32_t)host.gif_every == 0) {
        gif_frame();
    }
}

bool gs_host_gif_begin(const char *path, int every)
{
    gs_host_gif_end();
    host.gif = fopen(path, "wb");
    if (host.gif == NULL) {
        return false;
    }
    host.gif_every = every > 0 ? every : 1;
    host.gif_frames = 0;
    host.gif_due_us = 0;
    host.gif_first = true;
    fwrite("GIF89a", 1, 6, host.gif);
    put16(host.gif, GS_W);
    put16(host.gif, GS_H);
    fputc(0, host.gif);
    fputc(0, host.gif);
    fputc(0, host.gif);
    static const uint8_t LOOP[19] = {0x21, 0xFF, 0x0B, 'N', 'E', 'T', 'S', 'C', 'A', 'P',
                                     'E',  '2',  '.',  '0', 3,   1,   0,   0,   0};
    fwrite(LOOP, 1, sizeof LOOP, host.gif);
    return true;
}

void gs_host_gif_end(void)
{
    if (host.gif != NULL) {
        fputc(0x3B, host.gif);
        fclose(host.gif);
        host.gif = NULL;
    }
}

static uint8_t button_named(const char *name)
{
    if (strcmp(name, "ok") == 0) {
        return GS_BTN_OK;
    }
    if (strcmp(name, "up") == 0 || strcmp(name, "vol+") == 0) {
        return GS_BTN_UP;
    }
    if (strcmp(name, "down") == 0 || strcmp(name, "vol-") == 0) {
        return GS_BTN_DOWN;
    }
    return 0;
}

static bool run_line(const char *line, const char *out_dir)
{
    char command[32] = "";
    char word[200] = "";
    int number = 0;
    int fields = sscanf(line, "%31s %199s %d", command, word, &number);
    if (fields <= 0 || command[0] == '#') {
        return true;
    }
    char path[PATH_MAX_BYTES];
    uint8_t button = button_named(word);
    if (strcmp(command, "wait") == 0 && fields >= 2) {
        gs_host_frames(atoi(word));
    } else if (strcmp(command, "wheel") == 0 && fields >= 2) {
        gs_host_wheel(atoi(word));
    } else if (strcmp(command, "press") == 0 && button != 0) {
        gs_host_key(button, true);
    } else if (strcmp(command, "release") == 0 && button != 0) {
        gs_host_key(button, false);
    } else if (strcmp(command, "tap") == 0 && button != 0) {
        gs_host_tap(button);
    } else if (strcmp(command, "hold") == 0 && button != 0 && fields == 3) {
        gs_host_key(button, true);
        gs_host_frames(number);
        gs_host_key(button, false);
    } else if (strcmp(command, "power") == 0) {
        gs_host_power();
    } else if (strcmp(command, "sleep") == 0) {
        gs_host_sleep();
    } else if (strcmp(command, "wake") == 0) {
        gs_host_wake();
    } else if (strcmp(command, "png") == 0 && fields >= 2) {
        snprintf(path, sizeof path, "%s/%s", out_dir, word);
        if (!gs_host_png(path)) {
            fprintf(stderr, "gs_host: cannot write %s\n", path);
            return false;
        }
    } else if (strcmp(command, "gif") == 0 && fields >= 2) {
        if (strcmp(word, "stop") == 0) {
            gs_host_gif_end();
        } else {
            snprintf(path, sizeof path, "%s/%s", out_dir, word);
            if (!gs_host_gif_begin(path, fields == 3 ? number : 2)) {
                fprintf(stderr, "gs_host: cannot write %s\n", path);
                return false;
            }
        }
    } else {
        fprintf(stderr, "gs_host: cannot read script line: %s", line);
        return false;
    }
    return true;
}

int gs_host_run_script(const char *script_path, const char *out_dir)
{
    FILE *script = fopen(script_path, "r");
    if (script == NULL) {
        fprintf(stderr, "gs_host: cannot open %s\n", script_path);
        return 1;
    }
    char line[LINE_BYTES];
    bool ok = true;
    while (ok && fgets(line, sizeof line, script) != NULL) {
        ok = run_line(line, out_dir);
    }
    fclose(script);
    gs_host_gif_end();
    return ok ? 0 : 1;
}

#include <stddef.h>

#include "core/utf8.h"
#include "gfx/color.h"
#include "gs_port.h"

enum {
    BUTTONS = 3,
    FRAME_CAP_US = 100000,
    ID_CAPACITY = 16,
    VOLUME_LEVEL = 60,
    PANEL_W = 176,
    PANEL_H = 76
};

typedef struct GsVoice {
    uint32_t phase;
    uint32_t step;
    int32_t sweep;
    int32_t level;
    int32_t decay;
    uint32_t noise;
    uint8_t wave;
    volatile bool live;
} GsVoice;

typedef struct GsBox {
    int x;
    int y;
    int w;
    int h;
} GsBox;

typedef struct GsCore {
    const GsGame *game;
    const Font *fonts[2];
    char id[ID_CAPACITY];
    char path[GS_PATH_CAPACITY];
    uint32_t period_us;
    uint32_t due_us;
    uint32_t frame;
    uint32_t random;
    GsInput pending;
    uint8_t hold[BUTTONS];
    uint8_t hold_frames;
    uint8_t repaint;
    bool paused;
    bool panel_drawn;
    bool quit;
    bool sound_on;
    bool boxed;
    GsBox box;
    GsVoice voices[GS_VOICES];
} GsCore;

static GsCore gs;
static bool italian;
static GsColor pixels[GS_BOX_PIXELS];

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

static int max_int(int a, int b)
{
    return a > b ? a : b;
}

static GsBox clip_area(void)
{
    return gs.boxed ? gs.box : (GsBox){0, 0, GS_W, GS_H};
}

static GsBox clipped(int x, int y, int w, int h)
{
    GsBox area = clip_area();
    int left = max_int(x, area.x);
    int top = max_int(y, area.y);
    int right = min_int(x + w, area.x + area.w);
    int bottom = min_int(y + h, area.y + area.h);
    return (GsBox){left, top, right - left, bottom - top};
}

static GsColor *box_at(int x, int y)
{
    return &pixels[(y - gs.box.y) * gs.box.w + (x - gs.box.x)];
}

static void put_row(int x, int y, int w, const GsColor *source)
{
    if (gs.boxed) {
        GsColor *target = box_at(x, y);
        for (int i = 0; i < w; i++) {
            target[i] = source[i];
        }
    } else {
        gs_port_write(x, y, w, 1, source);
    }
}

void gs_fill(int x, int y, int w, int h, GsColor color)
{
    GsBox area = clipped(x, y, w, h);
    if (area.w <= 0 || area.h <= 0) {
        return;
    }
    if (gs.boxed) {
        for (int row = area.y; row < area.y + area.h; row++) {
            GsColor *target = box_at(area.x, row);
            for (int i = 0; i < area.w; i++) {
                target[i] = color;
            }
        }
        return;
    }
    int rows = min_int(GS_BOX_PIXELS / area.w, area.h);
    for (int i = 0; i < rows * area.w; i++) {
        pixels[i] = color;
    }
    for (int top = area.y; top < area.y + area.h; top += rows) {
        gs_port_write(area.x, top, area.w, min_int(rows, area.y + area.h - top), pixels);
    }
}

void gs_clear(GsColor color)
{
    gs_fill(0, 0, GS_W, GS_H, color);
}

void gs_pixel(int x, int y, GsColor color)
{
    gs_fill(x, y, 1, 1, color);
}

void gs_line(int x0, int y0, int x1, int y1, GsColor color)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    int run = x0;
    for (;;) {
        bool last = x0 == x1 && y0 == y1;
        int twice = 2 * error;
        bool step_y = !last && twice <= dx;
        if (last || step_y) {
            gs_fill(min_int(run, x0), y0, (run > x0 ? run - x0 : x0 - run) + 1, 1, color);
        }
        if (last) {
            return;
        }
        if (twice >= dy) {
            error += dy;
            x0 += sx;
        }
        if (step_y) {
            error += dx;
            y0 += sy;
            run = x0;
        }
    }
}

void gs_circle(int cx, int cy, int r, GsColor color)
{
    int x = r;
    int y = 0;
    int error = 1 - r;
    while (x >= y) {
        const int points[8][2] = {{x, y}, {y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}};
        for (int i = 0; i < 8; i++) {
            gs_pixel(cx + points[i][0], cy + points[i][1], color);
        }
        y++;
        if (error < 0) {
            error += 2 * y + 1;
        } else {
            x--;
            error += 2 * (y - x) + 1;
        }
    }
}

void gs_disc(int cx, int cy, int r, GsColor color)
{
    int x = r;
    for (int y = 0; y <= r; y++) {
        while (x > 0 && x * x + y * y > r * r + r) {
            x--;
        }
        gs_fill(cx - x, cy + y, 2 * x + 1, 1, color);
        if (y > 0) {
            gs_fill(cx - x, cy - y, 2 * x + 1, 1, color);
        }
    }
}

static bool masked(const GsSprite *sprite, int x, int y)
{
    int stride = (sprite->w + 7) / 8;
    return (sprite->mask[y * stride + x / 8] & (0x80 >> (x % 8))) != 0;
}

void gs_sprite(const GsSprite *sprite, int x, int y)
{
    GsBox area = clipped(x, y, sprite->w, sprite->h);
    if (area.w <= 0 || area.h <= 0) {
        return;
    }
    if (sprite->mask == NULL && !gs.boxed && area.w == sprite->w) {
        gs_port_write(area.x, area.y, area.w, area.h, &sprite->pixels[(area.y - y) * sprite->w]);
        return;
    }
    for (int row = area.y; row < area.y + area.h; row++) {
        int sy = row - y;
        const GsColor *line = &sprite->pixels[sy * sprite->w];
        if (sprite->mask == NULL) {
            put_row(area.x, row, area.w, &line[area.x - x]);
            continue;
        }
        int sx = area.x - x;
        int end = sx + area.w;
        while (sx < end) {
            while (sx < end && !masked(sprite, sx, sy)) {
                sx++;
            }
            int start = sx;
            while (sx < end && masked(sprite, sx, sy)) {
                sx++;
            }
            if (sx > start) {
                put_row(x + start, row, sx - start, &line[start]);
            }
        }
    }
}

void gs_blit(int x, int y, int w, int h, const GsColor *source)
{
    GsSprite sprite = {(uint16_t)w, (uint16_t)h, source, NULL};
    gs_sprite(&sprite, x, y);
}

static const Font *font_of(int font)
{
    return gs.fonts[font & 1];
}

static int scale_of(int font)
{
    return 1 + (font >> 1);
}

int gs_text_width(const char *text, int font)
{
    int width = 0;
    const Font *face = font_of(font);
    for (uint32_t code = utf8_next(&text); code != 0; code = utf8_next(&text)) {
        const Glyph *glyph = font_find_glyph(face, code);
        width += glyph != NULL ? glyph->advance : 0;
    }
    return width * scale_of(font);
}

int gs_text_height(int font)
{
    return font_line_height(font_of(font)) * scale_of(font);
}

static void draw_glyphs(const char *text, int font, int x, int y, GsColor color, GsBox region,
                        GsBox clip)
{
    const Font *face = font_of(font);
    int scale = scale_of(font);
    int baseline = y + face->ascent * scale;
    for (uint32_t code = utf8_next(&text); code != 0; code = utf8_next(&text)) {
        const Glyph *glyph = font_find_glyph(face, code);
        if (glyph == NULL) {
            continue;
        }
        int left = x + glyph->left * scale;
        int top = baseline - glyph->top * scale;
        int x0 = max_int(left, clip.x);
        int x1 = min_int(left + glyph->width * scale, clip.x + clip.w);
        int y0 = max_int(top, clip.y);
        int y1 = min_int(top + glyph->height * scale, clip.y + clip.h);
        x += glyph->advance * scale;
        if (x0 >= x1 || y0 >= y1) {
            continue;
        }
        for (int py = y0; py < y1; py++) {
            GsColor *row = &pixels[(py - region.y) * region.w + (x0 - region.x)];
            for (int px = x0; px < x1; px++, row++) {
                uint8_t level = font_glyph_level(face, glyph, (px - left) / scale, (py - top) / scale);
                if (level > 0) {
                    *row = color_blend(*row, color, level);
                }
            }
        }
    }
}

int gs_text(int x, int y, const char *text, int font, GsColor color, int32_t bg)
{
    int w = gs_text_width(text, font);
    int h = gs_text_height(font);
    if (gs.boxed) {
        if (bg != GS_NONE) {
            gs_fill(x, y, w, h, (GsColor)bg);
        }
        GsBox area = clipped(x, y, w, h);
        if (area.w > 0 && area.h > 0) {
            draw_glyphs(text, font, x, y, color, gs.box, area);
        }
        return w;
    }
    GsBox area = clipped(x, y, w, h);
    if (area.w <= 0 || area.h <= 0) {
        return w;
    }
    GsColor back = bg == GS_NONE ? gs.game->background : (GsColor)bg;
    int rows = min_int(GS_BOX_PIXELS / area.w, area.h);
    for (int top = area.y; top < area.y + area.h; top += rows) {
        GsBox strip = {area.x, top, area.w, min_int(rows, area.y + area.h - top)};
        for (int i = 0; i < strip.w * strip.h; i++) {
            pixels[i] = back;
        }
        draw_glyphs(text, font, x, y, color, strip, strip);
        gs_port_write(strip.x, strip.y, strip.w, strip.h, pixels);
    }
    return w;
}

int gs_text_center(int y, const char *text, int font, GsColor color, int32_t bg)
{
    GsBox area = clip_area();
    int x = area.x + (area.w - gs_text_width(text, font)) / 2;
    gs_text(x, y, text, font, color, bg);
    return x;
}

bool gs_begin(int x, int y, int w, int h, int32_t bg)
{
    gs_end();
    GsBox area = clipped(x, y, w, h);
    if (area.w <= 0 || area.h <= 0 || area.w * area.h > GS_BOX_PIXELS) {
        return false;
    }
    gs.box = area;
    gs.boxed = true;
    if (bg != GS_NONE) {
        gs_fill(area.x, area.y, area.w, area.h, (GsColor)bg);
    }
    return true;
}

void gs_end(void)
{
    if (gs.boxed) {
        gs.boxed = false;
        gs_port_write(gs.box.x, gs.box.y, gs.box.w, gs.box.h, pixels);
    }
}

GsColor *gs_buffer(void)
{
    return pixels;
}

bool gs_box_area(int *x, int *y, int *w, int *h)
{
    if (!gs.boxed) {
        return false;
    }
    *x = gs.box.x;
    *y = gs.box.y;
    *w = gs.box.w;
    *h = gs.box.h;
    return true;
}

static uint32_t step_for(uint32_t hertz)
{
    return (uint32_t)(((uint64_t)hertz << 32) / GS_SAMPLE_RATE);
}

void gs_blip(uint16_t hertz, uint16_t ms, uint8_t wave, int16_t slide, uint8_t volume)
{
    if (!gs.sound_on || ms == 0 || volume == 0) {
        return;
    }
    GsVoice *voice = &gs.voices[0];
    for (int i = 0; i < GS_VOICES; i++) {
        if (!gs.voices[i].live) {
            voice = &gs.voices[i];
            break;
        }
        if (gs.voices[i].level < voice->level) {
            voice = &gs.voices[i];
        }
    }
    voice->live = false;
    uint32_t samples = (uint32_t)ms * (GS_SAMPLE_RATE / 1000);
    voice->phase = 0;
    voice->step = step_for(hertz);
    voice->sweep = slide * (int32_t)(step_for(100) / samples);
    voice->level = (int32_t)(volume > 100 ? 100 : volume) * VOLUME_LEVEL << 8;
    voice->decay = 65536 - (int32_t)(3u * 65536u / samples);
    voice->noise = 0x1234567u + hertz;
    voice->wave = wave;
    voice->live = true;
}

static int32_t voices_sample(void)
{
    int32_t mixed = 0;
    for (int i = 0; i < GS_VOICES; i++) {
        GsVoice *voice = &gs.voices[i];
        if (!voice->live) {
            continue;
        }
        voice->phase += voice->step;
        voice->step = (uint32_t)((int32_t)voice->step + voice->sweep);
        int32_t value;
        if (voice->wave == GS_WAVE_NOISE) {
            voice->noise = voice->noise * 1664525u + 1013904223u;
            value = (int32_t)(voice->noise >> 16) - 32768;
        } else if (voice->wave == GS_WAVE_TRIANGLE) {
            int32_t ramp = (int32_t)(voice->phase >> 16) - 32768;
            value = (ramp < 0 ? -ramp : ramp) * 2 - 32768;
        } else {
            value = (voice->phase & 0x80000000u) != 0 ? 32767 : -32768;
        }
        mixed += (value * (voice->level >> 8)) >> 15;
        voice->level = (int32_t)(((int64_t)voice->level * voice->decay) >> 16);
        if (voice->level < 256) {
            voice->live = false;
        }
    }
    return mixed;
}

int32_t gs_core_sample(void)
{
    if (gs.game == NULL) {
        return 0;
    }
    return gs.game->sample != NULL ? gs.game->sample() : voices_sample();
}

void gs_sound_enable(bool on)
{
    gs.sound_on = on;
    for (int i = 0; !on && i < GS_VOICES; i++) {
        gs.voices[i].live = false;
    }
}

bool gs_sound_enabled(void)
{
    return gs.sound_on;
}

uint32_t gs_ms(void)
{
    return (uint32_t)((uint64_t)gs.frame * gs.period_us / 1000u);
}

uint32_t gs_frame(void)
{
    return gs.frame;
}

void gs_seed(uint32_t seed)
{
    seed = (seed ^ (seed >> 16)) * 0x7FEB352Du;
    seed = (seed ^ (seed >> 15)) * 0x846CA68Bu;
    seed ^= seed >> 16;
    gs.random = seed != 0 ? seed : 0x9E3779B9u;
}

uint32_t gs_rand(void)
{
    uint32_t value = gs.random;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    gs.random = value;
    return value;
}

uint32_t gs_rand_below(uint32_t limit)
{
    return limit == 0 ? 0 : (uint32_t)(((uint64_t)gs_rand() * limit) >> 32);
}

static const char *file_path(const char *name)
{
    int at = 0;
    const char *parts[4] = {"/.echo/games/", gs.id, "/", name};
    for (int part = 0; part < 4; part++) {
        for (const char *c = parts[part]; *c != '\0'; c++) {
            if (at >= GS_PATH_CAPACITY - 1) {
                return NULL;
            }
            gs.path[at++] = *c;
        }
    }
    gs.path[at] = '\0';
    return gs.path;
}

uint32_t gs_file_size(const char *name)
{
    const char *path = file_path(name);
    return path != NULL ? gs_port_size(path) : 0;
}

bool gs_read(const char *name, uint32_t offset, void *buffer, uint32_t length)
{
    const char *path = file_path(name);
    return path != NULL && gs_port_read(path, offset, buffer, length);
}

bool gs_read_path(const char *path, uint32_t offset, void *buffer, uint32_t length)
{
    return gs_port_read(path, offset, buffer, length);
}

bool gs_write(const char *name, const void *bytes, uint32_t length)
{
    const char *path = file_path(name);
    return path != NULL && length > 0 && gs_port_save(path, bytes, length);
}

const char *gs_id(void)
{
    return gs.id;
}

void gs_redraw(void)
{
    gs.repaint = 1;
}

void gs_pause(void)
{
    if (!gs.paused) {
        gs.paused = true;
        gs.panel_drawn = false;
    }
}

bool gs_paused(void)
{
    return gs.paused;
}

void gs_core_set_italian(bool on)
{
    italian = on;
}

bool gs_italian(void)
{
    return italian;
}

const char *gs_tr(const char *english, const char *translated)
{
    return italian ? translated : english;
}

void gs_quit(void)
{
    gs.quit = true;
}

static void draw_panel(void)
{
    int x = (GS_W - PANEL_W) / 2;
    int y = (GS_H - PANEL_H) / 2;
    gs_fill(x, y, PANEL_W, PANEL_H, GS_RGB(255, 255, 255));
    gs_fill(x + 2, y + 2, PANEL_W - 4, PANEL_H - 4, GS_RGB(24, 24, 28));
    if (gs_begin(x + 4, y + 8, PANEL_W - 8, 24, GS_RGB(24, 24, 28))) {
        gs_text_center(y + 8, gs_tr("Paused", "Pausa"), GS_FONT_BIG, GS_RGB(255, 255, 255), GS_NONE);
        gs_end();
    }
    const char *const LINES[2] = {gs_tr("OK: resume", "OK: riprendi"), gs_tr("Power: quit", "Power: esci")};
    for (int i = 0; i < 2; i++) {
        if (gs_begin(x + 4, y + 38 + i * 16, PANEL_W - 8, 16, GS_RGB(24, 24, 28))) {
            gs_text_center(y + 38 + i * 16, LINES[i], GS_FONT_SMALL, GS_RGB(200, 200, 210), GS_NONE);
            gs_end();
        }
    }
    gs.panel_drawn = true;
}

void gs_core_open(const GsGame *game, const char *id, const Font *small, const Font *big,
                  uint32_t seed)
{
    gs = (GsCore){.game = game, .fonts = {small, big}, .sound_on = true};
    for (int i = 0; i < ID_CAPACITY - 1 && id[i] != '\0'; i++) {
        gs.id[i] = id[i];
    }
    uint32_t fps = game->fps != 0 ? game->fps : GS_DEFAULT_FPS;
    gs.period_us = 1000000u / fps;
    gs.hold_frames = (uint8_t)((GS_HOLD_MS * fps + 999u) / 1000u);
    gs_seed(seed);
    if (game->start != NULL) {
        game->start();
    }
    gs.repaint = GS_REPAINT_FRAMES;
}

void gs_core_key(uint8_t button, bool pressed)
{
    if (pressed) {
        gs.pending.down |= button;
        gs.pending.pressed |= button;
    } else {
        gs.pending.down = (uint8_t)(gs.pending.down & ~button);
        gs.pending.released |= button;
    }
}

void gs_core_wheel(int32_t counts)
{
    gs.pending.wheel += counts;
}

bool gs_core_power(void)
{
    if (gs.game->power != NULL) {
        return gs.game->power() || gs.quit;
    }
    if (gs.paused || gs.quit) {
        return true;
    }
    gs_pause();
    return false;
}

static void clear_edges(void)
{
    gs.pending.wheel = 0;
    gs.pending.pressed = 0;
    gs.pending.released = 0;
}

static void step(void)
{
    if (gs.repaint > 0) {
        gs.repaint--;
        if (gs.game->redraw != NULL) {
            gs.game->redraw();
        }
        gs.panel_drawn = false;
    }
    if (gs.paused) {
        if (!gs.panel_drawn) {
            draw_panel();
        }
        if ((gs.pending.pressed & GS_BTN_OK) != 0) {
            gs.paused = false;
            gs.repaint = 1;
        }
        clear_edges();
        return;
    }
    GsInput input = gs.pending;
    clear_edges();
    for (int i = 0; i < BUTTONS; i++) {
        uint8_t bit = (uint8_t)(1u << i);
        if ((input.down & bit) == 0) {
            gs.hold[i] = 0;
        } else if (gs.hold[i] < gs.hold_frames && ++gs.hold[i] == gs.hold_frames) {
            input.held |= bit;
        }
    }
    gs.frame++;
    input.frame = gs.frame;
    gs.game->frame(&input);
    gs_end();
}

void gs_core_tick(uint32_t elapsed_us)
{
    gs.due_us += elapsed_us < FRAME_CAP_US ? elapsed_us : FRAME_CAP_US;
    int runs = 0;
    while (gs.due_us >= gs.period_us) {
        gs.due_us -= gs.period_us;
        if (runs++ < GS_MAX_CATCH_UP) {
            step();
        }
    }
}

void gs_core_sleep(void)
{
    if (gs.game->leave != NULL) {
        gs.game->leave();
    }
    if (gs.game->power == NULL) {
        gs_pause();
    }
    gs.pending = (GsInput){0};
}

void gs_core_wake(void)
{
    gs.repaint = GS_REPAINT_FRAMES;
    gs.due_us = 0;
    gs.pending = (GsInput){0};
}

void gs_core_leave(void)
{
    gs_sound_enable(false);
    if (gs.game->leave != NULL) {
        gs.game->leave();
    }
}

bool gs_core_quit_requested(void)
{
    return gs.quit;
}

const Font *gs_core_font(int font)
{
    return font_of(font);
}

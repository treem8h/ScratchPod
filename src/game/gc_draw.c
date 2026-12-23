#include <string.h>

#include "gc_internal.h"
#include "gfx/color.h"
#include "gfx/text.h"

enum {
    BG_ROWS = GC_PALETTE,
    BG_OPS = (GC_PALETTE + GC_H) * 2,
    BG_ROOM = GC_BG_BYTES - BG_OPS,
    NO_SPRITE = 0xFFFF,
    DISC = 15,
    MINI = 9,
    TRACK_EDGE_Q4 = 160,
    TRACK_FLOOR_Q4 = 136,
    TRACK_SHINE_Q4 = 20,
    MERGE_SLACK = 96,
    SHORT_GUIDE = 96,
    DIRTY_CAPACITY = 48
};

enum {
    P_BG0,
    P_BG1,
    P_BG2,
    P_BG3,
    P_RING,
    P_HUD,
    P_HUD_LINE,
    P_EDGE,
    P_FLOOR,
    P_SHINE,
    P_HOLE_RIM,
    P_HOLE_MID,
    P_HOLE,
    P_PLATTER_RIM,
    P_PLATTER,
    P_PLATTER_LINE,
    P_COUNT
};

static const Color PROC_PALETTE[P_COUNT] = {
    COLOR_RGB(0x14, 0x15, 0x1B), COLOR_RGB(0x17, 0x18, 0x20), COLOR_RGB(0x1A, 0x1C, 0x25),
    COLOR_RGB(0x1D, 0x1F, 0x2B), COLOR_RGB(0x24, 0x27, 0x36), COLOR_RGB(0x0E, 0x0F, 0x14),
    COLOR_RGB(0x3B, 0x35, 0x48), COLOR_RGB(0x0B, 0x0B, 0x10), COLOR_RGB(0x2A, 0x26, 0x33),
    COLOR_RGB(0x3B, 0x35, 0x48), COLOR_RGB(0xB0, 0xB8, 0xC6), COLOR_RGB(0x5C, 0x64, 0x74),
    COLOR_RGB(0x05, 0x05, 0x07), COLOR_RGB(0x8A, 0x92, 0xA3), COLOR_RGB(0x1A, 0x1A, 0x1F),
    COLOR_RGB(0x2A, 0x2A, 0x33)};

static const uint8_t DISC_RGB[GC_COLORS][3] = {
    {240, 40, 60},  {255, 206, 30}, {40, 205, 85},  {30, 195, 245},
    {150, 85, 255}, {255, 95, 200}, {255, 140, 30}, {200, 205, 215}};

static const uint8_t BADGES[4][5] = {
    {0x1F, 0x0E, 0x04, 0x0E, 0x1F},
    {0x04, 0x0C, 0x1F, 0x0C, 0x04},
    {0x04, 0x04, 0x1B, 0x04, 0x04},
    {0x15, 0x0E, 0x1F, 0x0E, 0x15}};

static const char *const WORDS[2][6] = {{"", "33 RPM", "REWIND", "LASER", "BOOM", "GAP!"},
                                        {"", "33 GIRI", "INDIETRO", "LASER", "BOOM", "BUCO!"}};

uint16_t gc_bg[GC_BG_BYTES / 2];
static uint8_t sprite_mem[GC_SPRITE_BYTES];
static uint16_t sprite_off[GC_SPRITES];
static uint8_t draw_line[GC_W];
static int draw_line_next;
static uint8_t tile_line[GC_W];

static const Color WHITE = COLOR_RGB(0xF6, 0xF2, 0xE4);
static const Color INK = COLOR_RGB(0x12, 0x12, 0x1C);
static const Color GOLD = COLOR_RGB(0xFF, 0xCE, 0x1E);
static const Color CHROME = COLOR_RGB(0xB0, 0xB8, 0xC6);
static const Color CHROME_DARK = COLOR_RGB(0x5C, 0x64, 0x74);
static const Color RED = COLOR_RGB(0xFF, 0x3B, 0x30);
static const Color PANEL = COLOR_RGB(0x10, 0x10, 0x18);
static const Color PANEL_EDGE = COLOR_RGB(0x3B, 0x35, 0x48);

static uint8_t *bg_bytes(void)
{
    return (uint8_t *)gc_bg;
}

const uint16_t *gc_bg_palette(void)
{
    return gc_bg;
}

void gc_bg_row(int y, int x_end, uint8_t *line)
{
    const uint8_t *op = bg_bytes() + BG_OPS + gc_bg[BG_ROWS + y];
    int x = 0;
    while (x < x_end) {
        uint8_t code = *op++;
        if (code < 0x80) {
            line[x++] = code;
        } else if (code < 0xC0) {
            int end = x + (code & 0x3F) + 2;
            uint8_t color = *op++;
            end = end > GC_W ? GC_W : end;
            while (x < end) {
                line[x++] = color;
            }
        } else {
            x += (code & 0x3F) + 1;
        }
    }
}

bool gc_bg_valid(void)
{
    for (int y = 0; y < GC_H; y++) {
        uint32_t at = gc_bg[BG_ROWS + y];
        int x = 0;
        while (x < GC_W) {
            if (at + 2 > BG_ROOM) {
                return false;
            }
            uint8_t code = bg_bytes()[BG_OPS + at++];
            if (code < 0x80) {
                x++;
            } else if (code < 0xC0) {
                if (bg_bytes()[BG_OPS + at++] >= GC_PALETTE) {
                    return false;
                }
                x += (code & 0x3F) + 2;
            } else if (y % GC_BG_BAND == 0) {
                return false;
            } else {
                x += (code & 0x3F) + 1;
            }
        }
        if (x != GC_W) {
            return false;
        }
    }
    return true;
}

static int encode_row(const uint8_t *cur, const uint8_t *prev, uint8_t *out, int room)
{
    int used = 0;
    int x = 0;
    while (x < GC_W) {
        int up = 0;
        while (prev != NULL && x + up < GC_W && up < 64 && cur[x + up] == prev[x + up]) {
            up++;
        }
        int run = 1;
        while (x + run < GC_W && run < 65 && cur[x + run] == cur[x]) {
            run++;
        }
        if (used + 2 > room) {
            return -1;
        }
        if (up >= 2 && up >= run) {
            out[used++] = (uint8_t)(0xC0 | (up - 1));
            x += up;
        } else if (run >= 2) {
            out[used++] = (uint8_t)(0x80 | (run - 2));
            out[used++] = cur[x];
            x += run;
        } else if (up == 1) {
            out[used++] = 0xC0;
            x++;
        } else {
            out[used++] = cur[x];
            x++;
        }
    }
    return used;
}

static void fill_span(uint8_t *line, int x0, int x1, uint8_t color)
{
    x0 = x0 < 0 ? 0 : x0;
    x1 = x1 >= GC_W ? GC_W - 1 : x1;
    for (int x = x0; x <= x1; x++) {
        line[x] = color;
    }
}

static void fill_circle(uint8_t *line, int y, int cx, int cy, int r, uint8_t color)
{
    int dy = y - cy;
    if (dy > r || dy < -r) {
        return;
    }
    int half = (int)gc_isqrt((uint32_t)(r * r - dy * dy + r));
    fill_span(line, cx - half, cx + half, color);
}

static void paint_tracks(uint8_t *line, int y, int32_t radius, uint8_t color)
{
    int32_t center = y * 16 + 8;
    for (int t = 0; t < gc.track_count; t++) {
        const GcTrack *track = &gc.tracks[t];
        for (int i = 0; i < track->count; i++) {
            const int16_t *p = gc_points[track->first + i];
            int32_t dy = p[1] - center;
            if (dy >= radius || dy <= -radius) {
                continue;
            }
            int32_t half = (int32_t)gc_isqrt((uint32_t)(radius * radius - dy * dy));
            fill_span(line, (p[0] - half + 8) >> 4, (p[0] + half - 8) >> 4, color);
        }
    }
}

static void paint_row(int y, uint8_t *line, bool decorate)
{
    memset(line, P_BG0 + y * 4 / GC_H, GC_W);
    if (y < GC_HUD) {
        memset(line, y == GC_HUD - 1 ? P_HUD_LINE : P_HUD, GC_W);
        return;
    }
    int sx = gc.shooter_x;
    int sy = gc.shooter_y;
    if (decorate) {
        for (int r = 58; r <= 118; r += 30) {
            int dy = y - sy;
            if (dy <= r && dy >= -r) {
                int dx = (int)gc_isqrt((uint32_t)(r * r - dy * dy));
                fill_span(line, sx - dx, sx - dx, P_RING);
                fill_span(line, sx + dx, sx + dx, P_RING);
            }
        }
    }
    paint_tracks(line, y, TRACK_EDGE_Q4, P_EDGE);
    paint_tracks(line, y, TRACK_FLOOR_Q4, P_FLOOR);
    paint_tracks(line, y, TRACK_SHINE_Q4, P_SHINE);
    for (int t = 0; t < gc.track_count; t++) {
        const GcTrack *track = &gc.tracks[t];
        const int16_t *end = gc_points[track->first + track->count - 1];
        const int16_t *start = gc_points[track->first];
        fill_circle(line, y, end[0] >> 4, end[1] >> 4, 13, P_HOLE_RIM);
        fill_circle(line, y, end[0] >> 4, end[1] >> 4, 11, P_HOLE_MID);
        fill_circle(line, y, end[0] >> 4, end[1] >> 4, 8, P_HOLE);
        if (start[0] >= 0 && start[0] < GC_W * 16 && start[1] >= GC_HUD * 16) {
            fill_circle(line, y, start[0] >> 4, start[1] >> 4, 10, P_HOLE);
        }
    }
    if (gc.mode != GC_TITLE || gc.track_count > 0) {
        fill_circle(line, y, sx, sy, 31, P_PLATTER_RIM);
        fill_circle(line, y, sx, sy, 29, P_PLATTER);
        fill_circle(line, y, sx, sy, 23, P_PLATTER_LINE);
        fill_circle(line, y, sx, sy, 22, P_PLATTER);
        fill_circle(line, y, sx, sy, 15, P_PLATTER_LINE);
        fill_circle(line, y, sx, sy, 14, P_PLATTER);
    }
}

static bool build_background(bool decorate)
{
    uint8_t prev[GC_W];
    uint8_t *cur = tile_line;
    uint32_t used = 0;
    for (int i = 0; i < P_COUNT; i++) {
        gc_bg[i] = PROC_PALETTE[i];
    }
    for (int y = 0; y < GC_H; y++) {
        paint_row(y, cur, decorate);
        gc_bg[BG_ROWS + y] = (uint16_t)used;
        int wrote = encode_row(cur, y % GC_BG_BAND != 0 ? prev : NULL,
                               bg_bytes() + BG_OPS + used, (int)(BG_ROOM - used));
        if (wrote < 0) {
            return false;
        }
        used += (uint32_t)wrote;
        memcpy(prev, cur, GC_W);
        if (gc.service != NULL && y % 32 == 31) {
            gc.service();
        }
    }
    return true;
}

void gc_make_background(void)
{
    if (!build_background(true)) {
        build_background(false);
    }
    gc.bg_artist = false;
    gc_bg_changed();
}

static Color shade(Color color, unsigned light)
{
    return color_scale(color, light);
}

static Color tint(Color color, Color toward, uint8_t alpha)
{
    return color_blend(color, toward, alpha);
}

static uint8_t *sprite_at(int id)
{
    return sprite_off[id] == NO_SPRITE ? NULL : sprite_mem + sprite_off[id];
}

int gc_sprite_size(int id)
{
    const uint8_t *entry = sprite_at(id);
    return entry == NULL ? 0 : 2 + 32 + (entry[0] + 1) / 2 * entry[1];
}

static uint8_t *begin_sprite(uint32_t *at, int id, int w, int h)
{
    uint32_t size = 2u + 32u + (uint32_t)((w + 1) / 2 * h);
    if (*at + size > GC_SPRITE_BYTES) {
        sprite_off[id] = NO_SPRITE;
        return NULL;
    }
    uint8_t *entry = sprite_mem + *at;
    memset(entry, 0, size);
    entry[0] = (uint8_t)w;
    entry[1] = (uint8_t)h;
    sprite_off[id] = (uint16_t)*at;
    *at += (size + 1) & ~1u;
    return entry;
}

static void sprite_color(uint8_t *entry, int index, Color color)
{
    entry[2 + index * 2] = (uint8_t)color;
    entry[3 + index * 2] = (uint8_t)(color >> 8);
}

static void sprite_pixel(uint8_t *entry, int x, int y, uint8_t value)
{
    uint8_t *cell = entry + 34 + y * ((entry[0] + 1) / 2) + x / 2;
    *cell = (uint8_t)((x & 1) != 0 ? (*cell & 0xF0) | value : (*cell & 0x0F) | value << 4);
}

static void make_disc(uint8_t *entry, Color base, int frame)
{
    sprite_color(entry, 1, shade(base, 110));
    sprite_color(entry, 2, shade(base, 185));
    sprite_color(entry, 3, base);
    sprite_color(entry, 4, tint(base, WHITE, 6));
    sprite_color(entry, 5, tint(base, WHITE, 11));
    sprite_color(entry, 6, INK);
    sprite_color(entry, 7, shade(base, 150));
    static const int8_t MARK[4][2] = {{2, 0}, {0, 2}, {-2, 0}, {0, -2}};
    for (int y = 0; y < DISC; y++) {
        for (int x = 0; x < DISC; x++) {
            int dx = x - 7;
            int dy = y - 7;
            int r2 = dx * dx + dy * dy;
            uint8_t value = 3;
            if (r2 > 56) {
                continue;
            } else if (r2 > 42) {
                value = 1;
            } else if (r2 >= 20 && r2 <= 30) {
                value = 2;
            } else if (r2 <= 1) {
                value = 6;
            } else if (r2 <= 9) {
                value = 5;
            } else if (dx + dy <= -7 && r2 > 30) {
                value = 4;
            }
            if (dx == MARK[frame][0] && dy == MARK[frame][1]) {
                value = 7;
            }
            sprite_pixel(entry, x, y, value);
        }
    }
}

static void make_round(uint8_t *entry, Color rim, Color body, Color center)
{
    sprite_color(entry, 1, rim);
    sprite_color(entry, 2, body);
    sprite_color(entry, 3, center);
    for (int y = 0; y < MINI; y++) {
        for (int x = 0; x < MINI; x++) {
            int r2 = (x - 4) * (x - 4) + (y - 4) * (y - 4);
            if (r2 <= 20) {
                sprite_pixel(entry, x, y, r2 > 12 ? 1 : r2 <= 1 ? 3 : 2);
            }
        }
    }
}

void gc_make_sprites(void)
{
    uint32_t at = 0;
    for (int c = 0; c < GC_COLORS; c++) {
        Color base = color_from_rgb(DISC_RGB[c][0], DISC_RGB[c][1], DISC_RGB[c][2]);
        for (int f = 0; f < GC_FRAMES; f++) {
            uint8_t *entry = begin_sprite(&at, c * GC_FRAMES + f, DISC, DISC);
            if (entry != NULL) {
                make_disc(entry, base, f);
            }
        }
        uint8_t *mini = begin_sprite(&at, GC_SPRITE_MINI + c, MINI, MINI);
        if (mini != NULL) {
            make_round(mini, shade(base, 110), base, tint(base, WHITE, 11));
        }
    }
    for (int p = 0; p < 4; p++) {
        uint8_t *badge = begin_sprite(&at, GC_SPRITE_BADGE + p, MINI, MINI);
        if (badge == NULL) {
            continue;
        }
        make_round(badge, INK, INK, INK);
        sprite_color(badge, 4, WHITE);
        for (int y = 0; y < 5; y++) {
            for (int x = 0; x < 5; x++) {
                if ((BADGES[p][y] >> (4 - x) & 1) != 0) {
                    sprite_pixel(badge, x + 2, y + 2, 4);
                }
            }
        }
    }
}

uint8_t *gc_sprite_store(uint32_t *capacity)
{
    *capacity = GC_SPRITE_BYTES;
    return sprite_mem;
}

void gc_sprite_index(int id, uint32_t offset)
{
    sprite_off[id] = (uint16_t)offset;
}

void gc_sprite_forget(void)
{
    for (int i = 0; i < GC_SPRITES; i++) {
        sprite_off[i] = NO_SPRITE;
    }
}

void gc_blit(Canvas *canvas, int id, int cx, int cy)
{
    const uint8_t *entry = sprite_at(id);
    if (entry == NULL) {
        return;
    }
    int w = entry[0];
    int h = entry[1];
    int x = cx - w / 2;
    int y = cy - h / 2;
    Rect clip = canvas->clip;
    int x0 = x < clip.x ? clip.x : x;
    int y0 = y < clip.y ? clip.y : y;
    int x1 = x + w < clip.x + clip.width ? x + w : clip.x + clip.width;
    int y1 = y + h < clip.y + clip.height ? y + h : clip.y + clip.height;
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    Color palette[16];
    for (int i = 0; i < 16; i++) {
        palette[i] = (Color)(entry[2 + i * 2] | entry[3 + i * 2] << 8);
    }
    int stride = (w + 1) / 2;
    for (int py = y0; py < y1; py++) {
        const uint8_t *row = entry + 34 + (py - y) * stride;
        Color *out = canvas->pixels + (py - canvas->bounds.y) * canvas->bounds.width - canvas->bounds.x;
        for (int px = x0; px < x1; px++) {
            int sx = px - x;
            uint8_t value = (sx & 1) != 0 ? row[sx / 2] & 0x0F : row[sx / 2] >> 4;
            if (value != 0) {
                out[px] = palette[value];
            }
        }
    }
}

static void plot(Canvas *canvas, int x, int y, Color color)
{
    Rect clip = canvas->clip;
    if (x >= clip.x && y >= clip.y && x < clip.x + clip.width && y < clip.y + clip.height) {
        canvas->pixels[(y - canvas->bounds.y) * canvas->bounds.width + x - canvas->bounds.x] = color;
    }
}

static void block(Canvas *canvas, int x, int y, int size, Color color)
{
    canvas_fill_rect(canvas, (Rect){x, y, size, size}, color);
}

static void ring(Canvas *canvas, int cx, int cy, int r, Color color)
{
    int x = r;
    int y = 0;
    int err = 1 - r;
    while (x >= y) {
        plot(canvas, cx + x, cy + y, color);
        plot(canvas, cx - x, cy + y, color);
        plot(canvas, cx + x, cy - y, color);
        plot(canvas, cx - x, cy - y, color);
        plot(canvas, cx + y, cy + x, color);
        plot(canvas, cx - y, cy + x, color);
        plot(canvas, cx + y, cy - x, color);
        plot(canvas, cx - y, cy - x, color);
        y++;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
}

char *gc_number(char *text, uint32_t value, int digits)
{
    char reversed[12];
    int count = 0;
    do {
        reversed[count++] = (char)('0' + value % 10);
        value /= 10;
    } while ((value != 0 || count < digits) && count < 10);
    for (int i = 0; i < count; i++) {
        text[i] = reversed[count - 1 - i];
    }
    text[count] = '\0';
    return text + count;
}

static char *append(char *at, const char *text)
{
    while (*text != '\0') {
        *at++ = *text++;
    }
    *at = '\0';
    return at;
}

static void text_at(Canvas *canvas, const Font *font, int x, int baseline, const char *text,
                    Color color)
{
    text_draw(canvas, (TextStyle){font, INK}, (Point){x + 1, baseline + 1}, text);
    text_draw(canvas, (TextStyle){font, color}, (Point){x, baseline}, text);
}

static void text_centered(Canvas *canvas, const Font *font, int cx, int baseline, const char *text,
                          Color color)
{
    text_at(canvas, font, cx - text_width(font, text) / 2, baseline, text, color);
}

static bool overlaps(GcBox box, Rect clip)
{
    return box.w > 0 && box.x < clip.x + clip.width && clip.x < box.x + box.w &&
           box.y < clip.y + clip.height && clip.y < box.y + box.h;
}

static bool disc_visible(const GcTrack *track, const GcDisc *disc)
{
    return disc->s >= 0 && disc->s <= track->length;
}

static int disc_px(int16_t q4, int8_t land)
{
    return ((q4 + 8) >> 4) + land;
}

static uint32_t disc_sig(const GcTrack *track, const GcDisc *disc)
{
    if (!disc_visible(track, disc)) {
        return 0;
    }
    uint32_t x = (uint32_t)(disc_px(disc->x, disc->land_x) + 16) & 0x1FF;
    uint32_t y = (uint32_t)(disc_px(disc->y, disc->land_y) + 16) & 0x1FF;
    uint32_t frame = (uint32_t)(disc->s >> (GC_Q + 2)) & 3;
    uint32_t blink = disc->power != GC_POWER_NONE && (gc.clock / 24 & 1) != 0 ? 1u : 0u;
    return 0x80000000u | x | y << 9 | frame << 18 | (uint32_t)disc->color << 20 |
           (uint32_t)disc->power << 23 | blink << 26;
}

GcBox gc_disc_box(uint32_t drawn)
{
    if (drawn == 0) {
        return (GcBox){0, 0, 0, 0};
    }
    int x = (int)(drawn & 0x1FF) - 16;
    int y = (int)(drawn >> 9 & 0x1FF) - 16;
    return (GcBox){(int16_t)(x - 8), (int16_t)(y - 8), 16, 16};
}

static void draw_disc_sig(Canvas *canvas, uint32_t sig)
{
    GcBox box = gc_disc_box(sig);
    int color = (int)(sig >> 20 & 7);
    int frame = (int)(sig >> 18 & 3);
    int power = (int)(sig >> 23 & 7);
    gc_blit(canvas, color * GC_FRAMES + frame, box.x + 8, box.y + 8);
    if (power != GC_POWER_NONE && (sig >> 26 & 1) == 0) {
        gc_blit(canvas, GC_SPRITE_BADGE + power - 1, box.x + 8, box.y + 8);
    }
}

static uint32_t shot_sig(const GcShot *shot)
{
    if (!shot->live) {
        return 0;
    }
    uint32_t x = (uint32_t)((shot->x >> GC_Q) + 16) & 0x1FF;
    uint32_t y = (uint32_t)((shot->y >> GC_Q) + 16) & 0x1FF;
    return 0x80000000u | x | y << 9 | (uint32_t)(gc.clock / 3 & 3) << 18 |
           (uint32_t)shot->color << 20;
}

static GcBox fx_box(const GcFx *fx)
{
    switch (fx->kind) {
    case GC_FX_POP:
        return (GcBox){(int16_t)(fx->x - 13), (int16_t)(fx->y - 13), 27, 27};
    case GC_FX_BLAST:
        return (GcBox){(int16_t)(fx->x - 40), (int16_t)(fx->y - 40), 80, 80};
    default:
        return (GcBox){(int16_t)(fx->x - 34), (int16_t)(fx->y - 30), 68, 34};
    }
}

static uint32_t fx_sig(const GcFx *fx)
{
    return 0x80000000u | (uint32_t)(fx->kind == GC_FX_POP || fx->kind == GC_FX_BLAST ? fx->age
                                                                                     : fx->age / 3);
}

void gc_fx_add(uint8_t kind, int x, int y, uint8_t color, int32_t value)
{
    int slot = 0;
    for (int i = 0; i < GC_MAX_FX; i++) {
        if (gc.fx[i].life == 0) {
            slot = i;
            break;
        }
        if (gc.fx[i].age > gc.fx[slot].age) {
            slot = i;
        }
    }
    GcFx *fx = &gc.fx[slot];
    if (fx->life != 0) {
        gc_dirty_add(fx->box);
    }
    if (kind == GC_FX_SCORE || kind == GC_FX_WORD) {
        x = x < 36 ? 36 : x > GC_W - 36 ? GC_W - 36 : x;
        y = y < GC_HUD + 30 ? GC_HUD + 30 : y;
    }
    uint8_t life = kind == GC_FX_POP ? 9 : kind == GC_FX_BLAST ? 12 : 42;
    *fx = (GcFx){.x = (int16_t)x,
                 .y = (int16_t)y,
                 .kind = kind,
                 .color = color,
                 .life = life,
                 .value = value};
}

static void draw_fx(Canvas *canvas, const GcFx *fx)
{
    Color color = color_from_rgb(DISC_RGB[fx->color & 7][0], DISC_RGB[fx->color & 7][1],
                                 DISC_RGB[fx->color & 7][2]);
    if (fx->kind == GC_FX_POP) {
        int r = 4 + fx->age;
        ring(canvas, fx->x, fx->y, r, tint(color, WHITE, (uint8_t)(fx->age < 4 ? 8 : 2)));
        if (fx->age < 6) {
            ring(canvas, fx->x, fx->y, r - 2, color);
        }
        return;
    }
    if (fx->kind == GC_FX_BLAST) {
        int r = 6 + fx->age * 3;
        ring(canvas, fx->x, fx->y, r, GOLD);
        ring(canvas, fx->x, fx->y, r - 1, RED);
        ring(canvas, fx->x, fx->y, r / 2, WHITE);
        return;
    }
    char text[16];
    if (fx->kind == GC_FX_SCORE) {
        text[0] = '+';
        gc_number(text + 1, (uint32_t)fx->value, 1);
    } else if (fx->value >= GC_WORD_COMBO + 2) {
        gc_number(append(text, "COMBO x"), (uint32_t)(fx->value - GC_WORD_COMBO), 1);
    } else {
        append(text, WORDS[gc.italian][fx->value % 6]);
    }
    int rise = fx->age / 3;
    Color ink = fx->kind == GC_FX_SCORE ? WHITE : GOLD;
    text_centered(canvas, gc.small, fx->x, fx->y - rise, text, ink);
}

static void draw_shooter(Canvas *canvas)
{
    int sx = gc.shooter_x;
    int sy = gc.shooter_y;
    int32_t c = gc_cos(gc.angle);
    int32_t s = gc_sin(gc.angle);
    int frame = (int)(gc.clock / 4 & 3);
    gc_blit(canvas, gc.current * GC_FRAMES + frame, sx, sy);
    ring(canvas, sx, sy, 10, CHROME);
    ring(canvas, sx, sy, 11, CHROME_DARK);
    for (int r = 11; r <= 25; r++) {
        int x = sx + ((c * r + 8192) >> 14);
        int y = sy + ((s * r + 8192) >> 14);
        block(canvas, x - 1, y - 1, 3, r == 11 ? CHROME_DARK : CHROME);
        plot(canvas, x, y, r % 6 == 0 ? CHROME_DARK : WHITE);
    }
    int tx = sx + ((c * 27 + 8192) >> 14);
    int ty = sy + ((s * 27 + 8192) >> 14);
    block(canvas, tx - 2, ty - 2, 4, RED);
    int nx = sx - ((c * 20 + 8192) >> 14);
    int ny = sy - ((s * 20 + 8192) >> 14);
    gc_blit(canvas, GC_SPRITE_MINI + gc.next, nx, ny);
}

static void draw_box(Canvas *canvas, GcBox box)
{
    canvas_fill_rect(canvas, (Rect){box.x, box.y, box.w, box.h}, PANEL_EDGE);
    canvas_fill_rect(canvas, (Rect){box.x + 1, box.y + 1, box.w - 2, box.h - 2}, PANEL);
}

static void draw_menu(Canvas *canvas, GcBox box)
{
    static const char *const ITEMS[2][6] = {
        {"Resume", "Restart level", "Sound: ", "Aim: ", "Aim guide: ", "Quit"},
        {"Riprendi", "Ricomincia livello", "Suoni: ", "Mira: ", "Guida mira: ", "Esci"}};
    static const char *const GUIDES[2][3] = {{"Off", "Short", "Full"}, {"No", "Corta", "Intera"}};
    const char *values[6] = {"", "", gc.sound_on ? GC_TR("On", "S\xC3\xAC") : GUIDES[gc.italian][0],
                             gc.aim_fast ? GC_TR("Fast", "Veloce") : "1:1",
                             GUIDES[gc.italian][gc.guide % 3], ""};
    draw_box(canvas, box);
    text_centered(canvas, gc.big, box.x + box.w / 2, box.y + 22, GC_TR("PAUSED", "PAUSA"), GOLD);
    for (int i = 0; i < 6; i++) {
        int top = box.y + 30 + i * 21;
        if (i == gc.menu) {
            canvas_fill_rect(canvas, (Rect){box.x + 6, top, box.w - 12, 19}, PANEL_EDGE);
        }
        char text[24];
        append(append(text, ITEMS[gc.italian][i]), values[i]);
        text_centered(canvas, gc.small, box.x + box.w / 2, top + 14, text, i == gc.menu ? GOLD : WHITE);
    }
}

static const char *level_name(void)
{
    static const char *const NAMES[GC_BUILTIN_LEVELS] = {
        "Intro", "Linea notturna", "Backspin", "Nastro", "Tornanti", "Cavo a spirale",
        "Giochi di luce", "Testa a testa", "Pila", "Cerniera", "Bis", "Gran palco"};
    return gc.italian && gc.level < GC_BUILTIN_LEVELS ? NAMES[gc.level] : gc.def.name;
}

static void draw_banner(Canvas *canvas, GcBox box)
{
    char line[32];
    const char *big = "";
    const char *small = line;
    line[0] = '\0';
    switch (gc.mode) {
    case GC_TITLE:
        draw_box(canvas, box);
        append(gc_number(append(line, GC_TR("< LEVEL ", "< LIVELLO ")), (uint32_t)gc.start_level + 1, 1),
               " >");
        text_centered(canvas, gc.big, box.x + box.w / 2, box.y + box.h - 24, line, GOLD);
        gc_number(append(line, GC_TR("BEST ", "RECORD ")), gc.best, 6);
        text_centered(canvas, gc.small, box.x + box.w / 2, box.y + box.h - 7, line, WHITE);
        if (!gc.bg_artist) {
            text_centered(canvas, gc.big, box.x + box.w / 2, box.y + 22, "GROOVE CHAIN", WHITE);
        }
        return;
    case GC_INTRO:
        gc_number(append(line, GC_TR("LEVEL ", "LIVELLO ")), (uint32_t)gc.level + 1, 1);
        text_centered(canvas, gc.big, box.x + box.w / 2, box.y + 22, line, GOLD);
        text_centered(canvas, gc.small, box.x + box.w / 2, box.y + 40, level_name(), WHITE);
        return;
    case GC_CLEAR:
        big = GC_TR("LEVEL CLEAR", "LIVELLO SUPERATO");
        gc_number(append(line, "+"), 500u + 100u * gc.level, 1);
        break;
    case GC_OVER:
        big = GC_TR("GAME OVER", "FINE PARTITA");
        gc_number(append(line, gc.new_best ? GC_TR("NEW BEST ", "NUOVO RECORD ")
                                           : GC_TR("SCORE ", "PUNTI ")),
                  gc.score, 6);
        break;
    default:
        return;
    }
    draw_box(canvas, box);
    text_centered(canvas, gc.big, box.x + box.w / 2, box.y + 22, big, GOLD);
    text_centered(canvas, gc.small, box.x + box.w / 2, box.y + 40, small, WHITE);
}

static GcBox banner_box(void)
{
    if (gc.mode == GC_TITLE) {
        return gc.bg_artist ? (GcBox){50, 250, 140, 44} : (GcBox){30, 226, 180, 68};
    }
    int y = gc.shooter_y > GC_H / 2 ? 70 : 200;
    return (GcBox){30, (int16_t)y, 180, 48};
}

static void draw_hud(Canvas *canvas, int slot, GcBox box)
{
    char text[24];
    switch (slot) {
    case GC_SLOT_LEVEL: {
        append(gc_number(append(text, "L"), (uint32_t)gc.level + 1, 1), " ");
        int width = text_width(gc.small, text);
        text_at(canvas, gc.small, box.x + 4, 14, text, GOLD);
        text_at(canvas, gc.small, box.x + 4 + width, 14, level_name(), WHITE);
        break;
    }
    case GC_SLOT_SCORE:
        gc_number(text, gc.score, 6);
        text_at(canvas, gc.small, box.x + box.w - 3 - text_width(gc.small, text), 14, text, GOLD);
        break;
    case GC_SLOT_LIVES:
        for (int i = 0; i < gc.lives && i < 5; i++) {
            gc_blit(canvas, GC_SPRITE_MINI + (i % GC_COLORS), box.x + 5 + i * 10, 9);
        }
        break;
    case GC_SLOT_POWERS: {
        int x = box.x;
        uint16_t timers[3] = {gc.slow, gc.reverse, gc.aim};
        for (int i = 0; i < 3; i++) {
            if (timers[i] > 0 && (timers[i] > 90 || (timers[i] / 8 & 1) != 0)) {
                gc_blit(canvas, GC_SPRITE_BADGE + i, x + 5, 9);
                x += 11;
            }
        }
        break;
    }
    default:
        break;
    }
}

static GcBox slot_box(int slot)
{
    switch (slot) {
    case GC_SLOT_SHOOTER:
        return (GcBox){(int16_t)(gc.shooter_x - 32), (int16_t)(gc.shooter_y - 32), 64, 64};
    case GC_SLOT_LEVEL:
        return (GcBox){0, 0, 112, 19};
    case GC_SLOT_LIVES:
        return (GcBox){112, 0, 32, 19};
    case GC_SLOT_POWERS:
        return (GcBox){144, 0, 36, 19};
    case GC_SLOT_SCORE:
        return (GcBox){180, 0, 60, 19};
    case GC_SLOT_GLOW0:
    case GC_SLOT_GLOW1: {
        int t = slot - GC_SLOT_GLOW0;
        if (t >= gc.track_count) {
            return (GcBox){0, 0, 0, 0};
        }
        const GcTrack *track = &gc.tracks[t];
        const int16_t *end = gc_points[track->first + track->count - 1];
        return (GcBox){(int16_t)((end[0] >> 4) - 18), (int16_t)((end[1] >> 4) - 18), 36, 36};
    }
    case GC_SLOT_BANNER:
        return banner_box();
    default:
        return (GcBox){36, 80, 168, 160};
    }
}

static uint32_t slot_sig(int slot)
{
    bool playing = gc.mode != GC_TITLE;
    switch (slot) {
    case GC_SLOT_SHOOTER:
        return playing ? 0x80000000u | (uint32_t)gc.angle | (uint32_t)gc.current << 10 |
                             (uint32_t)gc.next << 13 | (gc.clock / 4 & 3) << 16
                       : 0;
    case GC_SLOT_LEVEL:
        return playing ? 0x80000000u | gc.level : 0;
    case GC_SLOT_SCORE:
        return playing ? 0x80000000u | gc.score : 0;
    case GC_SLOT_LIVES:
        return playing ? 0x80000000u | gc.lives : 0;
    case GC_SLOT_POWERS: {
        uint32_t sig = 0;
        uint16_t timers[3] = {gc.slow, gc.reverse, gc.aim};
        for (int i = 0; i < 3; i++) {
            bool on = timers[i] > 0 && (timers[i] > 90 || (timers[i] / 8 & 1) != 0);
            sig |= on ? 1u << i : 0;
        }
        return playing ? 0x80000000u | sig : 0;
    }
    case GC_SLOT_GLOW0:
    case GC_SLOT_GLOW1: {
        if (gc.danger == 0 || slot - GC_SLOT_GLOW0 >= gc.track_count) {
            return 0;
        }
        uint32_t phase = (uint32_t)gc_sin((int32_t)gc.clock * (8 + gc.danger / 16)) + 16384u;
        return 0x80000000u | (phase * gc.danger) >> 19;
    }
    case GC_SLOT_BANNER: {
        bool shown = gc.mode == GC_TITLE || gc.mode == GC_INTRO || gc.mode == GC_CLEAR ||
                     gc.mode == GC_OVER;
        return shown ? 0x80000000u | (uint32_t)gc.mode | (uint32_t)gc.start_level << 4 |
                           (uint32_t)gc.level << 12 | (gc.new_best ? 1u << 20 : 0) | (gc.bg_artist ? 1u << 21 : 0)
                     : 0;
    }
    default:
        return gc.mode == GC_PAUSE ? 0x80000000u | gc.menu | (gc.sound_on ? 16u : 0u) | (gc.aim_fast ? 32u : 0u) |
                                     (uint32_t)gc.guide << 6
                               : 0;
    }
}

static void draw_slot(Canvas *canvas, int slot)
{
    GcBox box = gc.slots[slot].box;
    if (gc.slots[slot].sig == 0 || !overlaps(box, canvas->clip)) {
        return;
    }
    switch (slot) {
    case GC_SLOT_SHOOTER:
        draw_shooter(canvas);
        break;
    case GC_SLOT_GLOW0:
    case GC_SLOT_GLOW1: {
        uint8_t alpha = (uint8_t)(gc.slots[slot].sig & 0x0F);
        Color glow = tint(PROC_PALETTE[P_HOLE_MID], RED, alpha);
        ring(canvas, box.x + 18, box.y + 18, 15, glow);
        ring(canvas, box.x + 18, box.y + 18, 16, glow);
        ring(canvas, box.x + 18, box.y + 18, 17, tint(PROC_PALETTE[P_EDGE], RED, alpha / 2));
        break;
    }
    case GC_SLOT_BANNER:
        draw_banner(canvas, box);
        break;
    case GC_SLOT_MENU:
        draw_menu(canvas, box);
        break;
    default:
        draw_hud(canvas, slot, box);
        break;
    }
}

static void bg_fill(Canvas *canvas, GcBox box)
{
    const uint16_t *palette = gc_bg_palette();
    int x_end = box.x + box.w;
    for (int y = box.y & ~(GC_BG_BAND - 1); y < box.y; y++) {
        gc_bg_row(y, x_end, tile_line);
    }
    for (int y = box.y; y < box.y + box.h; y++) {
        gc_bg_row(y, x_end, tile_line);
        Color *out = canvas->pixels + (y - box.y) * box.w - box.x;
        for (int x = box.x; x < x_end; x++) {
            out[x] = palette[tile_line[x]];
        }
    }
}

void gc_draw_bg(Canvas *canvas)
{
    const uint16_t *palette = gc_bg_palette();
    Rect clip = canvas->clip;
    for (int y = clip.y; y < clip.y + clip.height; y++) {
        if (y < 0 || y >= GC_H) {
            continue;
        }
        if (y % GC_BG_BAND != 0 && draw_line_next != y) {
            for (int band = y & ~(GC_BG_BAND - 1); band < y; band++) {
                gc_bg_row(band, GC_W, draw_line);
            }
        }
        gc_bg_row(y, GC_W, draw_line);
        draw_line_next = y + 1;
        Color *out = canvas->pixels + (y - canvas->bounds.y) * canvas->bounds.width - canvas->bounds.x;
        int x0 = clip.x < 0 ? 0 : clip.x;
        int x1 = clip.x + clip.width > GC_W ? GC_W : clip.x + clip.width;
        for (int x = x0; x < x1; x++) {
            out[x] = palette[draw_line[x]];
        }
    }
}

void gc_bg_changed(void)
{
    draw_line_next = 0;
    gc.bg_serial++;
}

static void collect_dots(void)
{
    gc.dot_count = 0;
    int reach = gc.aim > 0 || gc.guide == GC_GUIDE_FULL ? 420 : gc.guide == GC_GUIDE_SHORT ? SHORT_GUIDE : 0;
    if (gc.mode != GC_PLAY) {
        return;
    }
    int32_t c = gc_cos(gc_aim());
    int32_t s = gc_sin(gc_aim());
    for (int r = 36; r < reach && gc.dot_count < GC_MAX_DOTS; r += 9) {
        int32_t x = gc.shooter_x + ((c * r) >> 14);
        int32_t y = gc.shooter_y + ((s * r) >> 14);
        if (x < 0 || x >= GC_W || y < GC_HUD || y >= GC_H) {
            break;
        }
        bool blocked = false;
        for (int t = 0; t < gc.track_count && !blocked; t++) {
            const GcTrack *track = &gc.tracks[t];
            for (int i = 0; i < track->n; i++) {
                int32_t dx = track->d[i].x - x * 16;
                int32_t dy = track->d[i].y - y * 16;
                if (track->d[i].s >= 0 && dx * dx + dy * dy < 112 * 112) {
                    blocked = true;
                    break;
                }
            }
        }
        if (blocked) {
            break;
        }
        gc.dots[gc.dot_count++] = (uint32_t)(x | y << 8);
    }
}

static GcBox dot_box(uint32_t dot)
{
    return (GcBox){(int16_t)((dot & 0xFF) - 1), (int16_t)((dot >> 8) - 1), 3, 3};
}

static int32_t area(GcBox box)
{
    return (int32_t)box.w * box.h;
}

static GcBox join(GcBox a, GcBox b)
{
    int x0 = a.x < b.x ? a.x : b.x;
    int y0 = a.y < b.y ? a.y : b.y;
    int x1 = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w;
    int y1 = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
    return (GcBox){(int16_t)x0, (int16_t)y0, (int16_t)(x1 - x0), (int16_t)(y1 - y0)};
}

void gc_dirty_add(GcBox box)
{
    int x0 = box.x < 0 ? 0 : box.x;
    int y0 = box.y < 0 ? 0 : box.y;
    int x1 = box.x + box.w > GC_W ? GC_W : box.x + box.w;
    int y1 = box.y + box.h > GC_H ? GC_H : box.y + box.h;
    if (box.w <= 0 || x0 >= x1 || y0 >= y1 || gc.full_dirty) {
        return;
    }
    box = (GcBox){(int16_t)x0, (int16_t)y0, (int16_t)(x1 - x0), (int16_t)(y1 - y0)};
    for (;;) {
        int best = -1;
        int32_t best_cost = 0;
        for (int i = 0; i < gc.dirty_count; i++) {
            GcBox joined = join(gc.dirty[i], box);
            int32_t cost = area(joined) - area(gc.dirty[i]) - area(box);
            if (cost <= MERGE_SLACK && (best < 0 || cost < best_cost)) {
                best = i;
                best_cost = cost;
            }
        }
        if (best < 0) {
            break;
        }
        box = join(gc.dirty[best], box);
        gc.dirty[best] = gc.dirty[--gc.dirty_count];
    }
    if (gc.dirty_count == DIRTY_CAPACITY) {
        int best = 0;
        int32_t best_cost = 0x7FFFFFFF;
        for (int i = 0; i < gc.dirty_count; i++) {
            int32_t cost = area(join(gc.dirty[i], box)) - area(gc.dirty[i]);
            if (cost < best_cost) {
                best = i;
                best_cost = cost;
            }
        }
        box = join(gc.dirty[best], box);
        gc.dirty[best] = gc.dirty[--gc.dirty_count];
    }
    gc.dirty[gc.dirty_count++] = box;
}

static void track_box(GcBox *drawn_box, uint32_t *drawn_sig, GcBox box, uint32_t sig)
{
    bool moved = box.x != drawn_box->x || box.y != drawn_box->y || box.w != drawn_box->w ||
                 box.h != drawn_box->h;
    if (sig == *drawn_sig && (sig == 0 || !moved)) {
        return;
    }
    if (*drawn_sig != 0) {
        gc_dirty_add(*drawn_box);
    }
    if (sig != 0) {
        gc_dirty_add(box);
    }
    *drawn_box = box;
    *drawn_sig = sig;
}

int gc_collect_dirty(void)
{
    for (int t = 0; t < gc.track_count; t++) {
        GcTrack *track = &gc.tracks[t];
        for (int i = 0; i < track->n; i++) {
            GcDisc *disc = &track->d[i];
            uint32_t sig = disc_sig(track, disc);
            if (sig != disc->drawn) {
                gc_dirty_add(gc_disc_box(disc->drawn));
                gc_dirty_add(gc_disc_box(sig));
                disc->drawn = sig;
            }
        }
    }
    for (int i = 0; i < GC_MAX_SHOTS; i++) {
        GcShot *shot = &gc.shots[i];
        uint32_t sig = shot_sig(shot);
        if (sig != shot->drawn) {
            gc_dirty_add(gc_disc_box(shot->drawn));
            gc_dirty_add(gc_disc_box(sig));
            shot->drawn = sig;
        }
    }
    for (int i = 0; i < GC_MAX_FX; i++) {
        GcFx *fx = &gc.fx[i];
        if (fx->life != 0) {
            track_box(&fx->box, &fx->sig, fx_box(fx), fx_sig(fx));
        }
    }
    for (int slot = 0; slot < GC_SLOTS; slot++) {
        track_box(&gc.slots[slot].box, &gc.slots[slot].sig, slot_box(slot), slot_sig(slot));
    }
    collect_dots();
    bool same = gc.dot_count == gc.drawn_dot_count;
    for (int i = 0; same && i < gc.dot_count; i++) {
        same = gc.dots[i] == gc.drawn_dots[i];
    }
    if (!same) {
        for (int i = 0; i < gc.drawn_dot_count; i++) {
            gc_dirty_add(dot_box(gc.drawn_dots[i]));
        }
        for (int i = 0; i < gc.dot_count; i++) {
            gc_dirty_add(dot_box(gc.dots[i]));
            gc.drawn_dots[i] = gc.dots[i];
        }
        gc.drawn_dot_count = gc.dot_count;
    }
    if (gc.full_dirty) {
        gc.full_dirty = false;
        gc.dirty[0] = (GcBox){0, 0, GC_W, GC_H};
        gc.dirty_count = 1;
        draw_line_next = 0;
    }
    gc.stats.frames++;
    gc.stats.rects += gc.dirty_count;
    for (int i = 0; i < gc.dirty_count; i++) {
        gc.stats.pixels += (uint32_t)area(gc.dirty[i]);
    }
    return gc.dirty_count;
}

void gc_render(Color *pixels, GcBox box)
{
    Rect rect = {box.x, box.y, box.w, box.h};
    Canvas canvas = canvas_make(pixels, rect);
    bg_fill(&canvas, box);
    draw_slot(&canvas, GC_SLOT_GLOW0);
    draw_slot(&canvas, GC_SLOT_GLOW1);
    for (int t = 0; t < gc.track_count; t++) {
        const GcTrack *track = &gc.tracks[t];
        for (int i = 0; i < track->n; i++) {
            uint32_t sig = track->d[i].drawn;
            if (sig != 0 && overlaps(gc_disc_box(sig), rect)) {
                draw_disc_sig(&canvas, sig);
            }
        }
    }
    for (int i = 0; i < GC_MAX_FX; i++) {
        const GcFx *fx = &gc.fx[i];
        if (fx->life != 0 && fx->sig != 0 && overlaps(fx->box, rect)) {
            draw_fx(&canvas, fx);
        }
    }
    draw_slot(&canvas, GC_SLOT_SHOOTER);
    for (int i = 0; i < GC_MAX_SHOTS; i++) {
        uint32_t sig = gc.shots[i].drawn;
        if (sig != 0 && overlaps(gc_disc_box(sig), rect)) {
            draw_disc_sig(&canvas, sig);
        }
    }
    for (int i = 0; i < gc.drawn_dot_count; i++) {
        GcBox dot = dot_box(gc.drawn_dots[i]);
        if (overlaps(dot, rect)) {
            canvas_fill_rect(&canvas, (Rect){dot.x + 1, dot.y, 1, 3}, GOLD);
            canvas_fill_rect(&canvas, (Rect){dot.x, dot.y + 1, 3, 1}, GOLD);
        }
    }
    for (int slot = GC_SLOT_LEVEL; slot <= GC_SLOT_POWERS; slot++) {
        draw_slot(&canvas, slot);
    }
    draw_slot(&canvas, GC_SLOT_BANNER);
    draw_slot(&canvas, GC_SLOT_MENU);
}

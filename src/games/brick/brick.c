#include <stddef.h>

#include "brick.h"
#include "sprites.h"

enum {
    SUB = 256,
    CAPSULE_W = 16,
    CAPSULE_H = 8,
    CAPSULE_SPEED = 384,
    SHOT_H = 6,
    SHOT_SPEED = 8,
    FX_PAD = 6,
    FX_BREAK_FRAMES = 8,
    FX_FLASH_FRAMES = 3,
    MAX_DIRTY = 40,
    MAX_TEXTS = 7,
    TEXT_CHARS = 32,
    STICK_FRAMES = 120,
    STALL_FRAMES = 450,
    CLEAR_FRAMES = 60,
    LOST_FRAMES = 45,
    BANNER_FRAMES = 40,
    BANNER_Y = 150,
    SPEED_BASE = 720,
    SPEED_LEVEL = 24,
    SPEED_RAMP = 192,
    SPEED_STEP = 6,
    SPEED_MIN = 448,
    MAX_ANGLE = 14,
    DROP_PERCENT = 18,
    TITLE_THEME = 2,
    MAP_X = 92,
    MAP_Y = 142,
    MAP_CELL_W = 7,
    MAP_CELL_H = 4,
    NO_BANNER = 0xFF
};

typedef struct Text {
    Box box;
    uint8_t font;
    bool plate;
    GsColor colour;
    char s[TEXT_CHARS];
} Text;

static const int16_t SIN_Q12[16] = {0,    286,  570,  852,  1129, 1401, 1666, 1923,
                                    2171, 2408, 2633, 2845, 3044, 3228, 3396, 3547};
static const int16_t COS_Q12[16] = {4096, 4086, 4056, 4006, 3937, 3849, 3742, 3617,
                                    3474, 3314, 3138, 2946, 2741, 2522, 2290, 2048};
static const GsColor TINTS[8] = {GS_RGB(236, 64, 72),   GS_RGB(250, 212, 64), GS_RGB(72, 214, 110),
                                 GS_RGB(64, 200, 240),  GS_RGB(160, 96, 240), GS_RGB(250, 140, 48),
                                 GS_RGB(110, 110, 120), GS_RGB(200, 208, 220)};
static const uint8_t POWER_WEIGHTS[POWER_COUNT] = {22, 18, 18, 16, 16, 10};
static const uint8_t CAPSULE_ART[POWER_COUNT] = {ART_CAP_WIDE_0,  ART_CAP_MULTI_0, ART_CAP_SLOW_0,
                                                 ART_CAP_LASER_0, ART_CAP_CATCH_0, ART_CAP_LIFE_0};
static const uint8_t BALL_PIXELS[BALL_SIZE * BALL_SIZE] = {0, 1, 1, 1, 1, 0, 1, 2, 2, 2, 2, 1, 1, 2, 3, 3, 2, 1,
                                                           1, 2, 3, 3, 2, 1, 1, 2, 2, 2, 2, 1, 0, 1, 1, 1, 1, 0};
static const GsColor BALL_COLOURS[4] = {0, GS_RGB(236, 240, 250), GS_RGB(36, 36, 46), GS_RGB(255, 64, 52)};
static const uint16_t POINTS[6] = {0, 50, 60, 100, 200, 0};
static const char SPEAKER_CODES[] = "rygcvo";
static const char TAPE_CODES[] = "RYGCVO";
static const char CRATE_CODES[] = "123456";
static const GsColor INK = GS_RGB(255, 255, 255);
static const GsColor DIM = GS_RGB(170, 176, 200);
static const GsColor GOLD = GS_RGB(255, 210, 80);
static const GsColor AQUA = GS_RGB(90, 220, 255);
static const GsColor GLUE = GS_RGB(120, 255, 140);
static const GsColor FIELD = GS_RGB(24, 20, 41);
static const GsColor RAIL = GS_RGB(150, 160, 176);
static const GsColor RAIL_DARK = GS_RGB(90, 101, 115);
static const GsColor SLOT = GS_RGB(57, 60, 74);

Brick brick;
static Box dirty[MAX_DIRTY];
static int dirty_count;
static bool dirty_all;
static Text texts[MAX_TEXTS];
static int text_count;
static uint8_t bg[BG_BYTES];
static uint32_t bg_size;
static int bg_theme;

static int min_i(int a, int b)
{
    return a < b ? a : b;
}

static int max_i(int a, int b)
{
    return a > b ? a : b;
}

static int abs_i(int a)
{
    return a < 0 ? -a : a;
}

static Box box_of(int x, int y, int w, int h)
{
    return (Box){(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h};
}

static bool overlaps(Box a, Box b)
{
    return a.w > 0 && b.w > 0 && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static bool same_box(Box a, Box b)
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

static const char *level_name(int level)
{
    return gs_italian() ? BRICK_LEVEL_NAMES_IT[level] : BRICK_LEVEL_NAMES[level];
}

static char *put_text(char *p, const char *s)
{
    while (*s != '\0') {
        *p++ = *s++;
    }
    *p = '\0';
    return p;
}

static char *put_number(char *p, uint32_t value, int digits)
{
    char tmp[11];
    int count = 0;
    do {
        tmp[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0 || count < digits);
    while (count > 0) {
        *p++ = tmp[--count];
    }
    *p = '\0';
    return p;
}

static void mark(Box b)
{
    int x0 = max_i(b.x, 0);
    int y0 = max_i(b.y, 0);
    int x1 = min_i(b.x + b.w, GS_W);
    int y1 = min_i(b.y + b.h, GS_H);
    if (dirty_all || b.w <= 0 || b.h <= 0 || x1 <= x0 || y1 <= y0) {
        return;
    }
    b = box_of(x0, y0, x1 - x0, y1 - y0);
    for (int i = 0; i < dirty_count; i++) {
        Box d = dirty[i];
        if (b.x <= d.x + d.w && d.x <= b.x + b.w && b.y <= d.y + d.h && d.y <= b.y + b.h) {
            int ux = min_i(b.x, d.x);
            int uy = min_i(b.y, d.y);
            b = box_of(ux, uy, max_i(b.x + b.w, d.x + d.w) - ux, max_i(b.y + b.h, d.y + d.h) - uy);
            dirty[i] = dirty[--dirty_count];
            i = -1;
        }
    }
    if (dirty_count == MAX_DIRTY) {
        dirty_all = true;
        return;
    }
    dirty[dirty_count++] = b;
}

static void track(Box *drawn, Box now)
{
    if (!same_box(*drawn, now)) {
        mark(*drawn);
        mark(now);
        *drawn = now;
    }
}

static Box cell_box(int col, int row)
{
    return box_of(GRID_X + col * BRICK_W, GRID_Y + row * BRICK_H, BRICK_W, BRICK_H);
}

static Box paddle_box(void)
{
    if (brick.paddle_mode == PADDLE_LASER) {
        return box_of(brick.paddle_x, PADDLE_Y - 3, PADDLE_NORMAL_W, PADDLE_H + 3);
    }
    return box_of(brick.paddle_x, PADDLE_Y, brick.paddle_w, PADDLE_H);
}

static Box ball_box(const Ball *ball)
{
    return ball->live ? box_of(ball->x / SUB, ball->y / SUB, BALL_SIZE, BALL_SIZE) : box_of(0, 0, 0, 0);
}

static Box banner_box(void)
{
    if (brick.banner_timer <= 0 || brick.banner == NO_BANNER) {
        return box_of(0, 0, 0, 0);
    }
    const Art *art = &ART[brick.banner];
    return box_of((GS_W - art->w) / 2, BANNER_Y, art->w, art->h);
}

static void sound(int hertz, int ms, uint8_t wave, int slide, int volume)
{
    gs_blip((uint16_t)hertz, (uint16_t)ms, wave, (int16_t)slide, (uint8_t)volume);
}

static bool load_theme(int theme)
{
    uint8_t header[8 + 8 * 4];
    bg_size = 0;
    bg_theme = theme;
    if (!gs_read("bg.bin", 0, header, 8) || header[0] != 'B' || header[1] != 'K' || header[2] != 'B' ||
        header[3] != 'G') {
        return false;
    }
    uint32_t count = (uint32_t)header[4] | (uint32_t)header[5] << 8;
    if ((uint32_t)theme >= count || count > 4 || !gs_read("bg.bin", 8, header + 8, 8 * count)) {
        return false;
    }
    const uint8_t *entry = header + 8 + 8 * theme;
    uint32_t offset = (uint32_t)entry[0] | (uint32_t)entry[1] << 8 | (uint32_t)entry[2] << 16;
    uint32_t size = (uint32_t)entry[4] | (uint32_t)entry[5] << 8 | (uint32_t)entry[6] << 16;
    if (size > BG_BYTES || size < 2 || !gs_read("bg.bin", offset, bg, size)) {
        return false;
    }
    uint32_t runs = 2u + 2u * bg[0] + 2u * GS_H;
    if (bg[0] == 0 || runs >= size) {
        return false;
    }
    for (int y = 0; y < GS_H; y++) {
        uint32_t row = (uint32_t)bg[2 + 2 * bg[0] + 2 * y] | (uint32_t)bg[3 + 2 * bg[0] + 2 * y] << 8;
        if (runs + row >= size) {
            return false;
        }
    }
    bg_size = size;
    return true;
}

static void use_theme(int theme)
{
    if (theme != bg_theme || !brick.bg_ok) {
        brick.bg_ok = load_theme(theme);
    }
    brick.theme = theme;
}

static void bg_row(GsColor *out, int y, int x0, int w)
{
    if (y < HUD_H) {
        for (int i = 0; i < w; i++) {
            out[i] = HUD_COLOURS[y];
        }
        return;
    }
    if (!brick.bg_ok) {
        for (int i = 0; i < w; i++) {
            int x = x0 + i;
            bool rail = x < FIELD_LEFT || x >= FIELD_RIGHT || y < FIELD_TOP;
            bool edge = x == FIELD_LEFT - 1 || x == FIELD_RIGHT || y == FIELD_TOP - 1;
            out[i] = edge ? RAIL_DARK : rail ? RAIL : (y >= 304 && y < 308) ? SLOT : FIELD;
        }
        return;
    }
    int colours = bg[0];
    const uint8_t *offsets = bg + 2 + 2 * colours;
    const uint8_t *run = offsets + 2 * GS_H + (offsets[2 * y] | offsets[2 * y + 1] << 8);
    const uint8_t *end = bg + bg_size - 1;
    int x = 0;
    while (x < x0 + w && run < end) {
        int length = run[0] + 1;
        int index = run[1] < colours ? run[1] : 0;
        GsColor colour = (GsColor)(bg[2 + 2 * index] | bg[3 + 2 * index] << 8);
        run += 2;
        int from = max_i(x, x0);
        int to = min_i(x + length, x0 + w);
        for (int i = from; i < to; i++) {
            out[i - x0] = colour;
        }
        x += length;
    }
}

static void fill(GsColor *buf, Box t, int x, int y, int w, int h, GsColor colour)
{
    int x0 = max_i(x, t.x);
    int y0 = max_i(y, t.y);
    int x1 = min_i(x + w, t.x + t.w);
    int y1 = min_i(y + h, t.y + t.h);
    for (int yy = y0; yy < y1; yy++) {
        GsColor *row = buf + (yy - t.y) * t.w - t.x;
        for (int xx = x0; xx < x1; xx++) {
            row[xx] = colour;
        }
    }
}

static void shade(GsColor *buf, Box t, Box b)
{
    int x0 = max_i(b.x, t.x);
    int y0 = max_i(b.y, t.y);
    int x1 = min_i(b.x + b.w, t.x + t.w);
    int y1 = min_i(b.y + b.h, t.y + t.h);
    for (int yy = y0; yy < y1; yy++) {
        GsColor *row = buf + (yy - t.y) * t.w - t.x;
        for (int xx = x0; xx < x1; xx++) {
            row[xx] = (GsColor)((row[xx] >> 2) & 0x39E7);
        }
    }
}

static void art(GsColor *buf, Box t, int id, int x, int y, int32_t tint)
{
    const Art *a = &ART[id];
    int x0 = max_i(x, t.x);
    int y0 = max_i(y, t.y);
    int x1 = min_i(x + a->w, t.x + t.w);
    int y1 = min_i(y + a->h, t.y + t.h);
    const GsColor *palette = ART_PALETTES[a->palette];
    const uint8_t *data = ART_DATA + a->offset;
    for (int yy = y0; yy < y1; yy++) {
        GsColor *row = buf + (yy - t.y) * t.w - t.x;
        int base = (yy - y) * a->w - x;
        for (int xx = x0; xx < x1; xx++) {
            int n = base + xx;
            int index = (n & 1) != 0 ? data[n >> 1] & 15 : data[n >> 1] >> 4;
            if (index != 0) {
                row[xx] = tint >= 0 ? (GsColor)tint : palette[index];
            }
        }
    }
}

static void draw_ball(GsColor *buf, Box t, int x, int y)
{
    int x0 = max_i(x, t.x);
    int y0 = max_i(y, t.y);
    int x1 = min_i(x + BALL_SIZE, t.x + t.w);
    int y1 = min_i(y + BALL_SIZE, t.y + t.h);
    for (int yy = y0; yy < y1; yy++) {
        GsColor *row = buf + (yy - t.y) * t.w - t.x;
        for (int xx = x0; xx < x1; xx++) {
            int index = BALL_PIXELS[(yy - y) * BALL_SIZE + xx - x];
            if (index != 0) {
                row[xx] = BALL_COLOURS[index];
            }
        }
    }
}

static int cell_art(const Cell *cell)
{
    switch (cell->kind) {
    case KIND_SPEAKER:
        return ART_SPEAKER_RED + cell->colour;
    case KIND_TAPE:
        return ART_TAPE_RED + cell->colour;
    case KIND_CRATE:
        return ART_CRATE_RED + cell->colour;
    case KIND_HARD:
        return ART_HARD_0 + min_i(cell->hits, 2);
    default:
        return ART_METAL;
    }
}

static void draw_cells(GsColor *buf, Box t)
{
    int c0 = max_i((t.x - GRID_X) / BRICK_W, 0);
    int c1 = min_i((t.x + t.w - 1 - GRID_X) / BRICK_W, BRICK_COLS - 1);
    int r0 = max_i((t.y - GRID_Y) / BRICK_H, 0);
    int r1 = min_i((t.y + t.h - 1 - GRID_Y) / BRICK_H, BRICK_ROWS - 1);
    if (t.y + t.h <= GRID_Y || t.x + t.w <= GRID_X) {
        return;
    }
    for (int r = r0; r <= r1; r++) {
        for (int c = c0; c <= c1; c++) {
            const Cell *cell = &brick.cells[r][c];
            if (cell->kind == KIND_NONE) {
                continue;
            }
            Box b = cell_box(c, r);
            art(buf, t, cell_art(cell), b.x, b.y, -1);
            if (cell->kind == KIND_CRATE && cell->hits > 0) {
                art(buf, t, ART_CRACK_0, b.x, b.y, -1);
            }
        }
    }
}

static void draw_fx(GsColor *buf, Box t)
{
    for (int i = 0; i < MAX_FX; i++) {
        const Fx *fx = &brick.fx[i];
        if (!fx->live) {
            continue;
        }
        if (fx->flash || fx->age < 2) {
            art(buf, t, fx->art, fx->x, fx->y, INK);
            continue;
        }
        int d = (fx->age - 1) * 2;
        int size = 7 - fx->age / 2;
        int cx = fx->x + BRICK_W / 2;
        int cy = fx->y + BRICK_H / 2;
        GsColor colour = TINTS[fx->colour];
        Box clip = box_of(fx->x - FX_PAD, fx->y - FX_PAD, BRICK_W + 2 * FX_PAD, BRICK_H + 2 * FX_PAD);
        int x0 = max_i(t.x, clip.x);
        int y0 = max_i(t.y, clip.y);
        Box inner = box_of(x0, y0, min_i(t.x + t.w, clip.x + clip.w) - x0, min_i(t.y + t.h, clip.y + clip.h) - y0);
        if (inner.w <= 0 || inner.h <= 0) {
            continue;
        }
        for (int s = 0; s < 4; s++) {
            int sx = (s & 1) != 0 ? cx + 2 + d : cx - 2 - d - size;
            int sy = (s & 2) != 0 ? cy + 1 + d / 2 : cy - 1 - d / 2 - size / 2;
            int x = max_i(sx, inner.x);
            int y = max_i(sy, inner.y);
            int w = min_i(sx + size, inner.x + inner.w) - x;
            int h = min_i(sy + size / 2 + 1, inner.y + inner.h) - y;
            if (w > 0 && h > 0) {
                fill(buf, t, x, y, w, h, colour);
            }
        }
    }
}

static void draw_paddle(GsColor *buf, Box t)
{
    bool flash = brick.paddle_flash > 0;
    switch (brick.paddle_mode) {
    case PADDLE_WIDE:
        art(buf, t, flash ? ART_PAD_WIDE_1 : ART_PAD_WIDE_0, brick.paddle_x, PADDLE_Y, -1);
        break;
    case PADDLE_LASER:
        art(buf, t, ART_PAD_LASER, brick.paddle_x, PADDLE_Y - 3, flash ? INK : -1);
        break;
    default:
        art(buf, t, flash ? ART_PAD_NORMAL_1 : ART_PAD_NORMAL_0, brick.paddle_x, PADDLE_Y, -1);
        if (brick.paddle_mode == PADDLE_STICKY) {
            fill(buf, t, brick.paddle_x + 3, PADDLE_Y, brick.paddle_w - 6, 2, GLUE);
        }
        break;
    }
}

static void draw_map(GsColor *buf, Box t)
{
    const char *level = BRICK_LEVELS[brick.selected];
    shade(buf, t, box_of(MAP_X - 6, MAP_Y - 6, BRICK_COLS * MAP_CELL_W + 12, BRICK_ROWS * MAP_CELL_H + 12));
    for (int i = 0; level[i] != '\0' && i < BRICK_COLS * BRICK_ROWS; i++) {
        char code = level[i];
        if (code == '.') {
            continue;
        }
        int tint = 7;
        for (int k = 0; k < 6; k++) {
            if (code == SPEAKER_CODES[k] || code == TAPE_CODES[k] || code == CRATE_CODES[k]) {
                tint = k;
            }
        }
        tint = code == 'H' ? 6 : tint;
        fill(buf, t, MAP_X + (i % BRICK_COLS) * MAP_CELL_W, MAP_Y + (i / BRICK_COLS) * MAP_CELL_H, MAP_CELL_W - 1,
             MAP_CELL_H - 1, TINTS[tint]);
    }
}

static void draw_title(GsColor *buf, Box t)
{
    static const uint8_t ROW[BRICK_COLS] = {ART_SPEAKER_RED,  ART_TAPE_YELLOW, ART_CRATE_GREEN, ART_METAL,
                                            ART_SPEAKER_CYAN, ART_HARD_0,      ART_TAPE_VIOLET, ART_CRATE_ORANGE};
    for (int i = 0; i < BRICK_COLS; i++) {
        art(buf, t, ROW[i], GRID_X + i * BRICK_W, 114, -1);
    }
    draw_map(buf, t);
    art(buf, t, ART_CAP_MULTI_0, 30, 186, -1);
    art(buf, t, ART_CAP_LASER_1, 194, 160, -1);
    art(buf, t, ART_PAD_WIDE_0, 96, PADDLE_Y, -1);
    draw_ball(buf, t, 128, 284);
}

static void draw_hud(void)
{
    char text[TEXT_CHARS];
    put_number(text, brick.score, 6);
    gs_text(6, 2, text, GS_FONT_SMALL, INK, GS_NONE);
    char *p = put_text(text, "LV ");
    put_number(p, (uint32_t)brick.level + 1u, 2);
    gs_text((GS_W - gs_text_width(text, GS_FONT_SMALL)) / 2, 2, text, GS_FONT_SMALL, GOLD, GS_NONE);
    p = put_text(text, "x");
    put_number(p, (uint32_t)brick.lives, 1);
    gs_text(GS_W - 22, 2, text, GS_FONT_SMALL, INK, GS_NONE);
}

static void render(Box t)
{
    GsColor *buf = gs_buffer();
    for (int y = t.y; y < t.y + t.h; y++) {
        bg_row(buf + (y - t.y) * t.w, y, t.x, t.w);
    }
    if (brick.mode == MODE_TITLE) {
        draw_title(buf, t);
    } else {
        draw_cells(buf, t);
        draw_fx(buf, t);
        for (int i = 0; i < MAX_CAPSULES; i++) {
            const Capsule *c = &brick.capsules[i];
            if (c->live) {
                art(buf, t, CAPSULE_ART[c->type] + (int)((gs_frame() >> 3) & 1u), c->x, c->y / SUB, -1);
            }
        }
        for (int i = 0; i < MAX_SHOTS; i++) {
            if (brick.shots[i].live) {
                art(buf, t, ART_SHOT, brick.shots[i].x, brick.shots[i].y, -1);
            }
        }
        if (brick.mode != MODE_OVER && brick.mode != MODE_WIN) {
            draw_paddle(buf, t);
        }
        for (int i = 0; i < MAX_BALLS; i++) {
            if (brick.balls[i].live) {
                draw_ball(buf, t, brick.balls[i].x / SUB, brick.balls[i].y / SUB);
            }
        }
        Box banner = banner_box();
        if (banner.w > 0) {
            art(buf, t, brick.banner, banner.x, banner.y, -1);
        }
        art(buf, t, ART_ICON_LIFE, GS_W - 40, 6, -1);
    }
    for (int i = 0; i < text_count; i++) {
        if (texts[i].plate) {
            Box b = texts[i].box;
            shade(buf, t, box_of(b.x - 6, b.y - 2, b.w + 12, b.h + 4));
        }
    }
    if (brick.mode != MODE_TITLE && t.y < HUD_H) {
        draw_hud();
    }
    for (int i = 0; i < text_count; i++) {
        if (overlaps(texts[i].box, t)) {
            gs_text(texts[i].box.x, texts[i].box.y, texts[i].s, texts[i].font, texts[i].colour, GS_NONE);
        }
    }
}

static void present(void)
{
    if (dirty_all) {
        dirty_all = false;
        dirty_count = 1;
        dirty[0] = box_of(0, 0, GS_W, GS_H);
    }
    for (int i = 0; i < dirty_count; i++) {
        Box d = dirty[i];
        int rows = GS_BOX_PIXELS / d.w;
        for (int top = d.y; top < d.y + d.h; top += rows) {
            Box t = box_of(d.x, top, d.w, min_i(rows, d.y + d.h - top));
            if (gs_begin(t.x, t.y, t.w, t.h, GS_NONE)) {
                int bx, by, bw, bh;
                if (gs_box_area(&bx, &by, &bw, &bh)) {
                    t = box_of(bx, by, bw, bh);
                }
                render(t);
                gs_end();
            }
        }
    }
    dirty_count = 0;
}

static void add_text(int y, const char *s, int font, GsColor colour, bool plate)
{
    if (text_count == MAX_TEXTS) {
        return;
    }
    Text *text = &texts[text_count++];
    put_text(text->s, s);
    int w = gs_text_width(s, font);
    text->box = box_of((GS_W - w) / 2, y, w, gs_text_height(font));
    text->font = (uint8_t)font;
    text->colour = colour;
    text->plate = plate;
}

static void set_texts(void)
{
    char line[TEXT_CHARS];
    for (int i = 0; i < text_count; i++) {
        Box b = texts[i].box;
        mark(texts[i].plate ? box_of(b.x - 6, b.y - 2, b.w + 12, b.h + 4) : b);
    }
    text_count = 0;
    char *p;
    switch (brick.mode) {
    case MODE_TITLE:
        add_text(22, "CRATE", GS_FONT_BIG_3X, GOLD, false);
        add_text(72, "BREAKER", GS_FONT_BIG_2X, AQUA, false);
        p = put_text(line, "< ");
        p = put_number(p, (uint32_t)brick.selected + 1u, 1);
        p = put_text(p, ". ");
        p = put_text(p, level_name(brick.selected));
        put_text(p, " >");
        add_text(216, line, GS_FONT_BIG, INK, true);
        p = put_text(line, gs_tr("Unlocked ", "Sbloccati "));
        p = put_number(p, (uint32_t)brick.unlocked, 1);
        put_text(p, gs_tr(" of 20", " su 20"));
        add_text(240, line, GS_FONT_SMALL, DIM, true);
        add_text(258, gs_tr("Wheel: level   OK: play", "Rotella: livello   OK: gioca"),
                 GS_FONT_SMALL, INK, true);
        p = put_text(line, gs_tr("Best ", "Record "));
        put_number(p, brick.best, 6);
        add_text(276, line, GS_FONT_SMALL, GOLD, true);
        break;
    case MODE_SERVE:
        p = put_text(line, gs_tr("Level ", "Livello "));
        p = put_number(p, (uint32_t)brick.level + 1u, 1);
        p = put_text(p, ": ");
        put_text(p, level_name(brick.level));
        add_text(244, line, GS_FONT_SMALL, GOLD, true);
        add_text(264, gs_tr("OK: launch", "OK: lancia"), GS_FONT_SMALL, INK, true);
        break;
    case MODE_CLEAR:
        p = put_text(line, "Bonus ");
        put_number(p, 500u + 100u * (uint32_t)brick.level, 1);
        add_text(BANNER_Y + 24, line, GS_FONT_SMALL, GOLD, true);
        break;
    case MODE_OVER:
    case MODE_WIN:
        if (brick.mode == MODE_WIN) {
            add_text(108, gs_tr("ALL CLEAR", "COMPLETO!"), GS_FONT_BIG_2X, GOLD, true);
        } else {
            add_text(108, gs_tr("GAME OVER", "FINE PARTITA"), GS_FONT_BIG_2X, INK, true);
        }
        p = put_text(line, gs_tr("Score ", "Punti "));
        put_number(p, brick.score, 1);
        add_text(156, line, GS_FONT_BIG, INK, true);
        if (brick.new_best) {
            add_text(180, gs_tr("New best!", "Nuovo record!"), GS_FONT_SMALL, GOLD, true);
        } else if (brick.mode == MODE_WIN) {
            add_text(180, gs_tr("Every crate broken", "Tutte le casse rotte"), GS_FONT_SMALL, GOLD,
                     true);
        } else {
            add_text(180, gs_tr("Keep digging", "Non mollare"), GS_FONT_SMALL, GOLD, true);
        }
        add_text(214, gs_tr("OK: title", "OK: titolo"), GS_FONT_SMALL, DIM, true);
        break;
    default:
        break;
    }
    for (int i = 0; i < text_count; i++) {
        Box b = texts[i].box;
        mark(texts[i].plate ? box_of(b.x - 6, b.y - 2, b.w + 12, b.h + 4) : b);
    }
}

static void show_banner(int id)
{
    mark(banner_box());
    brick.banner = (uint8_t)id;
    brick.banner_timer = BANNER_FRAMES;
    mark(banner_box());
}

static void write_save(void)
{
    if (!brick.save_dirty) {
        return;
    }
    Save save = {0};
    save.magic = BRICK_SAVE_MAGIC;
    save.best = brick.best;
    save.unlocked = (uint8_t)brick.unlocked;
    save.muted = gs_sound_enabled() ? 0 : 1;
    save.best_level = (uint8_t)brick.best_level;
    if (gs_write("save.bin", &save, sizeof save)) {
        brick.save_dirty = false;
    }
}

static void add_score(uint32_t points)
{
    brick.score += points;
    brick.hud_dirty = true;
    if (brick.score > brick.best) {
        brick.best = brick.score;
        brick.new_best = true;
        brick.save_dirty = true;
    }
}

void brick_clear_grid(void)
{
    for (int r = 0; r < BRICK_ROWS; r++) {
        for (int c = 0; c < BRICK_COLS; c++) {
            brick.cells[r][c] = (Cell){0};
        }
    }
    brick.remaining = 0;
}

void brick_set_cell(int col, int row, char code)
{
    Cell cell = {0};
    for (int k = 0; k < 6; k++) {
        if (code == SPEAKER_CODES[k]) {
            cell = (Cell){KIND_SPEAKER, (uint8_t)k, 0};
        } else if (code == TAPE_CODES[k]) {
            cell = (Cell){KIND_TAPE, (uint8_t)k, 0};
        } else if (code == CRATE_CODES[k]) {
            cell = (Cell){KIND_CRATE, (uint8_t)k, 0};
        }
    }
    cell = code == 'H' ? (Cell){KIND_HARD, 6, 0} : code == 'M' ? (Cell){KIND_METAL, 7, 0} : cell;
    Cell *old = &brick.cells[row][col];
    brick.remaining -= old->kind != KIND_NONE && old->kind != KIND_METAL;
    brick.remaining += cell.kind != KIND_NONE && cell.kind != KIND_METAL;
    *old = cell;
    mark(cell_box(col, row));
}

int brick_ball_vx(const Ball *ball)
{
    int v = brick.speed * SIN_Q12[abs_i(ball->angle)] / 4096;
    return ball->angle < 0 ? -v : v;
}

int brick_ball_vy(const Ball *ball)
{
    return ball->ydir * (brick.speed * COS_Q12[abs_i(ball->angle)] / 4096);
}

static int clamp_angle(int a)
{
    return a > MAX_ANGLE ? MAX_ANGLE : a < -MAX_ANGLE ? -MAX_ANGLE : a;
}

static void stall_nudge(Ball *ball)
{
    if (brick.stall < STALL_FRAMES) {
        return;
    }
    int a = abs_i(ball->angle);
    a = a < 10 ? a + 2 : a - 3;
    ball->angle = (int8_t)(ball->angle < 0 ? -a : a);
    brick.stall = 0;
}

static void add_fx(int col, int row, bool flash)
{
    Box b = cell_box(col, row);
    int slot = 0;
    for (int i = 0; i < MAX_FX; i++) {
        if (!brick.fx[i].live) {
            slot = i;
            break;
        }
        if (brick.fx[i].age > brick.fx[slot].age) {
            slot = i;
        }
    }
    Fx *fx = &brick.fx[slot];
    if (fx->live) {
        mark(box_of(fx->x - FX_PAD, fx->y - FX_PAD, BRICK_W + 2 * FX_PAD, BRICK_H + 2 * FX_PAD));
    }
    const Cell *cell = &brick.cells[row][col];
    *fx = (Fx){b.x, b.y, (uint8_t)cell_art(cell), cell->colour, 0, true, flash};
}

void brick_drop_capsule(PowerType type, int x, int y)
{
    for (int i = 0; i < MAX_CAPSULES; i++) {
        Capsule *c = &brick.capsules[i];
        if (!c->live) {
            c->live = true;
            c->type = (uint8_t)type;
            c->x = (int16_t)max_i(FIELD_LEFT, min_i(x, FIELD_RIGHT - CAPSULE_W));
            c->y = y * SUB;
            return;
        }
    }
}

static void maybe_drop(int col, int row)
{
    if (gs_rand_below(100) >= DROP_PERCENT) {
        return;
    }
    uint32_t pick = gs_rand_below(100);
    int type = 0;
    while (type < POWER_COUNT - 1 && pick >= POWER_WEIGHTS[type]) {
        pick -= POWER_WEIGHTS[type];
        type++;
    }
    if (type == POWER_LIFE && brick.lives >= MAX_LIVES) {
        type = POWER_WIDE;
    }
    Box b = cell_box(col, row);
    brick_drop_capsule((PowerType)type, b.x + (BRICK_W - CAPSULE_W) / 2, b.y + 2);
}

static bool damage(int col, int row)
{
    Cell *cell = &brick.cells[row][col];
    if (cell->kind == KIND_NONE) {
        return false;
    }
    if (cell->kind == KIND_METAL) {
        add_fx(col, row, true);
        sound(1400, 30, GS_WAVE_NOISE, -200, 45);
        return true;
    }
    int needed = cell->kind == KIND_CRATE ? 2 : cell->kind == KIND_HARD ? 3 : 1;
    cell->hits++;
    mark(cell_box(col, row));
    brick.stall = 0;
    if (cell->hits < needed) {
        sound(300 + 40 * cell->hits, 50, GS_WAVE_SQUARE, -30, 55);
        add_score(10);
        return true;
    }
    add_fx(col, row, false);
    add_score((uint32_t)POINTS[cell->kind] + 10u * (uint32_t)brick.level);
    cell->kind = KIND_NONE;
    brick.remaining--;
    sound(520 + 30 * (BRICK_ROWS - row), 60, GS_WAVE_TRIANGLE, 60, 70);
    maybe_drop(col, row);
    return true;
}

static bool hit_cells(const Ball *ball)
{
    int x = ball->x / SUB;
    int y = ball->y / SUB;
    if (y + BALL_SIZE <= GRID_Y || y >= GRID_Y + BRICK_ROWS * BRICK_H) {
        return false;
    }
    int c0 = max_i((x - GRID_X) / BRICK_W, 0);
    int c1 = min_i((x + BALL_SIZE - 1 - GRID_X) / BRICK_W, BRICK_COLS - 1);
    int r0 = max_i((y - GRID_Y) / BRICK_H, 0);
    int r1 = min_i((y + BALL_SIZE - 1 - GRID_Y) / BRICK_H, BRICK_ROWS - 1);
    bool hit = false;
    for (int r = r0; r <= r1; r++) {
        for (int c = c0; c <= c1; c++) {
            hit |= damage(c, r);
        }
    }
    return hit;
}

static int paddle_angle(const Ball *ball)
{
    int offset = (ball->x / SUB + BALL_SIZE / 2) - (brick.paddle_x + brick.paddle_w / 2);
    int half = brick.paddle_w / 2 + BALL_SIZE / 2;
    int a = clamp_angle(offset * MAX_ANGLE / half);
    if (a == 0) {
        a = ball->angle < 0 ? -1 : 1;
    }
    return a;
}

static void release(Ball *ball)
{
    ball->stuck = false;
    ball->ydir = -1;
    ball->angle = (int8_t)paddle_angle(ball);
    if (abs_i(ball->angle) < 2) {
        ball->angle = (int8_t)(ball->angle < 0 ? -2 : 2);
    }
    sound(660, 60, GS_WAVE_TRIANGLE, 80, 60);
}

static void bounce_paddle(Ball *ball)
{
    ball->y = (PADDLE_Y - BALL_SIZE) * SUB;
    ball->ydir = -1;
    ball->angle = (int8_t)paddle_angle(ball);
    brick.paddle_flash = 4;
    brick.stall = 0;
    if (brick.speed < brick.base_speed + SPEED_RAMP) {
        brick.speed += SPEED_STEP;
    }
    if (brick.paddle_mode == PADDLE_STICKY) {
        ball->stuck = true;
        ball->stick = (int16_t)(ball->x / SUB - brick.paddle_x);
        brick.stick_timer = STICK_FRAMES;
        sound(240, 40, GS_WAVE_TRIANGLE, 0, 55);
        return;
    }
    sound(440 + 12 * abs_i(ball->angle), 50, GS_WAVE_TRIANGLE, 20, 65);
}

static void move_ball(Ball *ball)
{
    int vx = brick_ball_vx(ball);
    int vy = brick_ball_vy(ball);
    int steps = max_i(abs_i(vx), abs_i(vy)) / (2 * SUB) + 1;
    for (int i = 0; i < steps && ball->live && !ball->stuck; i++) {
        int dx = brick_ball_vx(ball) / steps;
        ball->x += dx;
        if (ball->x < FIELD_LEFT * SUB) {
            ball->x = 2 * FIELD_LEFT * SUB - ball->x;
            ball->angle = (int8_t)abs_i(ball->angle);
            stall_nudge(ball);
        } else if (ball->x + BALL_SIZE * SUB > FIELD_RIGHT * SUB) {
            ball->x = 2 * (FIELD_RIGHT - BALL_SIZE) * SUB - ball->x;
            ball->angle = (int8_t)-abs_i(ball->angle);
            stall_nudge(ball);
        } else if (hit_cells(ball)) {
            ball->x -= dx;
            ball->angle = (int8_t)-ball->angle;
            stall_nudge(ball);
        }
        int dy = brick_ball_vy(ball) / steps;
        int old_bottom = ball->y + BALL_SIZE * SUB;
        ball->y += dy;
        int bottom = ball->y + BALL_SIZE * SUB;
        int left = ball->x / SUB;
        if (ball->y < FIELD_TOP * SUB) {
            ball->y = 2 * FIELD_TOP * SUB - ball->y;
            ball->ydir = 1;
            stall_nudge(ball);
        } else if (hit_cells(ball)) {
            ball->y -= dy;
            ball->ydir = (int8_t)-ball->ydir;
            stall_nudge(ball);
        } else if (ball->ydir > 0 && old_bottom <= PADDLE_Y * SUB && bottom > PADDLE_Y * SUB &&
                   left + BALL_SIZE > brick.paddle_x && left < brick.paddle_x + brick.paddle_w) {
            bounce_paddle(ball);
        } else if (ball->y >= GS_H * SUB) {
            ball->live = false;
        }
    }
}

static void clear_objects(void)
{
    for (int i = 0; i < MAX_BALLS; i++) {
        brick.balls[i].live = false;
    }
    for (int i = 0; i < MAX_CAPSULES; i++) {
        brick.capsules[i].live = false;
    }
    for (int i = 0; i < MAX_SHOTS; i++) {
        brick.shots[i].live = false;
    }
}

static void set_paddle_mode(PaddleMode mode)
{
    int w = mode == PADDLE_WIDE ? PADDLE_WIDE_W : PADDLE_NORMAL_W;
    brick.paddle_x += (brick.paddle_w - w) / 2;
    brick.paddle_x = max_i(FIELD_LEFT, min_i(brick.paddle_x, FIELD_RIGHT - w));
    brick.paddle_w = w;
    brick.paddle_mode = mode;
    for (int i = 0; i < MAX_BALLS; i++) {
        Ball *ball = &brick.balls[i];
        if (ball->stuck) {
            ball->stick = (int16_t)max_i(0, min_i(ball->stick, w - BALL_SIZE));
        }
    }
    mark(brick.paddle_drawn);
}

static void serve(void)
{
    clear_objects();
    brick.speed = brick.base_speed;
    brick.stall = 0;
    brick.stick_timer = 0;
    Ball *ball = &brick.balls[0];
    ball->live = true;
    ball->stuck = true;
    ball->stick = (int16_t)(brick.paddle_w / 2 - BALL_SIZE / 2 + 4);
    ball->x = (brick.paddle_x + ball->stick) * SUB;
    ball->y = (PADDLE_Y - BALL_SIZE) * SUB;
    ball->angle = 2;
    ball->ydir = -1;
    brick.mode = MODE_SERVE;
    set_texts();
}

static void reset_paddle(void)
{
    brick.paddle_mode = PADDLE_NORMAL;
    brick.paddle_w = PADDLE_NORMAL_W;
    brick.paddle_x = (GS_W - PADDLE_NORMAL_W) / 2;
}

static void load_level(int level)
{
    brick.level = level;
    brick_clear_grid();
    const char *rows = BRICK_LEVELS[level];
    for (int i = 0; rows[i] != '\0' && i < BRICK_COLS * BRICK_ROWS; i++) {
        brick_set_cell(i % BRICK_COLS, i / BRICK_COLS, rows[i]);
    }
    brick.base_speed = SPEED_BASE + SPEED_LEVEL * level;
    for (int i = 0; i < MAX_FX; i++) {
        brick.fx[i].live = false;
    }
    brick.banner_timer = 0;
    use_theme(level % 4);
    reset_paddle();
    dirty_all = true;
}

void brick_begin(int level)
{
    brick.score = 0;
    brick.lives = START_LIVES;
    brick.new_best = false;
    brick.hud_dirty = true;
    load_level(level);
    serve();
}

static void go_title(void)
{
    brick.mode = MODE_TITLE;
    brick.selected = brick.unlocked - 1;
    clear_objects();
    use_theme(TITLE_THEME);
    dirty_all = true;
    set_texts();
}

static void split_balls(void)
{
    int count = 0;
    for (int i = 0; i < MAX_BALLS; i++) {
        count += brick.balls[i].live;
    }
    for (int i = 0, made = 0; i < MAX_BALLS && made < count; i++) {
        Ball *ball = &brick.balls[i];
        if (!ball->live) {
            continue;
        }
        made++;
        if (ball->stuck) {
            release(ball);
        }
        for (int k = -1; k <= 1; k += 2) {
            for (int j = 0; j < MAX_BALLS; j++) {
                Ball *copy = &brick.balls[j];
                if (!copy->live) {
                    *copy = *ball;
                    copy->drawn = box_of(0, 0, 0, 0);
                    int a = clamp_angle(ball->angle + 5 * k);
                    copy->angle = (int8_t)(a == 0 ? k : a);
                    break;
                }
            }
        }
    }
    show_banner(ART_WORD_MULTIBALL);
}

static void apply_power(PowerType type)
{
    add_score(100);
    sound(880, 90, GS_WAVE_SQUARE, 120, 55);
    switch (type) {
    case POWER_WIDE:
        set_paddle_mode(PADDLE_WIDE);
        break;
    case POWER_LASER:
        set_paddle_mode(PADDLE_LASER);
        break;
    case POWER_STICKY:
        set_paddle_mode(PADDLE_STICKY);
        break;
    case POWER_MULTI:
        split_balls();
        break;
    case POWER_SLOW:
        brick.speed = max_i(SPEED_MIN, brick.base_speed * 2 / 3);
        break;
    default:
        brick.lives = min_i(brick.lives + 1, MAX_LIVES);
        brick.hud_dirty = true;
        break;
    }
}

static void move_paddle(int32_t wheel)
{
    int m = abs_i((int)wheel);
    brick.wheel_rate = (brick.wheel_rate + m * 4) / 2;
    int step = brick.wheel_rate <= 4 ? 2 : brick.wheel_rate <= 12 ? 3 : brick.wheel_rate <= 24 ? 5 : 7;
    brick.paddle_x += (int)wheel * step;
    brick.paddle_x = max_i(FIELD_LEFT, min_i(brick.paddle_x, FIELD_RIGHT - brick.paddle_w));
}

static void fire_laser(const GsInput *input)
{
    if (brick.shot_cooldown > 0) {
        brick.shot_cooldown--;
    }
    bool fire = (input->pressed & GS_BTN_UP) != 0 || ((input->down & GS_BTN_UP) != 0 && brick.shot_cooldown == 0);
    if (brick.paddle_mode != PADDLE_LASER || !fire || brick.shot_cooldown > 0) {
        return;
    }
    int free = 0;
    for (int i = 0; i < MAX_SHOTS; i++) {
        free += !brick.shots[i].live;
    }
    if (free < 2) {
        return;
    }
    int xs[2] = {brick.paddle_x + 3, brick.paddle_x + PADDLE_NORMAL_W - 5};
    for (int k = 0, i = 0; k < 2 && i < MAX_SHOTS; i++) {
        Shot *shot = &brick.shots[i];
        if (!shot->live) {
            shot->live = true;
            shot->x = (int16_t)xs[k++];
            shot->y = PADDLE_Y - 3 - SHOT_H;
        }
    }
    brick.shot_cooldown = 8;
    sound(1800, 40, GS_WAVE_SQUARE, -600, 35);
}

static void update_shots(void)
{
    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot *shot = &brick.shots[i];
        for (int step = 0; step < 2 && shot->live; step++) {
            shot->y = (int16_t)(shot->y - SHOT_SPEED / 2);
            int col = (shot->x - GRID_X) / BRICK_W;
            int row = (shot->y - GRID_Y) / BRICK_H;
            if (shot->y < FIELD_TOP) {
                shot->live = false;
            } else if (shot->y >= GRID_Y && row < BRICK_ROWS && col >= 0 && col < BRICK_COLS &&
                       brick.cells[row][col].kind != KIND_NONE) {
                damage(col, row);
                shot->live = false;
            }
        }
        track(&shot->drawn, shot->live ? box_of(shot->x, shot->y, 1, SHOT_H) : box_of(0, 0, 0, 0));
    }
}

static void update_capsules(void)
{
    Box paddle = box_of(brick.paddle_x, PADDLE_Y, brick.paddle_w, PADDLE_H);
    for (int i = 0; i < MAX_CAPSULES; i++) {
        Capsule *c = &brick.capsules[i];
        if (c->live) {
            c->y += CAPSULE_SPEED;
            Box b = box_of(c->x, c->y / SUB, CAPSULE_W, CAPSULE_H);
            if (overlaps(b, paddle)) {
                c->live = false;
                apply_power((PowerType)c->type);
            } else if (b.y >= GS_H) {
                c->live = false;
            }
        }
        Box now = c->live ? box_of(c->x, c->y / SUB, CAPSULE_W, CAPSULE_H) : box_of(0, 0, 0, 0);
        mark(c->drawn);
        mark(now);
        c->drawn = now;
    }
}

static void update_fx(void)
{
    for (int i = 0; i < MAX_FX; i++) {
        Fx *fx = &brick.fx[i];
        if (!fx->live) {
            continue;
        }
        mark(box_of(fx->x - FX_PAD, fx->y - FX_PAD, BRICK_W + 2 * FX_PAD, BRICK_H + 2 * FX_PAD));
        fx->age++;
        if (fx->age >= (fx->flash ? FX_FLASH_FRAMES : FX_BREAK_FRAMES)) {
            fx->live = false;
        }
    }
}

static void lose_life(void)
{
    brick.lives--;
    brick.hud_dirty = true;
    clear_objects();
    set_paddle_mode(PADDLE_NORMAL);
    sound(220, 300, GS_WAVE_SQUARE, -120, 70);
    if (brick.lives <= 0) {
        brick.mode = MODE_OVER;
        brick.lives = 0;
        write_save();
        dirty_all = true;
        set_texts();
        return;
    }
    brick.mode = MODE_LOST;
    brick.timer = LOST_FRAMES;
    show_banner(ART_WORD_BALL_LOST);
}

static void clear_level(void)
{
    brick.mode = MODE_CLEAR;
    brick.timer = CLEAR_FRAMES;
    add_score(500u + 100u * (uint32_t)brick.level);
    if (brick.level + 2 > brick.unlocked) {
        brick.unlocked = min_i(brick.level + 2, LEVEL_COUNT);
        brick.save_dirty = true;
    }
    if (brick.level + 1 > brick.best_level) {
        brick.best_level = brick.level + 1;
        brick.save_dirty = true;
    }
    write_save();
    show_banner(ART_WORD_STAGE_CLEAR);
    brick.banner_timer = CLEAR_FRAMES;
    set_texts();
    sound(784, 200, GS_WAVE_TRIANGLE, 200, 70);
}

static void play(const GsInput *input)
{
    move_paddle(input->wheel);
    bool launch = (input->pressed & GS_BTN_OK) != 0;
    if (brick.stick_timer > 0 && --brick.stick_timer == 0) {
        launch = true;
    }
    for (int i = 0; i < MAX_BALLS; i++) {
        Ball *ball = &brick.balls[i];
        if (ball->live && ball->stuck) {
            ball->x = (brick.paddle_x + ball->stick) * SUB;
            ball->y = (PADDLE_Y - BALL_SIZE) * SUB;
            if (launch) {
                release(ball);
            }
        }
    }
    if (brick.mode == MODE_SERVE) {
        if (!launch) {
            return;
        }
        brick.mode = MODE_RUN;
        set_texts();
    }
    fire_laser(input);
    brick.stall++;
    int live = 0;
    for (int i = 0; i < MAX_BALLS; i++) {
        Ball *ball = &brick.balls[i];
        if (ball->live) {
            move_ball(ball);
            live += ball->live;
        }
    }
    update_shots();
    update_capsules();
    if (brick.remaining <= 0) {
        clear_level();
    } else if (live == 0) {
        lose_life();
    }
}

static void next_level(void)
{
    if (brick.level + 1 >= LEVEL_COUNT) {
        brick.mode = MODE_WIN;
        clear_objects();
        write_save();
        dirty_all = true;
        set_texts();
        sound(1046, 400, GS_WAVE_TRIANGLE, 300, 70);
        return;
    }
    load_level(brick.level + 1);
    brick.hud_dirty = true;
    serve();
}

static void track_all(void)
{
    if (brick.paddle_flash > 0 && --brick.paddle_flash <= 1) {
        mark(brick.paddle_drawn);
    }
    bool hidden = brick.mode == MODE_TITLE || brick.mode == MODE_OVER || brick.mode == MODE_WIN;
    track(&brick.paddle_drawn, hidden ? box_of(0, 0, 0, 0) : paddle_box());
    for (int i = 0; i < MAX_BALLS; i++) {
        track(&brick.balls[i].drawn, ball_box(&brick.balls[i]));
    }
    for (int i = 0; i < MAX_SHOTS; i++) {
        if (!brick.shots[i].live) {
            track(&brick.shots[i].drawn, box_of(0, 0, 0, 0));
        }
    }
    for (int i = 0; i < MAX_CAPSULES; i++) {
        if (!brick.capsules[i].live) {
            track(&brick.capsules[i].drawn, box_of(0, 0, 0, 0));
        }
    }
    if (brick.banner_timer > 0 && --brick.banner_timer == 0) {
        Box b = (Box){(int16_t)((GS_W - ART[brick.banner].w) / 2), BANNER_Y, ART[brick.banner].w, ART[brick.banner].h};
        mark(b);
    }
    if (brick.hud_dirty) {
        brick.hud_dirty = false;
        mark(box_of(0, 0, GS_W, HUD_H));
    }
}

static void frame(const GsInput *input)
{
    if ((input->held & GS_BTN_DOWN) != 0) {
        gs_sound_enable(!gs_sound_enabled());
        brick.save_dirty = true;
        sound(990, 60, GS_WAVE_SQUARE, 0, 50);
    }
    switch (brick.mode) {
    case MODE_TITLE:
        if ((input->pressed & GS_BTN_OK) != 0) {
            brick_begin(brick.selected);
        } else if (input->wheel != 0) {
            int selected = max_i(0, min_i(brick.selected + (input->wheel > 0 ? 1 : -1), brick.unlocked - 1));
            if (selected != brick.selected) {
                brick.selected = selected;
                mark(box_of(MAP_X - 6, MAP_Y - 6, BRICK_COLS * MAP_CELL_W + 12, BRICK_ROWS * MAP_CELL_H + 12));
                set_texts();
                sound(700 + 20 * selected, 30, GS_WAVE_SQUARE, 0, 40);
            }
        }
        break;
    case MODE_SERVE:
    case MODE_RUN:
        play(input);
        update_fx();
        break;
    case MODE_CLEAR:
        update_fx();
        if (--brick.timer <= 0) {
            next_level();
        }
        break;
    case MODE_LOST:
        move_paddle(input->wheel);
        update_fx();
        if (--brick.timer <= 0) {
            serve();
        }
        break;
    case MODE_OVER:
    case MODE_WIN:
        if ((input->pressed & GS_BTN_OK) != 0) {
            go_title();
        }
        break;
    }
    track_all();
    present();
}

static void redraw(void)
{
    dirty_all = true;
    present();
}

static void start(void)
{
    brick = (Brick){0};
    dirty_count = 0;
    text_count = 0;
    bg_theme = -1;
    brick.banner = NO_BANNER;
    brick.unlocked = 1;
    Save save;
    if (gs_read("save.bin", 0, &save, sizeof save) && save.magic == BRICK_SAVE_MAGIC) {
        brick.best = save.best;
        brick.unlocked = max_i(1, min_i(save.unlocked, LEVEL_COUNT));
        brick.best_level = min_i(save.best_level, LEVEL_COUNT);
        gs_sound_enable(save.muted == 0);
    }
    reset_paddle();
    go_title();
}

static void leave(void)
{
    write_save();
}

const GsGame brick_game = {.fps = 30,
                           .background = GS_RGB(24, 20, 41),
                           .start = start,
                           .frame = frame,
                           .redraw = redraw,
                           .leave = leave};

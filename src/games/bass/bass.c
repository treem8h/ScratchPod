#include <stddef.h>

#include "bass.h"
#include "sprites.h"

enum {
    TOP = 18,
    GROUND = 302,
    FIELD_END = 303,
    HUD_H = 17,
    PIVOT_X = 120,
    PIVOT_Y = 289,
    SHIELD_Y = 300,
    SHIELD_R = 30,
    ANGLE_MAX = 56,
    BARREL = 22,
    HORIZON = 250,
    VANISH_Y = 230,
    GRID_LINES = 8,
    STARS = 44,
    SIDE_SLOTS = 9,
    PILE_SLOTS = 18,
    SPEAKER_H = 9,
    MARCH_AT = 4,
    MAX_PARAS = 16,
    MAX_PLANES = 10,
    MAX_BOLTS = 12,
    MAX_SHOTS = 10,
    MAX_BOOMS = 8,
    MAX_SPARKS = 64,
    MAX_POPUPS = 5,
    MAX_TEXTS = 8,
    S_PILE = 0,
    S_CANNON = S_PILE + PILE_SLOTS,
    S_PARA = S_CANNON + 1,
    S_PLANE = S_PARA + MAX_PARAS,
    S_BOSS = S_PLANE + MAX_PLANES,
    S_BOLT = S_BOSS + 1,
    S_SHOT = S_BOLT + MAX_BOLTS,
    S_BOOM = S_SHOT + MAX_SHOTS,
    S_SPARK = S_BOOM + MAX_BOOMS,
    S_POPUP = S_SPARK + MAX_SPARKS,
    S_HPBAR = S_POPUP + MAX_POPUPS,
    S_TEXT = S_HPBAR + 1,
    SLOTS = S_TEXT + MAX_TEXTS,
    MAX_RECTS = 2 * SLOTS,
    HEAT_MAX = 100,
    HEAT_SHOT = 8,
    HEAT_RESUME = 20,
    FIRE_EVERY = 5,
    SHIELD_FRAMES = 90,
    SHIELD_COOL = 240,
    BOMBS_START = 3,
    BOMBS_MAX = 5,
    LIVES = 3,
    BOSS_W = 76,
    BOSS_H = 48,
    BOSS_Y = 26,
    RING_SPEED = 9,
    RING_SPARKS = 32,
    CENTER = -1000,
    SAVE_MAGIC = 0x53534142
};

typedef enum Kind {
    K_NONE,
    K_SPRITE,
    K_PILE,
    K_CANNON,
    K_SHOT,
    K_FILL,
    K_TEXT,
    K_BOSS,
    K_HPBAR
} Kind;

typedef enum PlaneType {
    PLANE_PINK,
    PLANE_YELLOW,
    PLANE_DIVER
} PlaneType;

typedef struct Item {
    int16_t x;
    int16_t y;
    uint8_t w;
    uint8_t h;
    uint8_t kind;
    uint8_t font;
    uint16_t look;
    GsColor color;
    const void *ref;
} Item;

typedef struct Rect {
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
} Rect;

typedef struct Plane {
    bool on;
    bool diving;
    uint8_t type;
    int dir;
    int x;
    int y;
    int vx;
    int vy;
    int drops[2];
    int dive_x;
} Plane;

typedef struct Para {
    uint8_t state;
    int slot;
    int x;
    int y;
    int vy;
} Para;

typedef struct Shot {
    bool on;
    int angle;
    int x;
    int y;
    int vx;
    int vy;
} Shot;

typedef struct Bolt {
    bool on;
    int x;
    int y;
    int vx;
    int vy;
} Bolt;

typedef struct Boom {
    uint8_t t;
    int x;
    int y;
} Boom;

typedef struct Spark {
    uint8_t life;
    uint8_t size;
    bool gravity;
    GsColor color;
    int x;
    int y;
    int vx;
    int vy;
} Spark;

typedef struct Popup {
    uint8_t life;
    int x;
    int y;
    char text[12];
} Popup;

typedef struct Boss {
    bool on;
    bool entering;
    bool ringed;
    int x;
    int y;
    int vx;
    int hp;
    int hp_max;
    int level;
    int flash;
    int fire_t;
    int drop_t;
} Boss;

typedef struct Save {
    uint32_t magic;
    uint32_t best;
    uint16_t best_wave;
    uint16_t games;
    uint32_t spare;
} Save;

typedef struct HudState {
    int mode;
    uint32_t score;
    int mult;
    int wave;
    int sound;
    uint32_t best;
    int lives;
    int heat_w;
    int heat_look;
    int bombs;
    int shield_w;
    int shield_look;
} HudState;

typedef struct Bass {
    BassMode mode;
    uint32_t tick;
    int mode_t;
    int angle;
    int recoil;
    int fire_t;
    int heat;
    bool overheated;
    int shield_t;
    int shield_cool;
    int bombs;
    int lives;
    int hurt_t;
    bool cannon_dead;
    uint32_t score;
    uint32_t best;
    int best_wave;
    int games;
    bool save_dirty;
    bool new_best;
    int combo;
    int wave;
    int planes_left;
    int spawn_t;
    int between_t;
    bool boss_wave;
    bool boss_done;
    int banner_t;
    char banner[20];
    bool ring;
    int ring_r;
    int pile_n[PILE_SLOTS];
    int pile_x[PILE_SLOTS];
    int march_side;
    Plane planes[MAX_PLANES];
    Para paras[MAX_PARAS];
    Shot shots[MAX_SHOTS];
    Bolt bolts[MAX_BOLTS];
    Boom booms[MAX_BOOMS];
    Spark sparks[MAX_SPARKS];
    Popup popups[MAX_POPUPS];
    Boss boss;
    GsColor sky[GS_H];
    uint8_t star_x[STARS];
    uint16_t star_y[STARS];
    GsColor star_color[STARS];
    char over_score[24];
    char over_wave[24];
    HudState hud;
    bool hud_valid;
} Bass;

static const int16_t SINE[65] = {
    0,    101,  201,  301,  401,  501,  601,  700,  799,  897,  995,  1092, 1189,
    1285, 1380, 1474, 1567, 1660, 1751, 1842, 1931, 2019, 2106, 2191, 2276, 2359,
    2440, 2520, 2598, 2675, 2751, 2824, 2896, 2967, 3035, 3102, 3166, 3229, 3290,
    3349, 3406, 3461, 3513, 3564, 3612, 3659, 3703, 3745, 3784, 3822, 3857, 3889,
    3920, 3948, 3973, 3996, 4017, 4036, 4052, 4065, 4076, 4085, 4091, 4095, 4096,
};

static const int GRID_ROWS[] = {254, 259, 265, 272, 281, 291};

static const GsSprite *const PLANE_SPRITES[3][2][2] = {
    {{&PLANE_PINK_L0, &PLANE_PINK_L1}, {&PLANE_PINK_R0, &PLANE_PINK_R1}},
    {{&PLANE_YELLOW_L0, &PLANE_YELLOW_L1}, {&PLANE_YELLOW_R0, &PLANE_YELLOW_R1}},
    {{&PLANE_CYAN_L0, &PLANE_CYAN_L1}, {&PLANE_CYAN_R0, &PLANE_CYAN_R1}},
};
static const GsSprite *const DIVE_SPRITES[2] = {&PLANE_CYAN_D0, &PLANE_CYAN_D1};
static const GsSprite *const PARA_SPRITES[2] = {&PARA_0, &PARA_1};
static const GsSprite *const BOLT_SPRITES[2] = {&BOLT_0, &BOLT_1};
static const GsSprite *const BOOM_SPRITES[3] = {&BOOM_0, &BOOM_1, &BOOM_2};

static const GsColor HUD_BG = GS_RGB(20, 12, 34);
static const GsColor HUD_LINE = GS_RGB(200, 50, 170);
static const GsColor INK = GS_RGB(255, 255, 255);
static const GsColor DIM = GS_RGB(160, 150, 200);
static const GsColor GOLD = GS_RGB(255, 200, 60);
static const GsColor ORANGE = GS_RGB(255, 140, 40);
static const GsColor CYAN = GS_RGB(90, 230, 255);
static const GsColor PINK = GS_RGB(255, 90, 180);
static const GsColor RED = GS_RGB(255, 60, 60);
static const GsColor GREEN = GS_RGB(80, 220, 120);
static const GsColor GRID = GS_RGB(96, 30, 136);
static const GsColor GROUND_LINE = GS_RGB(255, 60, 200);
static const GsColor PLINTH = GS_RGB(64, 58, 78);
static const GsColor PLINTH_LIGHT = GS_RGB(130, 120, 150);
static const GsColor PLATTER = GS_RGB(24, 22, 30);
static const GsColor GROOVE = GS_RGB(58, 54, 70);
static const GsColor ARM = GS_RGB(214, 214, 226);
static const GsColor ARM_DARK = GS_RGB(120, 120, 140);
static const GsColor SHIELD_DIM = GS_RGB(40, 110, 160);
static const GsColor SCORCH = GS_RGB(44, 32, 36);
static const GsColor BOSS_EDGE = GS_RGB(96, 88, 104);
static const GsColor BOSS_BODY = GS_RGB(36, 32, 40);
static const GsColor PANEL = GS_RGB(168, 156, 132);
static const GsColor KNOB = GS_RGB(30, 28, 32);
static const GsColor GRILLE = GS_RGB(18, 16, 22);
static const GsColor GRILLE_LINE = GS_RGB(48, 42, 54);
static const GsColor CONE = GS_RGB(70, 66, 76);
static const GsColor CONE_DARK = GS_RGB(26, 24, 30);
static const GsColor CRACK = GS_RGB(220, 220, 236);
static const GsColor BAR_BG = GS_RGB(50, 40, 64);

static Bass bass;
static Item cur[SLOTS];
static Item prev[SLOTS];
static Rect rects[MAX_RECTS];
static int rect_count;

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

static int max_int(int a, int b)
{
    return a > b ? a : b;
}

static int abs_int(int a)
{
    return a < 0 ? -a : a;
}

static int isin(int angle)
{
    int a = angle & 255;
    int i = a & 63;
    switch (a >> 6) {
    case 0:
        return SINE[i];
    case 1:
        return SINE[64 - i];
    case 2:
        return -SINE[i];
    default:
        return -SINE[64 - i];
    }
}

static int icos(int angle)
{
    return isin(angle + 64);
}

static int rnd(int limit)
{
    return (int)gs_rand_below((uint32_t)limit);
}

static char *write_number(char *text, const char *label, uint32_t value)
{
    char digits[11];
    int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0);
    while (*label != '\0') {
        *text++ = *label++;
    }
    while (count > 0) {
        *text++ = digits[--count];
    }
    *text = '\0';
    return text;
}

static void copy_text(char *target, const char *source)
{
    while (*source != '\0') {
        *target++ = *source++;
    }
    *target = '\0';
}

static uint16_t text_hash(const char *text)
{
    uint32_t hash = 5381u;
    while (*text != '\0') {
        hash = hash * 33u + (uint8_t)*text++;
    }
    return (uint16_t)(hash ^ (hash >> 16));
}

static int slot_x(int slot)
{
    return slot < SIDE_SLOTS ? 6 + slot * 10 : 146 + (slot - SIDE_SLOTS) * 10;
}

static int multiplier(void)
{
    return min_int(1 + bass.combo / 5, 8);
}

static int side_count(int side)
{
    int count = 0;
    int first = side < 0 ? 0 : SIDE_SLOTS;
    for (int i = first; i < first + SIDE_SLOTS; i++) {
        count += bass.pile_n[i];
    }
    return count;
}

static void put(int slot, Kind kind, int x, int y, int w, int h, uint16_t look, const void *ref)
{
    Item *item = &cur[slot];
    item->kind = (uint8_t)kind;
    item->x = (int16_t)x;
    item->y = (int16_t)y;
    item->w = (uint8_t)w;
    item->h = (uint8_t)h;
    item->look = look;
    item->ref = ref;
    item->color = 0;
    item->font = 0;
}

static void put_sprite(int slot, const GsSprite *sprite, int x, int y)
{
    put(slot, K_SPRITE, x, y, sprite->w, sprite->h, 0, sprite);
}

static void put_text(int slot, int x, int y, const char *text, int font, GsColor color)
{
    int w = gs_text_width(text, font);
    if (x == CENTER) {
        x = (GS_W - w) / 2;
    }
    put(slot, K_TEXT, x, y, min_int(w, 255), gs_text_height(font), text_hash(text), text);
    cur[slot].color = color;
    cur[slot].font = (uint8_t)font;
}

static void paint_background(int x, int y, int w, int h)
{
    for (int row = y; row < y + h; row++) {
        gs_fill(x, row, w, 1, bass.sky[row]);
        if (row < HORIZON || row >= GROUND) {
            continue;
        }
        int depth = row - VANISH_Y;
        for (int k = -GRID_LINES; k <= GRID_LINES; k++) {
            int x0 = PIVOT_X + k * 16 * depth / 72;
            int x1 = PIVOT_X + k * 16 * (depth + 1) / 72;
            int left = min_int(x0, x1);
            int right = max_int(x0, x1);
            if (right >= x && left < x + w) {
                gs_fill(left, row, right - left + (right == left ? 1 : 0), 1, GRID);
            }
        }
    }
    for (int i = 0; i < STARS; i++) {
        int sx = bass.star_x[i];
        int sy = bass.star_y[i];
        if (sx >= x && sx < x + w && sy >= y && sy < y + h) {
            gs_pixel(sx, sy, bass.star_color[i]);
        }
    }
}

static void draw_cannon(uint16_t look)
{
    int angle = (int)(look & 127u) - 64;
    int recoil = (look >> 7) & 3;
    int shield = (look >> 9) & 3;
    bool hurt = ((look >> 11) & 1u) != 0;
    if (((look >> 12) & 1u) != 0) {
        gs_fill(100, 295, 40, 7, SCORCH);
        gs_fill(106, 291, 10, 4, SCORCH);
        gs_fill(124, 292, 8, 3, SCORCH);
        gs_line(104, 296, 136, 299, ORANGE);
        gs_line(110, 300, 130, 294, RED);
        return;
    }
    gs_fill(100, 293, 40, 9, PLINTH);
    gs_fill(100, 293, 40, 1, PLINTH_LIGHT);
    gs_fill(133, 297, 3, 2, hurt ? RED : GREEN);
    gs_disc(PIVOT_X, PIVOT_Y, 12, PLATTER);
    gs_circle(PIVOT_X, PIVOT_Y, 10, GROOVE);
    gs_circle(PIVOT_X, PIVOT_Y, 7, GROOVE);
    gs_disc(PIVOT_X, PIVOT_Y, 4, ORANGE);
    int s = isin(angle);
    int c = icos(angle);
    int length = BARREL - recoil * 2;
    int tx = PIVOT_X + s * length / 4096;
    int ty = PIVOT_Y - c * length / 4096;
    bool steep = abs_int(s) > 2900;
    for (int o = -1; o <= 1; o++) {
        int ox = steep ? 0 : o;
        int oy = steep ? o : 0;
        GsColor color = o == 0 ? (hurt ? RED : ARM) : ARM_DARK;
        gs_line(PIVOT_X + ox, PIVOT_Y + oy, tx + ox, ty + oy, color);
    }
    gs_disc(tx, ty, 3, recoil > 0 ? INK : CYAN);
    gs_disc(PIVOT_X, PIVOT_Y, 2, ARM);
    if (shield != 0) {
        gs_circle(PIVOT_X, SHIELD_Y, SHIELD_R, shield == 1 ? CYAN : SHIELD_DIM);
        gs_circle(PIVOT_X, SHIELD_Y, SHIELD_R - 2, SHIELD_DIM);
    }
}

static void draw_shot(int cx, int cy, int angle)
{
    int s = isin(angle);
    int c = icos(angle);
    for (int t = -4; t <= 4; t++) {
        int px = cx + (4 * c * t - s * t * t) / 16384;
        int py = cy + (4 * s * t + c * t * t) / 16384;
        gs_fill(px, py, 2, 2, abs_int(t) > 2 ? SHIELD_DIM : CYAN);
    }
    int bx = cx - 3 * s / 4096;
    int by = cy + 3 * c / 4096;
    for (int t = -2; t <= 2; t++) {
        gs_pixel(bx + (4 * c * t - s * t * t) / 16384, by + (4 * s * t + c * t * t) / 16384, INK);
    }
}

static void draw_crack(int x, int y, const int8_t *points, int count)
{
    for (int i = 0; i + 1 < count; i++) {
        const int8_t *a = &points[2 * i];
        gs_line(x + a[0], y + a[1], x + a[2], y + a[3], CRACK);
    }
}

static const int8_t CRACK_A[] = {38, 2, 34, 12, 40, 22, 36, 34, 41, 46};
static const int8_t CRACK_B[] = {72, 18, 64, 27, 70, 36, 66, 44};
static const int8_t CRACK_C[] = {4, 42, 13, 35, 9, 26, 15, 17};

static void draw_boss(int x, int y, uint16_t look)
{
    bool flash = (look & 1u) != 0;
    int stage = (look >> 1) & 3;
    bool blink = ((look >> 3) & 1u) != 0;
    gs_fill(x, y, BOSS_W, BOSS_H, flash ? INK : BOSS_EDGE);
    gs_fill(x + 2, y + 2, BOSS_W - 4, BOSS_H - 4, BOSS_BODY);
    gs_fill(x + 4, y + 4, BOSS_W - 8, 8, PANEL);
    for (int k = 0; k < 6; k++) {
        if (stage < 2 || k != 4) {
            gs_disc(x + 10 + k * 10, y + 8, 2, KNOB);
        }
    }
    gs_fill(x + 64, y + 6, 4, 4, blink ? RED : KNOB);
    gs_fill(x + 4, y + 14, BOSS_W - 8, 30, GRILLE);
    for (int gx = x + 6; gx < x + BOSS_W - 4; gx += 3) {
        gs_fill(gx, y + 14, 1, 30, GRILLE_LINE);
    }
    for (int side = 0; side < 2; side++) {
        int cx = x + 21 + side * 34;
        gs_disc(cx, y + 30, 11, CONE);
        gs_disc(cx, y + 30, 6, CONE_DARK);
        gs_disc(cx, y + 30, 2, blink && stage >= 2 ? RED : CONE);
    }
    gs_line(x + 9, y + 15, x + 29, y + 20, ORANGE);
    gs_line(x + 67, y + 15, x + 47, y + 20, ORANGE);
    gs_line(x + 48, y + 26, x + 60, y + 36, CONE_DARK);
    gs_fill(x + 30, y + BOSS_H - 4, 16, 2, GOLD);
    draw_crack(x, y, CRACK_A, 5);
    if (stage >= 1) {
        draw_crack(x, y, CRACK_B, 4);
    }
    if (stage >= 2) {
        draw_crack(x, y, CRACK_C, 4);
    }
    if (stage >= 1 && blink) {
        gs_fill(x + 37, y + 12, 2, 2, GOLD);
        gs_fill(x + 65, y + 27, 2, 2, GOLD);
        gs_fill(x + 12, y + 35, 2, 2, INK);
    }
}

static void draw_item(const Item *item)
{
    switch ((Kind)item->kind) {
    case K_SPRITE:
        gs_sprite(item->ref, item->x, item->y);
        break;
    case K_PILE:
        for (int k = 0; k < (int)(item->look & 7u); k++) {
            gs_sprite(&SPEAKER, item->x, item->y + item->h - SPEAKER_H * (k + 1));
        }
        break;
    case K_CANNON:
        draw_cannon(item->look);
        break;
    case K_SHOT:
        draw_shot(item->x + 7, item->y + 7, item->look);
        break;
    case K_FILL:
        gs_fill(item->x, item->y, item->w, item->h, item->color);
        break;
    case K_TEXT:
        gs_text(item->x, item->y, item->ref, item->font, item->color, GS_NONE);
        break;
    case K_BOSS:
        draw_boss(item->x, item->y, item->look);
        break;
    case K_HPBAR:
        gs_fill(item->x, item->y, item->w, item->h, BAR_BG);
        gs_fill(item->x, item->y, item->look, item->h, RED);
        break;
    case K_NONE:
        break;
    }
}

static bool overlaps(const Item *item, int x, int y, int w, int h)
{
    return item->x < x + w && x < item->x + item->w && item->y < y + h && y < item->y + item->h;
}

static void compose(const Item *items, int x, int y, int w, int h)
{
    int rows = GS_BOX_PIXELS / w;
    for (int top = y; top < y + h; top += rows) {
        int band = min_int(rows, y + h - top);
        if (!gs_begin(x, top, w, band, GS_NONE)) {
            continue;
        }
        paint_background(x, top, w, band);
        for (int s = 0; s < SLOTS; s++) {
            if (items[s].kind != K_NONE && overlaps(&items[s], x, top, w, band)) {
                draw_item(&items[s]);
            }
        }
        gs_end();
    }
}

static void add_rect(const Item *item)
{
    int x = max_int(item->x, 0);
    int y = max_int(item->y, TOP);
    int w = min_int(item->x + item->w, GS_W) - x;
    int h = min_int(item->y + item->h, FIELD_END) - y;
    if (w <= 0 || h <= 0) {
        return;
    }
    for (int i = 0; i < rect_count; i++) {
        Rect *r = &rects[i];
        if (x < r->x + r->w && r->x < x + w && y < r->y + r->h && r->y < y + h) {
            int ux = min_int(r->x, x);
            int uy = min_int(r->y, y);
            int uw = max_int(r->x + r->w, x + w) - ux;
            int uh = max_int(r->y + r->h, y + h) - uy;
            if (uw * uh <= r->w * r->h + w * h) {
                *r = (Rect){(int16_t)ux, (int16_t)uy, (int16_t)uw, (int16_t)uh};
                return;
            }
        }
    }
    if (rect_count < MAX_RECTS) {
        rects[rect_count++] = (Rect){(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h};
    }
}

static bool same_item(const Item *a, const Item *b)
{
    return a->kind == b->kind && a->x == b->x && a->y == b->y && a->w == b->w && a->h == b->h &&
           a->look == b->look && a->color == b->color && a->font == b->font && a->ref == b->ref;
}

static void present(void)
{
    rect_count = 0;
    for (int s = 0; s < SLOTS; s++) {
        if (same_item(&prev[s], &cur[s])) {
            continue;
        }
        if (prev[s].kind != K_NONE) {
            add_rect(&prev[s]);
        }
        if (cur[s].kind != K_NONE) {
            add_rect(&cur[s]);
        }
    }
    for (int i = 0; i < rect_count; i++) {
        compose(cur, rects[i].x, rects[i].y, rects[i].w, rects[i].h);
    }
    for (int s = 0; s < SLOTS; s++) {
        prev[s] = cur[s];
    }
}

static void draw_top_hud(bool force)
{
    HudState *hud = &bass.hud;
    int mode = bass.mode == BASS_TITLE ? 0 : 1;
    int mult = multiplier();
    int sound = gs_sound_enabled() ? 1 : 0;
    if (!force && bass.hud_valid && hud->mode == mode && hud->score == bass.score &&
        hud->mult == mult && hud->wave == bass.wave && hud->sound == sound &&
        hud->best == bass.best) {
        return;
    }
    hud->mode = mode;
    hud->score = bass.score;
    hud->mult = mult;
    hud->wave = bass.wave;
    hud->sound = sound;
    hud->best = bass.best;
    char text[24];
    if (gs_begin(0, 0, GS_W, HUD_H, HUD_BG)) {
        if (mode == 0) {
            const char *label =
                sound != 0 ? gs_tr("Sound on", "Suoni sì") : gs_tr("Sound off", "Suoni no");
            gs_text(6, 1, label, GS_FONT_SMALL, DIM, GS_NONE);
            write_number(text, gs_tr("Best ", "Record "), bass.best);
            int w = gs_text_width(text, GS_FONT_SMALL);
            gs_text(GS_W - 6 - w, 1, text, GS_FONT_SMALL, GOLD, GS_NONE);
        } else {
            write_number(text, "", bass.score);
            gs_text(6, 1, text, GS_FONT_SMALL, INK, GS_NONE);
            if (mult > 1) {
                write_number(text, "x", (uint32_t)mult);
                gs_text(104, 1, text, GS_FONT_SMALL, GOLD, GS_NONE);
            }
            write_number(text, gs_tr("Wave ", "Ondata "), (uint32_t)bass.wave);
            int w = gs_text_width(text, GS_FONT_SMALL);
            gs_text(GS_W - 6 - w, 1, text, GS_FONT_SMALL, CYAN, GS_NONE);
        }
        gs_end();
    }
    gs_fill(0, HUD_H, GS_W, 1, HUD_LINE);
}

static void draw_bottom_hud(bool force)
{
    HudState *hud = &bass.hud;
    int y = FIELD_END;
    int h = GS_H - FIELD_END;
    bool playing = bass.mode != BASS_TITLE;
    int lives = playing ? bass.lives : 0;
    if (force || !bass.hud_valid || hud->lives != lives) {
        hud->lives = lives;
        if (gs_begin(0, y, 48, h, HUD_BG)) {
            for (int i = 0; i < lives; i++) {
                gs_sprite(&LIFE, 4 + i * 14, y + 4);
            }
            gs_end();
        }
    }
    int heat_w = playing ? bass.heat * 88 / HEAT_MAX : 0;
    int heat_look = bass.overheated ? 1 + (int)((bass.tick / 6u) & 1u) : 0;
    if (force || !bass.hud_valid || hud->heat_w != heat_w || hud->heat_look != heat_look) {
        hud->heat_w = heat_w;
        hud->heat_look = heat_look;
        if (gs_begin(48, y, 100, h, HUD_BG)) {
            GsColor color = bass.heat < 50 ? GREEN : bass.heat < 80 ? ORANGE : RED;
            if (playing) {
                gs_fill(52, y + 5, 92, 8, heat_look == 1 ? RED : BAR_BG);
                gs_fill(54, y + 7, heat_w, 4, heat_look != 0 ? GOLD : color);
            }
            gs_end();
        }
    }
    int bombs = playing ? bass.bombs : -1;
    int shield_w = 0;
    int shield_look = 0;
    if (playing) {
        if (bass.shield_t > 0) {
            shield_w = bass.shield_t * 34 / SHIELD_FRAMES;
            shield_look = 1;
        } else if (bass.shield_cool > 0) {
            shield_w = (SHIELD_COOL - bass.shield_cool) * 34 / SHIELD_COOL;
            shield_look = 2;
        } else {
            shield_w = 34;
        }
    }
    if (force || !bass.hud_valid || hud->bombs != bombs || hud->shield_w != shield_w ||
        hud->shield_look != shield_look) {
        hud->bombs = bombs;
        hud->shield_w = shield_w;
        hud->shield_look = shield_look;
        if (gs_begin(148, y, GS_W - 148, h, HUD_BG)) {
            for (int i = 0; playing && i < BOMBS_MAX; i++) {
                int cx = 155 + i * 9;
                gs_disc(cx, y + 8, 3, i < bass.bombs ? ORANGE : BAR_BG);
                if (i < bass.bombs) {
                    gs_pixel(cx, y + 8, KNOB);
                }
            }
            if (playing) {
                gs_fill(200, y + 5, 36, 8, BAR_BG);
                GsColor color = shield_look == 2 ? SHIELD_DIM : shield_look == 1 ? INK : CYAN;
                gs_fill(201, y + 7, shield_w, 4, color);
            }
            gs_end();
        }
    }
    bass.hud_valid = true;
}

static void build(void)
{
    for (int s = 0; s < SLOTS; s++) {
        cur[s].kind = K_NONE;
    }
    bool marching = bass.mode == BASS_MARCH;
    for (int s = 0; s < PILE_SLOTS; s++) {
        int n = bass.pile_n[s];
        if (n > 0) {
            bool moving = marching && bass.pile_x[s] != slot_x(s) && (bass.tick & 4u) != 0;
            int h = SPEAKER_H * n;
            int y = GROUND - h - (moving ? 2 : 0);
            put(S_PILE + s, K_PILE, bass.pile_x[s], y, 8, h, (uint16_t)n, NULL);
        }
    }
    uint16_t look = (uint16_t)((bass.angle + 64) & 127);
    look = (uint16_t)(look | (min_int(bass.recoil, 3) << 7));
    if (bass.shield_t > 0) {
        look = (uint16_t)(look | ((bass.shield_t > 20 || (bass.tick & 2u) != 0 ? 1 : 2) << 9));
    }
    if (bass.hurt_t > 0 && (bass.tick & 4u) != 0) {
        look = (uint16_t)(look | (1 << 11));
    }
    if (bass.cannon_dead) {
        look = (uint16_t)(1 << 12);
    }
    put(S_CANNON, K_CANNON, 88, 264, 65, FIELD_END - 264, look, NULL);
    for (int i = 0; i < MAX_PARAS; i++) {
        const Para *p = &bass.paras[i];
        if (p->state == 1) {
            unsigned frame = ((bass.tick / 12u) + (unsigned)i) & 1u;
            put_sprite(S_PARA + i, PARA_SPRITES[frame], p->x >> 4, p->y >> 4);
        } else if (p->state == 2) {
            put_sprite(S_PARA + i, &SPEAKER, (p->x >> 4) + 4, (p->y >> 4) + 11);
        }
    }
    for (int i = 0; i < MAX_PLANES; i++) {
        const Plane *p = &bass.planes[i];
        if (!p->on) {
            continue;
        }
        unsigned frame = ((bass.tick / 6u) + (unsigned)i) & 1u;
        const GsSprite *sprite =
            p->diving ? DIVE_SPRITES[frame] : PLANE_SPRITES[p->type][p->dir > 0][frame];
        put_sprite(S_PLANE + i, sprite, p->x >> 4, p->y >> 4);
    }
    if (bass.boss.on) {
        const Boss *b = &bass.boss;
        int stage = (b->hp_max - b->hp) * 4 / (b->hp_max + 1);
        int blink = (bass.tick & 8u) != 0 ? 8 : 0;
        uint16_t boss_look = (uint16_t)((b->flash > 0 ? 1 : 0) | (stage << 1) | blink);
        put(S_BOSS, K_BOSS, b->x, b->y, BOSS_W, BOSS_H, boss_look, NULL);
        if (!b->entering) {
            uint16_t width = (uint16_t)(max_int(b->hp, 0) * 200 / b->hp_max);
            put(S_HPBAR, K_HPBAR, 20, TOP + 2, 200, 3, width, NULL);
        }
    }
    for (int i = 0; i < MAX_BOLTS; i++) {
        if (bass.bolts[i].on) {
            put_sprite(S_BOLT + i, BOLT_SPRITES[(bass.tick / 3u) & 1u], (bass.bolts[i].x >> 4) - 1,
                       (bass.bolts[i].y >> 4) - 4);
        }
    }
    for (int i = 0; i < MAX_SHOTS; i++) {
        const Shot *s = &bass.shots[i];
        if (s->on) {
            uint16_t angle = (uint16_t)(s->angle & 255);
            put(S_SHOT + i, K_SHOT, (s->x >> 4) - 7, (s->y >> 4) - 7, 14, 14, angle, NULL);
        }
    }
    for (int i = 0; i < MAX_BOOMS; i++) {
        const Boom *b = &bass.booms[i];
        if (b->t > 0) {
            put_sprite(S_BOOM + i, BOOM_SPRITES[min_int((b->t - 1) / 3, 2)], b->x - 8, b->y - 8);
        }
    }
    for (int i = 0; i < MAX_SPARKS; i++) {
        const Spark *s = &bass.sparks[i];
        if (s->life > 0) {
            put(S_SPARK + i, K_FILL, s->x >> 4, s->y >> 4, s->size, s->size, 0, NULL);
            cur[S_SPARK + i].color = s->color;
        }
    }
    for (int i = 0; i < MAX_POPUPS; i++) {
        const Popup *p = &bass.popups[i];
        if (p->life > 0) {
            int x = p->x - gs_text_width(p->text, GS_FONT_SMALL) / 2;
            GsColor color = p->life > 8 || (p->life & 2u) != 0 ? GOLD : ORANGE;
            put_text(S_POPUP + i, x, p->y, p->text, GS_FONT_SMALL, color);
        }
    }
    int t = S_TEXT;
    if (bass.mode == BASS_TITLE) {
        put_text(t++, CENTER, 56, "BASS", GS_FONT_BIG_3X, ORANGE);
        put_text(t++, CENTER, 114, "DEFENSE", GS_FONT_BIG_2X, CYAN);
        put_text(t++, CENTER, 166, gs_tr("Wheel: aim the turntable", "Rotella: mira il giradischi"),
                 GS_FONT_SMALL, DIM);
        put_text(t++, CENTER, 184,
                 gs_tr("OK: fire, hold to auto-fire", "OK: spara, tieni per raffica"),
                 GS_FONT_SMALL, DIM);
        put_text(t++, CENTER, 202,
                 gs_tr("VOL+: bass drop  VOL-: shield", "VOL+: bass drop  VOL-: scudo"),
                 GS_FONT_SMALL, DIM);
        if (((bass.tick / 20u) & 1u) == 0) {
            put_text(t++, CENTER, 232, gs_tr("Press OK", "Premi OK"), GS_FONT_BIG, INK);
        }
    } else if (bass.mode == BASS_OVER) {
        put_text(t++, CENTER, 104, gs_tr("GAME OVER", "FINE PARTITA"), GS_FONT_BIG_2X, PINK);
        put_text(t++, CENTER, 148, bass.over_score, GS_FONT_BIG, INK);
        put_text(t++, CENTER, 172, bass.over_wave, GS_FONT_SMALL, DIM);
        if (bass.new_best) {
            put_text(t++, CENTER, 192, gs_tr("New best!", "Nuovo record!"), GS_FONT_BIG, GOLD);
        }
        if (bass.mode_t > 30) {
            put_text(t++, CENTER, 224, gs_tr("OK: title", "OK: titolo"), GS_FONT_SMALL, INK);
        }
    }
    if (bass.banner_t > 0 && bass.mode != BASS_OVER) {
        put_text(t, CENTER, 132, bass.banner, GS_FONT_BIG_2X, bass.boss_wave ? RED : GOLD);
    }
}

static void sound_fire(void)
{
    gs_blip(330, 50, GS_WAVE_TRIANGLE, 40, 35);
}

static void burst(int x, int y, int count, GsColor color, int speed, bool gravity)
{
    for (int i = 0; i < MAX_SPARKS && count > 0; i++) {
        Spark *s = &bass.sparks[i];
        if (s->life != 0) {
            continue;
        }
        int a = rnd(256);
        int v = speed / 2 + rnd(speed);
        s->x = x * 16;
        s->y = y * 16;
        s->vx = isin(a) * v / 4096;
        s->vy = -icos(a) * v / 4096 - (gravity ? 16 : 0);
        s->life = (uint8_t)(10 + rnd(14));
        s->size = (uint8_t)(1 + rnd(2));
        s->color = (count & 1) != 0 ? color : INK;
        s->gravity = gravity;
        count--;
    }
}

static void boom(int x, int y)
{
    for (int i = 0; i < MAX_BOOMS; i++) {
        if (bass.booms[i].t == 0) {
            bass.booms[i] = (Boom){1, x, y};
            return;
        }
    }
}

static void popup(int x, int y, const char *text)
{
    int pick = 0;
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (bass.popups[i].life < bass.popups[pick].life) {
            pick = i;
        }
    }
    Popup *p = &bass.popups[pick];
    p->life = 36;
    p->x = min_int(max_int(x, 24), GS_W - 24);
    p->y = min_int(max_int(y, TOP + 4), GROUND - 40);
    copy_text(p->text, text);
}

static void award(uint32_t points, int x, int y, bool show)
{
    uint32_t gained = points * (uint32_t)multiplier();
    bass.score += gained;
    if (show) {
        char text[12];
        write_number(text, "+", gained);
        popup(x, y, text);
    }
}

static void banner(const char *text, int frames)
{
    copy_text(bass.banner, text);
    bass.banner_t = frames;
}

static void spawn_para(int slot, int y)
{
    for (int i = 0; i < MAX_PARAS; i++) {
        Para *p = &bass.paras[i];
        if (p->state == 0) {
            p->state = 1;
            p->slot = slot;
            p->x = (slot_x(slot) - 4) * 16;
            p->y = y * 16;
            p->vy = min_int(8 + bass.wave, 18);
            return;
        }
    }
}

static void start_wave(int wave)
{
    char text[20];
    bass.wave = wave;
    bass.boss_wave = wave % 5 == 0;
    bass.boss_done = false;
    bass.planes_left = bass.boss_wave ? 0 : min_int(5 + 2 * wave, 24);
    bass.spawn_t = 70;
    bass.between_t = 0;
    write_number(text, bass.boss_wave ? "BOSS " : gs_tr("WAVE ", "ONDATA "), (uint32_t)wave);
    banner(text, 70);
    gs_blip(523, 120, GS_WAVE_TRIANGLE, 0, 50);
    gs_blip(784, 200, GS_WAVE_TRIANGLE, 20, 40);
}

static void clear_field(void)
{
    for (int i = 0; i < MAX_PLANES; i++) {
        bass.planes[i].on = false;
    }
    for (int i = 0; i < MAX_PARAS; i++) {
        bass.paras[i].state = 0;
    }
    for (int i = 0; i < MAX_SHOTS; i++) {
        bass.shots[i].on = false;
    }
    for (int i = 0; i < MAX_BOLTS; i++) {
        bass.bolts[i].on = false;
    }
    for (int i = 0; i < MAX_BOOMS; i++) {
        bass.booms[i].t = 0;
    }
    for (int i = 0; i < MAX_SPARKS; i++) {
        bass.sparks[i].life = 0;
    }
    for (int i = 0; i < MAX_POPUPS; i++) {
        bass.popups[i].life = 0;
    }
    for (int s = 0; s < PILE_SLOTS; s++) {
        bass.pile_n[s] = 0;
        bass.pile_x[s] = slot_x(s);
    }
    bass.boss.on = false;
    bass.ring = false;
    bass.banner_t = 0;
    bass.cannon_dead = false;
}

static void reset_game(void)
{
    clear_field();
    bass.mode = BASS_PLAY;
    bass.mode_t = 0;
    bass.score = 0;
    bass.combo = 0;
    bass.lives = LIVES;
    bass.bombs = BOMBS_START;
    bass.heat = 0;
    bass.overheated = false;
    bass.shield_t = 0;
    bass.shield_cool = 0;
    bass.hurt_t = 0;
    bass.recoil = 0;
    bass.fire_t = 0;
    bass.new_best = false;
    start_wave(1);
}

static void save_best(void)
{
    if (!bass.save_dirty) {
        return;
    }
    Save save = {SAVE_MAGIC, bass.best, (uint16_t)bass.best_wave, (uint16_t)bass.games, 0};
    if (gs_write("save.bin", &save, sizeof save)) {
        bass.save_dirty = false;
    }
}

static void finish_game(void)
{
    bass.games++;
    if (bass.score > bass.best) {
        bass.best = bass.score;
        bass.new_best = true;
    }
    bass.best_wave = max_int(bass.best_wave, bass.wave);
    bass.save_dirty = true;
    write_number(bass.over_score, gs_tr("Score ", "Punti "), bass.score);
    write_number(bass.over_wave, gs_tr("Reached wave ", "Ondata raggiunta "), (uint32_t)bass.wave);
    save_best();
}

static void clear_sky(void)
{
    for (int i = 0; i < MAX_PLANES; i++) {
        Plane *p = &bass.planes[i];
        if (p->on) {
            p->on = false;
            boom((p->x >> 4) + 7, (p->y >> 4) + 7);
        }
    }
    for (int i = 0; i < MAX_PARAS; i++) {
        Para *p = &bass.paras[i];
        if (p->state != 0) {
            p->state = 0;
            burst((p->x >> 4) + 8, (p->y >> 4) + 14, 4, PINK, 20, true);
        }
    }
    for (int i = 0; i < MAX_BOLTS; i++) {
        bass.bolts[i].on = false;
    }
    if (bass.boss.on) {
        bass.boss.on = false;
        boom(bass.boss.x + BOSS_W / 2, bass.boss.y + BOSS_H / 2);
        burst(bass.boss.x + BOSS_W / 2, bass.boss.y + BOSS_H / 2, 16, ORANGE, 40, true);
    }
}

static void kill_cannon(void)
{
    bass.cannon_dead = true;
    bass.mode = BASS_DYING;
    bass.mode_t = 0;
    bass.shield_t = 0;
    boom(PIVOT_X, PIVOT_Y);
    boom(PIVOT_X - 10, PIVOT_Y + 4);
    boom(PIVOT_X + 10, PIVOT_Y + 2);
    burst(PIVOT_X, PIVOT_Y, 30, ORANGE, 40, true);
    clear_sky();
    gs_blip(196, 800, GS_WAVE_SQUARE, -20, 80);
    gs_blip(90, 700, GS_WAVE_NOISE, 0, 70);
    finish_game();
}

static void hurt_cannon(void)
{
    if (bass.hurt_t > 0 || bass.mode != BASS_PLAY) {
        return;
    }
    bass.lives--;
    bass.hurt_t = 60;
    bass.combo = 0;
    burst(PIVOT_X, PIVOT_Y - 6, 12, RED, 32, true);
    gs_blip(140, 300, GS_WAVE_SQUARE, -30, 80);
    if (bass.lives <= 0) {
        kill_cannon();
    }
}

static bool in_shield(int x, int y)
{
    int dx = x - PIVOT_X;
    int dy = y - SHIELD_Y;
    return bass.shield_t > 0 && dx * dx + dy * dy <= (SHIELD_R + 3) * (SHIELD_R + 3);
}

static bool in_cannon(int x, int y)
{
    return x >= 104 && x <= 136 && y >= 276 && y <= GROUND;
}

static void begin_march(int side)
{
    bass.mode = BASS_MARCH;
    bass.mode_t = 0;
    bass.march_side = side;
    banner(gs_tr("NOISE MARCH!", "ASSALTO!"), 90);
    gs_blip(110, 500, GS_WAVE_SQUARE, 10, 70);
}

static void land(Para *p)
{
    int n = bass.pile_n[p->slot];
    int top = GROUND - SPEAKER_H * n;
    int cx = slot_x(p->slot) + 4;
    if (p->state == 1) {
        bass.pile_n[p->slot] = n + 1;
        p->state = 0;
        gs_blip(90, 120, GS_WAVE_SQUARE, -10, 50);
        burst(cx, GROUND - 1, 4, GRID, 16, true);
        int side = p->slot < SIDE_SLOTS ? -1 : 1;
        if (side_count(side) >= MARCH_AT) {
            begin_march(side);
        }
        return;
    }
    p->state = 0;
    boom(cx, top - 4);
    burst(cx, top - 4, 8, PINK, 30, true);
    if (n > 0) {
        bass.pile_n[p->slot] = n - 1;
        award(200, cx, top - 24, true);
        gs_blip(300, 220, GS_WAVE_NOISE, -20, 70);
    } else {
        award(50, cx, top - 24, true);
        gs_blip(500, 120, GS_WAVE_NOISE, -20, 50);
    }
}

static void destroy_plane(Plane *p, bool by_shot)
{
    int w = p->diving ? 16 : 12;
    int h = p->diving ? 12 : 16;
    int cx = (p->x >> 4) + w / 2;
    int cy = (p->y >> 4) + h / 2;
    p->on = false;
    boom(cx, cy);
    GsColor color = p->type == PLANE_PINK ? PINK : p->type == PLANE_YELLOW ? GOLD : CYAN;
    burst(cx, cy, 6, color, 28, true);
    award(p->type == PLANE_PINK ? 100 : p->diving ? 200 : 150, cx, cy - 16, by_shot);
    gs_blip(900, 120, GS_WAVE_NOISE, -40, 55);
}

static void destroy_para(Para *p, bool show)
{
    int cx = (p->x >> 4) + 8;
    int cy = (p->y >> 4) + 14;
    p->state = 0;
    boom(cx, cy);
    burst(cx, cy, 6, PINK, 26, true);
    award(75, cx, cy - 18, show);
    gs_blip(700, 100, GS_WAVE_NOISE, -30, 50);
}

static void boss_die(void)
{
    Boss *b = &bass.boss;
    b->on = false;
    bass.boss_done = true;
    for (int i = 0; i < 6; i++) {
        boom(b->x + 8 + rnd(BOSS_W - 16), b->y + 8 + rnd(BOSS_H - 16));
    }
    burst(b->x + BOSS_W / 2, b->y + BOSS_H / 2, 36, ORANGE, 48, true);
    award(2000u * (uint32_t)b->level, b->x + BOSS_W / 2, b->y + BOSS_H + 4, true);
    bass.bombs = min_int(bass.bombs + 1, BOMBS_MAX);
    banner(gs_tr("AMP BLOWN!", "AMPLI KO!"), 60);
    gs_blip(120, 900, GS_WAVE_NOISE, -10, 90);
    gs_blip(220, 600, GS_WAVE_SQUARE, -30, 60);
}

static void hit_boss(int damage)
{
    Boss *b = &bass.boss;
    b->hp -= damage;
    b->flash = 2;
    gs_blip(180, 40, GS_WAVE_SQUARE, -10, 35);
    if (b->hp <= 0) {
        boss_die();
    }
}

static bool shot_hits(Shot *s)
{
    int px = s->x >> 4;
    int py = s->y >> 4;
    Boss *b = &bass.boss;
    if (b->on && px >= b->x && px < b->x + BOSS_W && py >= b->y && py < b->y + BOSS_H) {
        burst(px, py, 3, GOLD, 20, false);
        bass.score += 10u * (uint32_t)multiplier();
        hit_boss(1);
        return true;
    }
    for (int i = 0; i < MAX_PLANES; i++) {
        Plane *p = &bass.planes[i];
        if (!p->on) {
            continue;
        }
        int x = p->x >> 4;
        int y = p->y >> 4;
        int w = p->diving ? 16 : 12;
        int h = p->diving ? 12 : 16;
        if (px >= x - 2 && px < x + w + 2 && py >= y - 2 && py < y + h + 2) {
            destroy_plane(p, true);
            return true;
        }
    }
    for (int i = 0; i < MAX_PARAS; i++) {
        Para *p = &bass.paras[i];
        if (p->state == 0) {
            continue;
        }
        int x = p->x >> 4;
        int y = p->y >> 4;
        bool body = px >= x + 2 && px < x + 14 && py >= y + 10 && py < y + 21;
        bool canopy = p->state == 1 && px >= x - 1 && px < x + 17 && py >= y - 1 && py < y + 10;
        if (body) {
            destroy_para(p, true);
            return true;
        }
        if (canopy) {
            p->state = 2;
            p->vy = 16;
            burst(x + 8, y + 4, 5, PINK, 20, true);
            award(25, x + 8, y - 10, true);
            gs_blip(600, 140, GS_WAVE_TRIANGLE, -60, 50);
            return true;
        }
    }
    return false;
}

static void fire(void)
{
    if (bass.overheated) {
        return;
    }
    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot *s = &bass.shots[i];
        if (s->on) {
            continue;
        }
        int sn = isin(bass.angle);
        int cs = icos(bass.angle);
        s->on = true;
        s->angle = bass.angle;
        s->x = (PIVOT_X * 16) + sn * (BARREL + 4) * 16 / 4096;
        s->y = (PIVOT_Y * 16) - cs * (BARREL + 4) * 16 / 4096;
        s->vx = sn / 32;
        s->vy = -cs / 32;
        bass.recoil = 3;
        bass.heat += HEAT_SHOT;
        sound_fire();
        if (bass.heat >= HEAT_MAX) {
            bass.heat = HEAT_MAX;
            bass.overheated = true;
            popup(PIVOT_X, 236, gs_tr("OVERHEAT", "SURRISCALDO"));
            gs_blip(1200, 220, GS_WAVE_SQUARE, -100, 40);
        }
        return;
    }
}

static void bass_drop(void)
{
    bass.bombs--;
    bass.ring = true;
    bass.ring_r = 0;
    bass.boss.ringed = false;
    int count = RING_SPARKS;
    for (int i = 0; i < MAX_SPARKS && count > 0; i++) {
        Spark *s = &bass.sparks[i];
        if (s->life != 0) {
            continue;
        }
        int a = count * 256 / RING_SPARKS;
        s->x = PIVOT_X * 16;
        s->y = PIVOT_Y * 16;
        s->vx = isin(a) * RING_SPEED / 256;
        s->vy = -icos(a) * RING_SPEED / 256;
        s->life = 40;
        s->size = 3;
        s->gravity = false;
        s->color = (count & 1) != 0 ? CYAN : PINK;
        count--;
    }
    for (int side = 0; side < 2; side++) {
        int best = -1;
        for (int s = side * SIDE_SLOTS; s < (side + 1) * SIDE_SLOTS; s++) {
            if (bass.pile_n[s] > 0 && (best < 0 || bass.pile_n[s] > bass.pile_n[best])) {
                best = s;
            }
        }
        if (best >= 0) {
            int top = GROUND - SPEAKER_H * bass.pile_n[best];
            bass.pile_n[best]--;
            boom(slot_x(best) + 4, top + 4);
            award(50, slot_x(best) + 4, top - 16, true);
        }
    }
    gs_blip(55, 600, GS_WAVE_SQUARE, -10, 90);
    gs_blip(200, 500, GS_WAVE_NOISE, -20, 70);
}

static bool ring_reaches(int x, int y)
{
    int dx = x - PIVOT_X;
    int dy = y - PIVOT_Y;
    return dx * dx + dy * dy <= bass.ring_r * bass.ring_r;
}

static void update_ring(void)
{
    if (!bass.ring) {
        return;
    }
    bass.ring_r += RING_SPEED;
    for (int i = 0; i < MAX_PLANES; i++) {
        Plane *p = &bass.planes[i];
        if (p->on && ring_reaches((p->x >> 4) + 7, (p->y >> 4) + 7)) {
            destroy_plane(p, true);
        }
    }
    for (int i = 0; i < MAX_PARAS; i++) {
        Para *p = &bass.paras[i];
        if (p->state != 0 && ring_reaches((p->x >> 4) + 8, (p->y >> 4) + 14)) {
            destroy_para(p, false);
        }
    }
    for (int i = 0; i < MAX_BOLTS; i++) {
        Bolt *b = &bass.bolts[i];
        if (b->on && ring_reaches(b->x >> 4, b->y >> 4)) {
            b->on = false;
            burst(b->x >> 4, b->y >> 4, 2, PINK, 16, false);
        }
    }
    Boss *boss = &bass.boss;
    if (boss->on && !boss->ringed && ring_reaches(boss->x + BOSS_W / 2, boss->y + BOSS_H / 2)) {
        boss->ringed = true;
        hit_boss(12);
    }
    if (bass.ring_r > 400) {
        bass.ring = false;
    }
}

static void spawn_plane(void)
{
    for (int i = 0; i < MAX_PLANES; i++) {
        Plane *p = &bass.planes[i];
        if (p->on) {
            continue;
        }
        int wave = bass.wave;
        int roll = rnd(100);
        int diver_chance = wave >= 2 ? min_int(10 + 6 * wave, 45) : 0;
        int yellow_chance = wave >= 3 ? 20 : 0;
        p->type = roll < diver_chance                   ? PLANE_DIVER
                  : roll < diver_chance + yellow_chance ? PLANE_YELLOW
                                                        : PLANE_PINK;
        p->on = true;
        p->diving = false;
        p->dir = rnd(2) == 0 ? 1 : -1;
        p->x = p->dir > 0 ? -12 * 16 : GS_W * 16;
        p->y = (30 + rnd(7) * 12) * 16;
        int speed = min_int(16 + wave * 2, 40);
        if (p->type == PLANE_YELLOW) {
            speed = speed * 8 / 5;
        }
        p->vx = p->dir * speed;
        p->vy = 0;
        int drops = p->type == PLANE_PINK     ? 1 + (wave >= 2 ? rnd(2) : 0)
                    : p->type == PLANE_YELLOW ? rnd(2)
                                              : rnd(3) == 0;
        p->drops[0] = drops > 0 ? rnd(PILE_SLOTS) : -1;
        p->drops[1] = drops > 1 ? rnd(PILE_SLOTS) : -1;
        p->dive_x = p->dir > 0 ? 40 + rnd(100) : 200 - rnd(100);
        return;
    }
}

static bool crossed(int before, int after, int mark)
{
    return (before < mark && after >= mark) || (before > mark && after <= mark);
}

static void update_planes(void)
{
    for (int i = 0; i < MAX_PLANES; i++) {
        Plane *p = &bass.planes[i];
        if (!p->on) {
            continue;
        }
        if (!p->diving) {
            int before = (p->x >> 4) + 6;
            p->x += p->vx;
            int cx = (p->x >> 4) + 6;
            int cy = (p->y >> 4) + 8;
            for (int k = 0; k < 2; k++) {
                if (p->drops[k] >= 0 && crossed(before, cx, slot_x(p->drops[k]) + 4)) {
                    spawn_para(p->drops[k], cy - 4);
                    p->drops[k] = -1;
                }
            }
            if (p->type == PLANE_DIVER && crossed(before, cx, p->dive_x)) {
                p->diving = true;
                p->x = (cx - 8) * 16;
                p->y = (cy - 6) * 16;
                p->vy = min_int(36 + bass.wave * 2, 64);
                int dy = ((PIVOT_Y - 6) * 16) - p->y;
                p->vx = (((PIVOT_X - 8) * 16) - p->x) * p->vy / max_int(dy, 16);
                gs_blip(1400, 300, GS_WAVE_TRIANGLE, -80, 30);
            }
            if (p->x < -16 * 16 || p->x > (GS_W + 4) * 16) {
                p->on = false;
            }
            continue;
        }
        p->x += p->vx;
        p->y += p->vy;
        int cx = (p->x >> 4) + 8;
        int cy = (p->y >> 4) + 6;
        if (in_shield(cx, cy)) {
            destroy_plane(p, true);
            gs_blip(880, 160, GS_WAVE_TRIANGLE, 60, 50);
        } else if (in_cannon(cx, cy)) {
            destroy_plane(p, false);
            hurt_cannon();
        } else if (cy >= GROUND - 4) {
            p->on = false;
            boom(cx, GROUND - 6);
            burst(cx, GROUND - 2, 6, CYAN, 24, true);
        }
    }
}

static void update_paras(void)
{
    for (int i = 0; i < MAX_PARAS; i++) {
        Para *p = &bass.paras[i];
        if (p->state == 0) {
            continue;
        }
        if (p->state == 2) {
            p->vy = min_int(p->vy + 3, 80);
        }
        p->y += p->vy;
        int top = GROUND - SPEAKER_H * bass.pile_n[p->slot];
        if ((p->y >> 4) + 20 >= top) {
            p->y = (top - 20) * 16;
            land(p);
            if (bass.mode != BASS_PLAY) {
                return;
            }
        }
    }
}

static void fire_bolt(int x, int y, int spread)
{
    int dx = PIVOT_X - x;
    int dy = PIVOT_Y - y;
    int ax = abs_int(dx);
    int ay = abs_int(dy);
    int length = max_int(ax, ay) + min_int(ax, ay) / 2;
    for (int i = 0; i < MAX_BOLTS; i++) {
        Bolt *b = &bass.bolts[i];
        if (!b->on) {
            b->on = true;
            b->x = x * 16;
            b->y = y * 16;
            b->vx = dx * 48 / max_int(length, 1) + spread;
            b->vy = dy * 48 / max_int(length, 1);
            return;
        }
    }
}

static void update_boss(void)
{
    Boss *b = &bass.boss;
    if (!b->on) {
        return;
    }
    if (b->flash > 0) {
        b->flash--;
    }
    if (b->entering) {
        b->y++;
        if (b->y >= BOSS_Y) {
            b->entering = false;
        }
        return;
    }
    bool angry = b->hp * 2 < b->hp_max;
    int step = angry ? 2 : 1;
    b->x += b->vx > 0 ? step : -step;
    if (b->x <= 4) {
        b->x = 4;
        b->vx = 1;
    } else if (b->x >= GS_W - BOSS_W - 4) {
        b->x = GS_W - BOSS_W - 4;
        b->vx = -1;
    }
    if (--b->fire_t <= 0) {
        int cx = b->x + BOSS_W / 2;
        int cy = b->y + BOSS_H;
        fire_bolt(cx, cy, 0);
        if (b->level >= 2 || angry) {
            fire_bolt(cx - 16, cy, -10);
            fire_bolt(cx + 16, cy, 10);
        }
        b->fire_t = max_int(80 - b->level * 10, 40) * (angry ? 2 : 3) / 3;
        gs_blip(1800, 160, GS_WAVE_SQUARE, -120, 30);
    }
    if (--b->drop_t <= 0) {
        int cx = b->x + BOSS_W / 2;
        int slot = cx < PIVOT_X ? min_int(max_int((cx - 6) / 10, 0), SIDE_SLOTS - 1)
                                : SIDE_SLOTS + min_int(max_int((cx - 146) / 10, 0), SIDE_SLOTS - 1);
        spawn_para(slot, b->y + BOSS_H - 6);
        b->drop_t = max_int(170 - b->level * 20, 100);
    }
}

static void spawn_boss(void)
{
    Boss *b = &bass.boss;
    b->on = true;
    b->entering = true;
    b->ringed = true;
    b->level = bass.wave / 5;
    b->hp_max = 40 + 25 * (b->level - 1);
    b->hp = b->hp_max;
    b->x = (GS_W - BOSS_W) / 2;
    b->y = TOP - BOSS_H;
    b->vx = 1;
    b->flash = 0;
    b->fire_t = 40;
    b->drop_t = 120;
    gs_blip(70, 900, GS_WAVE_SQUARE, 5, 70);
}

static void update_bolts(void)
{
    for (int i = 0; i < MAX_BOLTS; i++) {
        Bolt *b = &bass.bolts[i];
        if (!b->on) {
            continue;
        }
        b->x += b->vx;
        b->y += b->vy;
        int x = b->x >> 4;
        int y = b->y >> 4;
        if (in_shield(x, y)) {
            b->on = false;
            burst(x, y, 4, CYAN, 20, false);
            gs_blip(1500, 60, GS_WAVE_TRIANGLE, 0, 30);
        } else if (in_cannon(x, y)) {
            b->on = false;
            hurt_cannon();
        } else if (y >= GROUND - 2 || x < -4 || x > GS_W + 4) {
            b->on = false;
            burst(x, GROUND - 2, 3, PINK, 16, true);
        }
    }
}

static void update_shots(void)
{
    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot *s = &bass.shots[i];
        if (!s->on) {
            continue;
        }
        s->x += s->vx;
        s->y += s->vy;
        int x = s->x >> 4;
        int y = s->y >> 4;
        if (shot_hits(s)) {
            s->on = false;
            bass.combo++;
        } else if (x < -6 || x > GS_W + 6 || y < TOP - 6) {
            s->on = false;
            bass.combo = 0;
        }
    }
}

static bool field_busy(void)
{
    for (int i = 0; i < MAX_PLANES; i++) {
        if (bass.planes[i].on) {
            return true;
        }
    }
    for (int i = 0; i < MAX_PARAS; i++) {
        if (bass.paras[i].state != 0) {
            return true;
        }
    }
    for (int i = 0; i < MAX_BOLTS; i++) {
        if (bass.bolts[i].on) {
            return true;
        }
    }
    return bass.boss.on;
}

static void update_wave(void)
{
    if (bass.between_t > 0) {
        if (--bass.between_t == 0) {
            start_wave(bass.wave + 1);
        }
        return;
    }
    if (bass.boss_wave) {
        if (!bass.boss.on && !bass.boss_done && --bass.spawn_t <= 0) {
            spawn_boss();
        }
    } else if (bass.planes_left > 0 && --bass.spawn_t <= 0) {
        spawn_plane();
        bass.planes_left--;
        bass.spawn_t = max_int(18, 64 - bass.wave * 4) + rnd(30);
    }
    bool done = bass.boss_wave ? bass.boss_done : bass.planes_left == 0;
    if (done && !field_busy()) {
        bass.score += 50u * (uint32_t)bass.wave;
        banner(gs_tr("WAVE CLEAR", "ONDATA OK"), 60);
        bass.between_t = 80;
        gs_blip(660, 120, GS_WAVE_TRIANGLE, 0, 45);
        gs_blip(990, 240, GS_WAVE_TRIANGLE, 30, 40);
    }
}

static void update_cannon(const GsInput *input)
{
    bass.angle = min_int(max_int(bass.angle + input->wheel * 2, -ANGLE_MAX), ANGLE_MAX);
    if (bass.recoil > 0) {
        bass.recoil--;
    }
    if (bass.hurt_t > 0) {
        bass.hurt_t--;
    }
    if (bass.heat > 0) {
        bass.heat--;
    }
    if (bass.overheated && bass.heat <= HEAT_RESUME) {
        bass.overheated = false;
    }
    if (bass.fire_t > 0) {
        bass.fire_t--;
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        if (bass.overheated) {
            gs_blip(150, 60, GS_WAVE_SQUARE, 0, 30);
        }
        fire();
        bass.fire_t = FIRE_EVERY;
    } else if ((input->down & GS_BTN_OK) != 0 && bass.fire_t == 0) {
        fire();
        bass.fire_t = FIRE_EVERY;
    }
    if ((input->pressed & GS_BTN_UP) != 0 && bass.bombs > 0 && !bass.ring) {
        bass_drop();
    }
    if (bass.shield_t > 0) {
        if (--bass.shield_t == 0) {
            bass.shield_cool = SHIELD_COOL;
        }
    } else if (bass.shield_cool > 0) {
        bass.shield_cool--;
    }
    if ((input->pressed & GS_BTN_DOWN) != 0 && bass.shield_t == 0 && bass.shield_cool == 0) {
        bass.shield_t = SHIELD_FRAMES;
        gs_blip(440, 300, GS_WAVE_TRIANGLE, 60, 50);
    }
}

static void update_march(void)
{
    bass.mode_t++;
    int first = bass.march_side < 0 ? 0 : SIDE_SLOTS;
    bool arrived = true;
    int rank = 0;
    for (int k = 0; k < SIDE_SLOTS; k++) {
        int s = bass.march_side < 0 ? first + SIDE_SLOTS - 1 - k : first + k;
        if (bass.pile_n[s] == 0) {
            continue;
        }
        int target = bass.march_side < 0 ? 100 - 9 * (rank + 1) : 141 + 9 * rank;
        rank++;
        if (bass.pile_x[s] != target) {
            bass.pile_x[s] += bass.pile_x[s] < target ? 1 : -1;
            arrived = false;
        }
    }
    if ((bass.mode_t & 7) == 0) {
        gs_blip((uint16_t)(80 + (bass.mode_t & 8) * 4), 80, GS_WAVE_SQUARE, 0, 45);
    }
    if (arrived && bass.mode_t > 40) {
        kill_cannon();
    }
}

static void update_effects(void)
{
    for (int i = 0; i < MAX_BOOMS; i++) {
        Boom *b = &bass.booms[i];
        if (b->t > 0 && ++b->t > 9) {
            b->t = 0;
        }
    }
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark *s = &bass.sparks[i];
        if (s->life == 0) {
            continue;
        }
        s->x += s->vx;
        s->y += s->vy;
        if (s->gravity) {
            s->vy += 2;
        }
        s->life--;
        int x = s->x >> 4;
        int y = s->y >> 4;
        if (x < -4 || x > GS_W || y < TOP - 4 || y >= FIELD_END) {
            s->life = 0;
        }
    }
    for (int i = 0; i < MAX_POPUPS; i++) {
        Popup *p = &bass.popups[i];
        if (p->life > 0) {
            p->life--;
            p->y -= p->life & 1;
        }
    }
    if (bass.banner_t > 0) {
        bass.banner_t--;
    }
}

static void play(const GsInput *input)
{
    update_cannon(input);
    update_ring();
    update_shots();
    update_planes();
    if (bass.mode == BASS_PLAY) {
        update_paras();
    }
    if (bass.mode == BASS_PLAY) {
        update_boss();
        update_bolts();
    }
    if (bass.mode == BASS_PLAY) {
        update_wave();
    }
}

static void go_title(void)
{
    clear_field();
    bass.mode = BASS_TITLE;
    bass.mode_t = 0;
    bass.wave = 0;
}

static void frame(const GsInput *input)
{
    bass.tick++;
    switch (bass.mode) {
    case BASS_TITLE:
        bass.angle = min_int(max_int(bass.angle + input->wheel * 2, -ANGLE_MAX), ANGLE_MAX);
        if ((input->pressed & (GS_BTN_UP | GS_BTN_DOWN)) != 0) {
            gs_sound_enable(!gs_sound_enabled());
            gs_blip(880, 80, GS_WAVE_TRIANGLE, 0, 50);
        }
        if ((input->pressed & GS_BTN_OK) != 0) {
            reset_game();
        }
        break;
    case BASS_PLAY:
        play(input);
        break;
    case BASS_MARCH:
        update_march();
        break;
    case BASS_DYING:
        if (++bass.mode_t >= 75) {
            bass.mode = BASS_OVER;
            bass.mode_t = 0;
            gs_blip(196, 500, GS_WAVE_TRIANGLE, -10, 60);
        }
        break;
    case BASS_OVER:
        bass.mode_t++;
        if (bass.mode_t > 30 && (input->pressed & GS_BTN_OK) != 0) {
            go_title();
        }
        break;
    }
    update_effects();
    build();
    present();
    draw_top_hud(false);
    draw_bottom_hud(false);
}

static void redraw(void)
{
    draw_top_hud(true);
    draw_bottom_hud(true);
    compose(prev, 0, TOP, GS_W, FIELD_END - TOP);
}

static GsColor mix(int r0, int g0, int b0, int r1, int g1, int b1, int t, int span)
{
    return GS_RGB(r0 + (r1 - r0) * t / span, g0 + (g1 - g0) * t / span, b0 + (b1 - b0) * t / span);
}

static void start(void)
{
    bass = (Bass){.mode = BASS_TITLE};
    for (int s = 0; s < SLOTS; s++) {
        cur[s].kind = K_NONE;
        prev[s].kind = K_NONE;
    }
    for (int row = 0; row < GS_H; row++) {
        if (row < HORIZON) {
            bass.sky[row] = mix(6, 6, 22, 40, 14, 66, max_int(row - TOP, 0), HORIZON - TOP);
        } else {
            bass.sky[row] = mix(26, 8, 44, 14, 4, 26, row - HORIZON, GROUND - HORIZON);
        }
    }
    for (size_t i = 0; i < sizeof GRID_ROWS / sizeof GRID_ROWS[0]; i++) {
        bass.sky[GRID_ROWS[i]] = GRID;
    }
    bass.sky[GROUND] = GROUND_LINE;
    uint32_t seed = 0x2545F491u;
    for (int i = 0; i < STARS; i++) {
        seed = seed * 1664525u + 1013904223u;
        bass.star_x[i] = (uint8_t)((seed >> 8) % GS_W);
        seed = seed * 1664525u + 1013904223u;
        bass.star_y[i] = (uint16_t)(TOP + 6 + (seed >> 8) % 220u);
        bass.star_color[i] = (seed & 3u) == 0 ? INK : (seed & 3u) == 1 ? CYAN : DIM;
    }
    for (int s = 0; s < PILE_SLOTS; s++) {
        bass.pile_x[s] = slot_x(s);
    }
    Save save;
    if (gs_read("save.bin", 0, &save, sizeof save) && save.magic == SAVE_MAGIC) {
        bass.best = save.best;
        bass.best_wave = save.best_wave;
        bass.games = save.games;
    }
}

void bass_peek(BassPeek *out)
{
    int planes = 0;
    int paras = 0;
    int shots = 0;
    for (int i = 0; i < MAX_PLANES; i++) {
        planes += bass.planes[i].on ? 1 : 0;
    }
    for (int i = 0; i < MAX_PARAS; i++) {
        paras += bass.paras[i].state != 0 ? 1 : 0;
    }
    for (int i = 0; i < MAX_SHOTS; i++) {
        shots += bass.shots[i].on ? 1 : 0;
    }
    *out = (BassPeek){
        .mode = bass.mode,
        .wave = bass.wave,
        .lives = bass.lives,
        .bombs = bass.bombs,
        .heat = bass.heat,
        .overheated = bass.overheated,
        .shield = bass.shield_t,
        .shield_cool = bass.shield_cool,
        .score = bass.score,
        .best = bass.best,
        .multiplier = multiplier(),
        .left = side_count(-1),
        .right = side_count(1),
        .planes = planes,
        .paras = paras,
        .shots = shots,
        .boss = bass.boss.on,
        .boss_hp = bass.boss.hp,
        .angle = bass.angle,
    };
}

void bass_debug_wave(int wave)
{
    if (bass.mode != BASS_PLAY) {
        reset_game();
    }
    clear_field();
    start_wave(wave);
}

const GsGame bass_game = {.fps = 30,
                          .background = GS_RGB(6, 6, 22),
                          .start = start,
                          .frame = frame,
                          .redraw = redraw,
                          .leave = save_best};

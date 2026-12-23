#include <stddef.h>

#include "snake.h"

#include "layouts.h"
#include "sprites.h"

enum {
    COLS = SNAKE_COLS,
    ROWS = SNAKE_ROWS,
    CELLS = COLS * ROWS,
    CELL = SNAKE_CELL,
    FX = SNAKE_FIELD_X,
    FY = SNAKE_FIELD_Y,
    FIELD_W = COLS * CELL,
    FIELD_H = ROWS * CELL,
    HUD_H = 20,
    START_COL = 14,
    START_ROW = 31,
    START_LENGTH = 3,
    MIN_LENGTH = 3,
    MAX_TURNS = 2,
    WHEEL_COOL = 3,
    READY_FRAMES = 36,
    DYING_FRAMES = 40,
    CLEAR_FRAMES = 50,
    OVER_GUARD = 12,
    GOLD_FRAMES = 180,
    PILL_FRAMES = 300,
    BLINK_FRAMES = 60,
    GOLD_EVERY = 5,
    PILL_SHRINK = 4,
    NOTES_PER_STAGE = 10,
    BAND_EVERY = 5,
    SFX_SLOTS = 4,
    SAVE_MAGIC = 0x4B4E5343,
    SAVE_VERSION = 1,
    BIT_BAND = 0x10
};

enum {
    UP,
    RIGHT,
    DOWN,
    LEFT
};

typedef struct Save {
    uint32_t magic;
    uint16_t version;
    uint8_t sound_off;
    uint8_t mode;
    uint32_t best[SNAKE_MODES];
    uint8_t best_stage;
    uint8_t reserved[3];
    uint32_t plays;
} Save;

_Static_assert(sizeof(Save) == SNAKE_SAVE_SIZE, "the save file has a fixed size");

typedef struct Sfx {
    uint8_t delay;
    uint8_t wave;
    uint16_t hertz;
    uint16_t ms;
} Sfx;

typedef struct Game {
    SnakeScreen screen;
    SnakeMode mode;
    int timer;
    int dir;
    int8_t turns[MAX_TURNS];
    int turn_count;
    int wheel_cool;
    int wheel_sign;
    int head;
    int length;
    int grow;
    int accum;
    uint32_t serial;
    uint32_t score;
    uint32_t eaten;
    int stage;
    int stage_notes;
    int gold;
    int gold_timer;
    int gold_drawn;
    int pill;
    int pill_timer;
    bool pill_drawn;
    uint32_t beat_phase;
    uint32_t beats;
    int burned;
    bool boost;
    bool on_beat;
    bool new_best;
    bool save_dirty;
    int hud_gold_w;
    Save save;
    Sfx sfx[SFX_SLOTS];
    uint8_t kind[CELLS];
    uint8_t aux[CELLS];
    uint16_t body[CELLS];
} Game;

typedef struct Palette {
    GsColor base;
    GsColor hi;
    GsColor lo;
} Palette;

static const int DX[4] = {0, 1, 0, -1};
static const int DY[4] = {-1, 0, 1, 0};

static const GsColor FELT = GS_RGB(20, 21, 27);
static const GsColor FELT_DOT = GS_RGB(38, 41, 54);
static const GsColor INK = GS_RGB(255, 255, 255);
static const GsColor DIM = GS_RGB(150, 156, 176);
static const GsColor SCORE = GS_RGB(255, 206, 30);
static const GsColor CHROME_HI = GS_RGB(250, 252, 255);
static const GsColor CHROME_MID = GS_RGB(176, 184, 198);
static const GsColor CHROME_LO = GS_RGB(92, 100, 116);
static const GsColor RUBBER = GS_RGB(34, 34, 42);
static const GsColor RUBBER_HI = GS_RGB(90, 92, 108);
static const GsColor PANEL = GS_RGB(27, 29, 38);
static const GsColor GOLD_BAR = GS_RGB(236, 176, 40);

static const GsColor HUD_LINES[HUD_H] = {
    GS_RGB(110, 114, 130), GS_RGB(66, 70, 84), GS_RGB(62, 66, 79), GS_RGB(58, 62, 74),
    GS_RGB(54, 57, 69),    GS_RGB(50, 53, 64), GS_RGB(46, 49, 59), GS_RGB(42, 45, 54),
    GS_RGB(38, 40, 50),    GS_RGB(34, 36, 45), GS_RGB(24, 25, 32), GS_RGB(23, 24, 31),
    GS_RGB(22, 23, 29),    GS_RGB(21, 22, 28), GS_RGB(19, 20, 27), GS_RGB(18, 19, 25),
    GS_RGB(17, 18, 24),    GS_RGB(16, 17, 22), GS_RGB(15, 16, 21), GS_RGB(8, 8, 12),
};

static const Palette CABLES[SNAKE_MODES][2] = {
    {{GS_RGB(240, 40, 60), GS_RGB(250, 130, 140), GS_RGB(140, 20, 36)},
     {GS_RGB(255, 150, 160), GS_RGB(255, 215, 220), GS_RGB(200, 60, 80)}},
    {{GS_RGB(30, 195, 245), GS_RGB(140, 225, 255), GS_RGB(16, 110, 150)},
     {GS_RGB(150, 230, 255), GS_RGB(220, 245, 255), GS_RGB(40, 160, 210)}},
    {{GS_RGB(255, 206, 30), GS_RGB(255, 236, 140), GS_RGB(160, 120, 10)},
     {GS_RGB(255, 240, 170), GS_RGB(255, 250, 225), GS_RGB(210, 170, 40)}},
    {{GS_RGB(150, 85, 255), GS_RGB(200, 160, 255), GS_RGB(80, 40, 150)},
     {GS_RGB(200, 170, 255), GS_RGB(235, 222, 255), GS_RGB(130, 90, 220)}},
};
static const Palette BURNT = {GS_RGB(84, 84, 94), GS_RGB(130, 130, 140), GS_RGB(46, 46, 54)};

static const char *const MODE_NAMES[2][SNAKE_MODES] = {{"Classic", "Wrap", "Maze", "Beat"},
                                                       {"Classica", "Giro", "Labirinto", "Ritmo"}};
static const char *const MODE_LINES[2][SNAKE_MODES] = {
    {"Walls cut the signal.", "Edges loop around.", "8 stages: mixer, vinyl...",
     "Speed pulses with the tempo."},
    {"I muri tagliano il segnale.", "I bordi fanno il giro.", "8 fasi: mixer, vinile...",
     "La velocità segue il tempo."}};
static const char *const LAYOUT_NAMES_IT[SNAKE_LAYOUTS] = {
    "Mixer", "Casse", "Vinile", "Cuffie", "Cassetta", "Equalizzatore", "Tastiera", "Crome"};
static const uint16_t SCALE[8] = {523, 587, 659, 784, 880, 1047, 1175, 1319};

static const GsSprite *const JACKS[4] = {&JACK_UP, &JACK_RIGHT, &JACK_DOWN, &JACK_LEFT};
static const GsSprite *const ZAPS[4] = {&ZAP_UP, &ZAP_RIGHT, &ZAP_DOWN, &ZAP_LEFT};
static const GsSprite *const NOTES[4] = {&NOTE_RED, &NOTE_YELLOW, &NOTE_CYAN, &NOTE_PINK};
static const GsSprite *const GOLDS[4] = {&GOLD_0, &GOLD_1, &GOLD_2, &GOLD_3};
static const GsSprite *const WALLS[16] = {
    &WALL_00, &WALL_01, &WALL_02, &WALL_03, &WALL_04, &WALL_05, &WALL_06, &WALL_07,
    &WALL_08, &WALL_09, &WALL_10, &WALL_11, &WALL_12, &WALL_13, &WALL_14, &WALL_15};

static Game g;

static void write_number(char *text, const char *label, uint32_t value)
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
}

static void sound(uint16_t hertz, uint16_t ms, uint8_t wave, int16_t slide, uint8_t volume)
{
    gs_blip(hertz, ms, wave, slide, volume);
}

static void queue_sfx(int delay, uint16_t hertz, uint16_t ms, uint8_t wave)
{
    for (int i = 0; i < SFX_SLOTS; i++) {
        if (g.sfx[i].hertz == 0) {
            g.sfx[i] = (Sfx){(uint8_t)delay, wave, hertz, ms};
            return;
        }
    }
}

static void run_sfx(void)
{
    for (int i = 0; i < SFX_SLOTS; i++) {
        if (g.sfx[i].hertz != 0 && g.sfx[i].delay-- == 0) {
            sound(g.sfx[i].hertz, g.sfx[i].ms, g.sfx[i].wave, 0, 70);
            g.sfx[i].hertz = 0;
        }
    }
}

static int cell_x(int cell)
{
    return FX + cell % COLS * CELL;
}

static int cell_y(int cell)
{
    return FY + cell / COLS * CELL;
}

static int tail_index(void)
{
    return (g.head - g.length + 1 + CELLS) % CELLS;
}

static int head_cell(void)
{
    return g.body[g.head];
}

static int tail_cell(void)
{
    return g.body[tail_index()];
}

static bool is_wall(int col, int row)
{
    return col >= 0 && col < COLS && row >= 0 && row < ROWS &&
           g.kind[row * COLS + col] == SNAKE_WALL;
}

static void floor_dots(int x, int y, int w, int h)
{
    for (int py = y + 4; py < y + h; py += CELL) {
        for (int px = x + 4; px < x + w; px += CELL) {
            gs_pixel(px, py, FELT_DOT);
        }
    }
}

static void cable(int x, int y, int conn, const Palette *p)
{
    if ((conn & (1 << LEFT)) != 0) {
        gs_fill(x, y + 2, 2, 1, p->hi);
        gs_fill(x, y + 3, 2, 2, p->base);
        gs_fill(x, y + 5, 2, 1, p->lo);
    }
    if ((conn & (1 << RIGHT)) != 0) {
        gs_fill(x + 6, y + 2, 2, 1, p->hi);
        gs_fill(x + 6, y + 3, 2, 2, p->base);
        gs_fill(x + 6, y + 5, 2, 1, p->lo);
    }
    if ((conn & (1 << UP)) != 0) {
        gs_fill(x + 2, y, 1, 2, p->hi);
        gs_fill(x + 3, y, 2, 2, p->base);
        gs_fill(x + 5, y, 1, 2, p->lo);
    }
    if ((conn & (1 << DOWN)) != 0) {
        gs_fill(x + 2, y + 6, 1, 2, p->hi);
        gs_fill(x + 3, y + 6, 2, 2, p->base);
        gs_fill(x + 5, y + 6, 1, 2, p->lo);
    }
    gs_fill(x + 2, y + 2, 4, 4, p->base);
    if ((conn & (1 << UP)) == 0) {
        gs_fill(x + 2, y + 2, 4, 1, p->hi);
    }
    if ((conn & (1 << LEFT)) == 0) {
        gs_fill(x + 2, y + 2, 1, 4, p->hi);
    }
    if ((conn & (1 << DOWN)) == 0) {
        gs_fill(x + 3, y + 5, 3, 1, p->lo);
    }
    if ((conn & (1 << RIGHT)) == 0) {
        gs_fill(x + 5, y + 3, 1, 3, p->lo);
    }
}

static const Palette *cable_palette(int cell)
{
    if (g.screen == SNAKE_OVER) {
        return &BURNT;
    }
    return &CABLES[g.mode][(g.aux[cell] & BIT_BAND) != 0 ? 1 : 0];
}

static void paint_contents(int cell, int x, int y)
{
    switch ((SnakeKind)g.kind[cell]) {
    case SNAKE_EMPTY:
        break;
    case SNAKE_WALL: {
        int col = cell % COLS;
        int row = cell / COLS;
        int mask = (is_wall(col, row - 1) ? 1 : 0) | (is_wall(col + 1, row) ? 2 : 0) |
                   (is_wall(col, row + 1) ? 4 : 0) | (is_wall(col - 1, row) ? 8 : 0);
        gs_sprite(WALLS[mask], x, y);
        break;
    }
    case SNAKE_BODY:
        if (cell == head_cell()) {
            gs_sprite(g.screen == SNAKE_DYING || (g.screen == SNAKE_OVER && g.burned > 0)
                          ? ZAPS[g.dir]
                          : JACKS[g.dir],
                      x, y);
        } else if (cell == tail_cell()) {
            cable(x, y, g.aux[cell] & 15, cable_palette(cell));
            gs_fill(x + 2, y + 2, 4, 4, RUBBER);
            gs_fill(x + 2, y + 2, 4, 1, RUBBER_HI);
            gs_pixel(x + 3, y + 3, CHROME_MID);
        } else {
            cable(x, y, g.aux[cell] & 15, cable_palette(cell));
        }
        break;
    case SNAKE_NOTE:
        gs_sprite(NOTES[g.aux[cell] & 3], x, y);
        break;
    case SNAKE_GOLD:
        if (g.gold_drawn >= 0) {
            gs_sprite(GOLDS[g.gold_drawn], cell_x(g.gold), cell_y(g.gold));
        }
        break;
    case SNAKE_PILL:
        if (g.pill_drawn) {
            gs_sprite(&PILL, x, y);
        }
        break;
    }
}

static void draw_cell(int cell)
{
    int x = cell_x(cell);
    int y = cell_y(cell);
    if (gs_begin(x, y, CELL, CELL, FELT)) {
        gs_pixel(x + 4, y + 4, FELT_DOT);
        paint_contents(cell, x, y);
        gs_end();
    }
}

static void draw_burnt(int cell)
{
    int x = cell_x(cell);
    int y = cell_y(cell);
    if (gs_begin(x, y, CELL, CELL, FELT)) {
        gs_pixel(x + 4, y + 4, FELT_DOT);
        cable(x, y, g.aux[cell] & 15, &BURNT);
        gs_end();
    }
}

static void draw_gold(void)
{
    if (g.gold < 0) {
        return;
    }
    int x = cell_x(g.gold);
    int y = cell_y(g.gold);
    if (gs_begin(x, y, 2 * CELL, 2 * CELL, FELT)) {
        floor_dots(x, y, 2 * CELL, 2 * CELL);
        if (g.gold_drawn >= 0) {
            gs_sprite(GOLDS[g.gold_drawn], x, y);
        }
        gs_end();
    }
}

static void draw_area(int x, int y, int w, int h)
{
    int c0 = (x - FX) / CELL;
    int r0 = (y - FY) / CELL;
    int c1 = (x + w - 1 - FX) / CELL;
    int r1 = (y + h - 1 - FY) / CELL;
    c0 = c0 < 0 ? 0 : c0;
    r0 = r0 < 0 ? 0 : r0;
    c1 = c1 >= COLS ? COLS - 1 : c1;
    r1 = r1 >= ROWS ? ROWS - 1 : r1;
    for (int r = r0; r <= r1; r++) {
        int bx = FX + c0 * CELL;
        int by = FY + r * CELL;
        int bw = (c1 - c0 + 1) * CELL;
        if (gs_begin(bx, by, bw, CELL, FELT)) {
            floor_dots(bx, by, bw, CELL);
            for (int c = c0; c <= c1; c++) {
                int cell = r * COLS + c;
                paint_contents(cell, cell_x(cell), cell_y(cell));
            }
            gs_end();
        }
    }
}

static void draw_frame(void)
{
    bool wrap = g.mode == SNAKE_WRAP;
    if (wrap) {
        GsColor dash = CABLES[SNAKE_WRAP][0].lo;
        gs_fill(0, HUD_H, GS_W, FY - HUD_H, FELT);
        gs_fill(0, FY + FIELD_H, GS_W, GS_H - FY - FIELD_H, FELT);
        gs_fill(0, FY, FX, FIELD_H, FELT);
        gs_fill(FX + FIELD_W, FY, GS_W - FX - FIELD_W, FIELD_H, FELT);
        for (int x = FX; x < FX + FIELD_W; x += CELL) {
            gs_fill(x + 2, FY - 2, 4, 1, dash);
            gs_fill(x + 2, FY + FIELD_H + 1, 4, 1, dash);
        }
        for (int y = FY; y < FY + FIELD_H; y += CELL) {
            gs_fill(FX - 2, y + 2, 1, 4, dash);
            gs_fill(FX + FIELD_W + 1, y + 2, 1, 4, dash);
        }
        return;
    }
    gs_fill(0, HUD_H, GS_W, 1, CHROME_LO);
    gs_fill(0, HUD_H + 1, GS_W, 1, CHROME_HI);
    gs_fill(0, HUD_H + 2, GS_W, 1, CHROME_MID);
    gs_fill(0, HUD_H + 3, GS_W, 1, RUBBER);
    gs_fill(0, FY, 1, FIELD_H, CHROME_LO);
    gs_fill(1, FY, 1, FIELD_H, CHROME_HI);
    gs_fill(2, FY, 1, FIELD_H, CHROME_MID);
    gs_fill(3, FY, 1, FIELD_H, RUBBER);
    gs_fill(FX + FIELD_W, FY, 1, FIELD_H, RUBBER);
    gs_fill(FX + FIELD_W + 1, FY, 1, FIELD_H, CHROME_MID);
    gs_fill(FX + FIELD_W + 2, FY, 1, FIELD_H, CHROME_HI);
    gs_fill(FX + FIELD_W + 3, FY, 1, FIELD_H, CHROME_LO);
    int bottom = FY + FIELD_H;
    gs_fill(0, bottom, GS_W, 1, RUBBER);
    gs_fill(0, bottom + 1, GS_W, 1, CHROME_MID);
    gs_fill(0, bottom + 2, GS_W, 1, CHROME_HI);
    gs_fill(0, bottom + 3, GS_W, 1, CHROME_LO);
    gs_fill(0, bottom + 4, GS_W, GS_H - bottom - 4, FELT);
}

static void hud_background(int x, int w)
{
    for (int y = 0; y < HUD_H; y++) {
        gs_fill(x, y, w, 1, HUD_LINES[y]);
    }
}

static int bpm(void)
{
    int length = g.length > 60 ? 60 : g.length;
    return 96 + length;
}

static void draw_hud_left(void)
{
    char text[16];
    if (gs_begin(0, 0, GS_W / 2, HUD_H, GS_NONE)) {
        hud_background(0, GS_W / 2);
        gs_sprite(&NOTE_YELLOW, 6, 5);
        write_number(text, "", g.score);
        gs_text(18, 1, text, GS_FONT_BIG, SCORE, GS_NONE);
        gs_end();
    }
}

static void draw_hud_right(void)
{
    char text[24];
    if (!gs_begin(GS_W / 2, 0, GS_W / 2, HUD_H, GS_NONE)) {
        return;
    }
    hud_background(GS_W / 2, GS_W / 2);
    if (g.mode == SNAKE_MAZE) {
        write_number(text, "Set ", (uint32_t)g.stage + 1u);
    } else if (g.mode == SNAKE_BEAT) {
        write_number(text, "", (uint32_t)bpm());
        int n = 0;
        while (text[n] != '\0') {
            n++;
        }
        const char *suffix = " bpm";
        for (int i = 0; suffix[i] != '\0'; i++) {
            text[n++] = suffix[i];
        }
        text[n] = '\0';
        for (int i = 0; i < 4; i++) {
            bool lit = (int)(g.beats % 4u) == i && g.screen == SNAKE_RUN;
            GsColor color = lit ? (i == 0 ? SCORE : CABLES[SNAKE_BEAT][1].base) : RUBBER_HI;
            gs_fill(GS_W / 2 + 4 + i * 9, 7, 6, 6, color);
        }
    } else {
        write_number(text, gs_tr("Best ", "Record "), g.save.best[g.mode]);
    }
    int w = gs_text_width(text, GS_FONT_SMALL);
    gs_text(GS_W - 6 - w, 3, text, GS_FONT_SMALL, DIM, GS_NONE);
    gs_end();
}

static void draw_gold_bar(void)
{
    int w = g.gold >= 0 ? g.gold_timer * GS_W / GOLD_FRAMES : 0;
    if (w == g.hud_gold_w) {
        return;
    }
    gs_fill(0, HUD_H - 1, w, 1, GOLD_BAR);
    gs_fill(w, HUD_H - 1, GS_W - w, 1, HUD_LINES[HUD_H - 1]);
    g.hud_gold_w = w;
}

static void draw_hud(void)
{
    draw_hud_left();
    draw_hud_right();
    g.hud_gold_w = -1;
    draw_gold_bar();
}

static void panel(int y, int h)
{
    int x = 24;
    int w = GS_W - 48;
    gs_fill(x, y, w, h, PANEL);
    gs_fill(x, y, w, 1, CHROME_HI);
    gs_fill(x, y + h - 1, w, 1, CHROME_LO);
    gs_fill(x, y, 1, h, CHROME_MID);
    gs_fill(x + w - 1, y, 1, h, CHROME_LO);
}

enum {
    READY_Y = 112,
    READY_H = 44,
    OVER_Y = 96,
    OVER_H = 124
};

static void draw_ready(void)
{
    panel(READY_Y, READY_H);
    if (g.mode == SNAKE_MAZE) {
        char text[32];
        write_number(text, "Set ", (uint32_t)g.stage + 1u);
        gs_text_center(READY_Y + 4, text, GS_FONT_BIG, SCORE, PANEL);
        gs_text_center(READY_Y + 24,
                       (gs_italian() ? LAYOUT_NAMES_IT : LAYOUT_NAMES)[g.stage % SNAKE_LAYOUTS],
                       GS_FONT_SMALL, DIM, PANEL);
    } else {
        gs_text_center(READY_Y + 4, gs_tr("Plug in!", "Collega!"), GS_FONT_BIG, SCORE, PANEL);
        gs_text_center(READY_Y + 24, gs_tr("Wheel turns the jack", "La rotella gira il jack"),
                       GS_FONT_SMALL, DIM, PANEL);
    }
}

static void draw_clear(void)
{
    char text[32];
    panel(READY_Y, READY_H);
    write_number(text, gs_tr("Set clear! +", "Set completato! +"), 100u * (uint32_t)g.stage);
    gs_text_center(READY_Y + 4, text, GS_FONT_BIG, SCORE, PANEL);
    gs_text_center(READY_Y + 24, gs_tr("Next stage...", "Prossima fase..."), GS_FONT_SMALL, DIM,
                   PANEL);
}

static void draw_over(void)
{
    char text[32];
    panel(OVER_Y, OVER_H);
    gs_text_center(OVER_Y + 8, gs_tr("Unplugged", "Scollegato"), GS_FONT_BIG_2X, INK, PANEL);
    write_number(text, gs_tr("Score ", "Punti "), g.score);
    gs_text_center(OVER_Y + 46, text, GS_FONT_BIG, SCORE, PANEL);
    if (g.new_best) {
        gs_text_center(OVER_Y + 68, gs_tr("New best!", "Nuovo record!"), GS_FONT_SMALL,
                       CABLES[g.mode][0].hi, PANEL);
    } else {
        write_number(text, gs_tr("Best ", "Record "), g.save.best[g.mode]);
        gs_text_center(OVER_Y + 68, text, GS_FONT_SMALL, DIM, PANEL);
    }
    gs_text_center(OVER_Y + 86, gs_tr("OK: again", "OK: ancora"), GS_FONT_SMALL, INK, PANEL);
    gs_text_center(OVER_Y + 102, gs_tr("VOL-: modes", "VOL-: modalità"), GS_FONT_SMALL, DIM,
                   PANEL);
}

static void draw_field(void)
{
    draw_frame();
    draw_area(FX, FY, FIELD_W, FIELD_H);
}

static const uint8_t TITLE_PATH[][2] = {
    {2, 0},  {3, 0},  {4, 0},  {5, 0},  {5, 1},  {5, 2},  {6, 2},  {7, 2},  {8, 2},
    {9, 2},  {9, 1},  {9, 0},  {10, 0}, {11, 0}, {12, 0}, {13, 0}, {13, 1}, {13, 2},
    {14, 2}, {15, 2}, {16, 2}, {17, 2}, {17, 1}, {18, 1}, {19, 1},
};
enum {
    TITLE_PATH_LENGTH = sizeof TITLE_PATH / sizeof TITLE_PATH[0],
    TITLE_CABLE_X = 36,
    TITLE_CABLE_Y = 90,
    LIST_Y = 128,
    ROW_H = 28
};

static int path_dir(int from, int to)
{
    int dx = TITLE_PATH[to][0] - TITLE_PATH[from][0];
    int dy = TITLE_PATH[to][1] - TITLE_PATH[from][1];
    return dx > 0 ? RIGHT : dx < 0 ? LEFT : dy > 0 ? DOWN : UP;
}

static void draw_title_cable(void)
{
    int w = 21 * CELL;
    int h = 3 * CELL;
    if (!gs_begin(TITLE_CABLE_X, TITLE_CABLE_Y, w, h, FELT)) {
        return;
    }
    for (int i = 0; i < TITLE_PATH_LENGTH; i++) {
        int x = TITLE_CABLE_X + TITLE_PATH[i][0] * CELL;
        int y = TITLE_CABLE_Y + TITLE_PATH[i][1] * CELL;
        if (i == TITLE_PATH_LENGTH - 1) {
            gs_sprite(&JACK_RIGHT, x, y);
            continue;
        }
        int conn = 1 << path_dir(i, i + 1);
        if (i > 0) {
            conn |= 1 << path_dir(i, i - 1);
        }
        cable(x, y, conn, &CABLES[g.mode][i % BAND_EVERY == 0 ? 1 : 0]);
    }
    gs_sprite(&NOTE_YELLOW, TITLE_CABLE_X + 20 * CELL, TITLE_CABLE_Y + CELL);
    gs_end();
}

static void draw_mode_row(int mode)
{
    char text[24];
    int y = LIST_Y + mode * ROW_H;
    bool on = mode == (int)g.mode;
    GsColor bg = on ? PANEL : FELT;
    gs_fill(20, y, GS_W - 40, ROW_H - 4, bg);
    if (on) {
        gs_fill(20, y, GS_W - 40, 1, CHROME_HI);
        gs_fill(20, y + ROW_H - 5, GS_W - 40, 1, CHROME_LO);
        gs_fill(20, y, 3, ROW_H - 4, CABLES[mode][0].base);
    }
    gs_text(32, y + 3, MODE_NAMES[gs_italian() ? 1 : 0][mode], GS_FONT_BIG, on ? INK : DIM, bg);
    write_number(text, "", g.save.best[mode]);
    int w = gs_text_width(text, GS_FONT_SMALL);
    gs_text(GS_W - 28 - w, y + 6, text, GS_FONT_SMALL, on ? SCORE : DIM, bg);
}

static void draw_title_info(void)
{
    gs_fill(0, 240, GS_W, 18, FELT);
    gs_text_center(240, MODE_LINES[gs_italian() ? 1 : 0][g.mode], GS_FONT_SMALL,
                   CABLES[g.mode][0].hi, FELT);
}

static void draw_sound_line(void)
{
    const char *line = g.save.sound_off != 0
                           ? gs_tr("Hold VOL+: sound is off", "Tieni VOL+: suoni spenti")
                           : gs_tr("Hold VOL+: sound is on ", "Tieni VOL+: suoni accesi");
    gs_text_center(296, line, GS_FONT_SMALL, DIM, FELT);
}

static void draw_title(void)
{
    gs_clear(FELT);
    floor_dots(0, 0, GS_W, 80);
    gs_sprite(&WORD_LOGO1, (GS_W - WORD_LOGO1.w) / 2, 14);
    gs_sprite(&WORD_LOGO2, (GS_W - WORD_LOGO2.w) / 2, 44);
    draw_title_cable();
    for (int mode = 0; mode < SNAKE_MODES; mode++) {
        draw_mode_row(mode);
    }
    draw_title_info();
    gs_text_center(270, gs_tr("Wheel: mode   OK: play", "Rotella: modalità   OK: gioca"),
                   GS_FONT_SMALL, INK, FELT);
    draw_sound_line();
}

static void redraw(void)
{
    if (g.screen == SNAKE_TITLE) {
        draw_title();
        return;
    }
    draw_hud();
    draw_field();
    if (g.screen == SNAKE_READY) {
        draw_ready();
    } else if (g.screen == SNAKE_CLEAR) {
        draw_clear();
    } else if (g.screen == SNAKE_OVER) {
        draw_over();
    }
}

static void store(void)
{
    if (g.save_dirty && gs_write("save.bin", &g.save, sizeof g.save)) {
        g.save_dirty = false;
    }
}

static void start(void)
{
    g = (Game){.screen = SNAKE_TITLE, .gold = -1, .pill = -1};
    Save save;
    if (gs_read("save.bin", 0, &save, sizeof save) && save.magic == SAVE_MAGIC &&
        save.version == SAVE_VERSION) {
        g.save = save;
        g.mode = save.mode < SNAKE_MODES ? (SnakeMode)save.mode : SNAKE_CLASSIC;
    } else {
        g.save = (Save){.magic = SAVE_MAGIC, .version = SAVE_VERSION};
    }
    gs_sound_enable(g.save.sound_off == 0);
}

static int free_cell(int min_distance, bool two_by_two)
{
    int hc = head_cell() % COLS;
    int hr = head_cell() / COLS;
    for (int attempt = 0; attempt < 200; attempt++) {
        int col = (int)gs_rand_below(two_by_two ? COLS - 1 : COLS);
        int row = (int)gs_rand_below(two_by_two ? ROWS - 1 : ROWS);
        int cell = row * COLS + col;
        int dc = col - hc;
        int dr = row - hr;
        if ((dc < 0 ? -dc : dc) + (dr < 0 ? -dr : dr) < (attempt < 150 ? min_distance : 1)) {
            continue;
        }
        if (g.kind[cell] != SNAKE_EMPTY) {
            continue;
        }
        if (two_by_two && (g.kind[cell + 1] != SNAKE_EMPTY || g.kind[cell + COLS] != SNAKE_EMPTY ||
                           g.kind[cell + COLS + 1] != SNAKE_EMPTY)) {
            continue;
        }
        return cell;
    }
    if (two_by_two) {
        return -1;
    }
    int start_cell = (int)gs_rand_below(CELLS);
    for (int i = 0; i < CELLS; i++) {
        int cell = (start_cell + i) % CELLS;
        if (g.kind[cell] == SNAKE_EMPTY) {
            return cell;
        }
    }
    return -1;
}

static void spawn_note(void)
{
    int cell = free_cell(4, false);
    if (cell >= 0) {
        g.kind[cell] = SNAKE_NOTE;
        g.aux[cell] = (uint8_t)(g.eaten % 4u);
        draw_cell(cell);
    }
}

static void set_gold(int cell, SnakeKind kind)
{
    g.kind[cell] = (uint8_t)kind;
    g.kind[cell + 1] = (uint8_t)kind;
    g.kind[cell + COLS] = (uint8_t)kind;
    g.kind[cell + COLS + 1] = (uint8_t)kind;
}

static void spawn_gold(void)
{
    int cell = free_cell(6, true);
    if (cell < 0) {
        return;
    }
    g.gold = cell;
    g.gold_timer = GOLD_FRAMES;
    g.gold_drawn = 0;
    set_gold(cell, SNAKE_GOLD);
    draw_gold();
    queue_sfx(0, 1568, 60, GS_WAVE_TRIANGLE);
    queue_sfx(3, 2093, 80, GS_WAVE_TRIANGLE);
}

static void remove_gold(void)
{
    if (g.gold < 0) {
        return;
    }
    set_gold(g.gold, SNAKE_EMPTY);
    g.gold_drawn = -1;
    draw_gold();
    g.gold = -1;
    g.gold_timer = 0;
}

static void spawn_pill(void)
{
    int cell = free_cell(6, false);
    if (cell >= 0) {
        g.pill = cell;
        g.pill_timer = PILL_FRAMES;
        g.pill_drawn = true;
        g.kind[cell] = SNAKE_PILL;
        draw_cell(cell);
    }
}

static void remove_pill(void)
{
    if (g.pill >= 0) {
        if (g.kind[g.pill] == SNAKE_PILL) {
            g.kind[g.pill] = SNAKE_EMPTY;
            draw_cell(g.pill);
        }
        g.pill = -1;
        g.pill_timer = 0;
    }
}

static void clear_field(void)
{
    for (int i = 0; i < CELLS; i++) {
        g.kind[i] = SNAKE_EMPTY;
        g.aux[i] = 0;
    }
    if (g.mode == SNAKE_MAZE) {
        const uint32_t *rows = LAYOUTS[g.stage % SNAKE_LAYOUTS];
        for (int r = 0; r < ROWS; r++) {
            for (int c = 0; c < COLS; c++) {
                if ((rows[r] >> c & 1u) != 0) {
                    g.kind[r * COLS + c] = SNAKE_WALL;
                }
            }
        }
    }
}

static void place_snake(void)
{
    g.length = START_LENGTH;
    g.head = START_LENGTH - 1;
    g.dir = UP;
    g.grow = 0;
    g.accum = 0;
    g.turn_count = 0;
    g.serial = 0;
    for (int i = 0; i < START_LENGTH; i++) {
        int cell = (START_ROW + START_LENGTH - 1 - i) * COLS + START_COL;
        g.body[i] = (uint16_t)cell;
        g.kind[cell] = SNAKE_BODY;
        int conn = (i > 0 ? 1 << DOWN : 0) | (i < START_LENGTH - 1 ? 1 << UP : 0);
        g.aux[cell] = (uint8_t)(conn | (g.serial % BAND_EVERY == 0 ? BIT_BAND : 0));
        g.serial++;
    }
}

static void begin_stage(void)
{
    g.gold = -1;
    g.pill = -1;
    g.gold_timer = 0;
    g.pill_timer = 0;
    g.stage_notes = 0;
    clear_field();
    place_snake();
    spawn_note();
    g.screen = SNAKE_READY;
    g.timer = READY_FRAMES;
    gs_redraw();
}

static void begin_game(void)
{
    g.score = 0;
    g.eaten = 0;
    g.stage = 0;
    g.beats = 0;
    g.beat_phase = 0;
    g.new_best = false;
    g.burned = 0;
    g.save.plays++;
    g.save.mode = (uint8_t)g.mode;
    g.save_dirty = true;
    begin_stage();
    sound(660, 80, GS_WAVE_TRIANGLE, 40, 60);
}

static void finish(void)
{
    g.screen = SNAKE_OVER;
    g.timer = OVER_GUARD;
    if (g.score > g.save.best[g.mode]) {
        g.save.best[g.mode] = g.score;
        g.new_best = true;
        g.save_dirty = true;
    }
    if (g.mode == SNAKE_MAZE && g.stage + 1 > g.save.best_stage) {
        g.save.best_stage = (uint8_t)(g.stage + 1);
        g.save_dirty = true;
    }
    store();
    draw_over();
    draw_hud_right();
}

static void die(void)
{
    g.screen = SNAKE_DYING;
    g.timer = DYING_FRAMES;
    g.burned = 1;
    draw_cell(head_cell());
    sound(220, 420, GS_WAVE_NOISE, -60, 90);
    sound(110, 300, GS_WAVE_SQUARE, -30, 60);
}

static void add_score(uint32_t points)
{
    g.score += points;
    draw_hud_left();
}

static void remove_tail(void)
{
    int tail = tail_cell();
    int forward = 0;
    while (forward < 4 && (g.aux[tail] & (1 << forward)) == 0) {
        forward++;
    }
    g.kind[tail] = SNAKE_EMPTY;
    g.aux[tail] = 0;
    g.length--;
    int next = tail_cell();
    if (forward < 4) {
        g.aux[next] = (uint8_t)(g.aux[next] & ~(1 << ((forward + 2) & 3)));
    }
    draw_cell(tail);
    draw_cell(next);
}

static void eat_note(void)
{
    g.eaten++;
    g.stage_notes++;
    g.grow++;
    uint32_t points = 10u + (uint32_t)g.length / 5u;
    uint16_t pitch = SCALE[g.eaten % 8u];
    if (g.mode == SNAKE_BEAT) {
        uint32_t p = g.beat_phase >> 8;
        g.on_beat = p < 48u || p > 208u;
        if (g.on_beat) {
            points *= 2u;
            pitch = (uint16_t)(pitch * 2u);
        }
    }
    sound(pitch, 90, GS_WAVE_TRIANGLE, 20, 80);
    add_score(points);
    if (g.mode == SNAKE_MAZE && g.stage_notes >= NOTES_PER_STAGE) {
        return;
    }
    spawn_note();
    if (g.eaten % GOLD_EVERY == 0 && g.gold < 0) {
        spawn_gold();
    }
    if (g.length >= 10 && g.pill < 0 && gs_rand_below(4) == 0) {
        spawn_pill();
    }
}

static void eat_gold(void)
{
    uint32_t seconds = (uint32_t)(g.gold_timer + 29) / 30u;
    remove_gold();
    g.grow += 2;
    add_score(50u + 10u * seconds);
    queue_sfx(0, 1047, 70, GS_WAVE_TRIANGLE);
    queue_sfx(2, 1319, 70, GS_WAVE_TRIANGLE);
    queue_sfx(4, 1568, 70, GS_WAVE_TRIANGLE);
    queue_sfx(6, 2093, 120, GS_WAVE_TRIANGLE);
}

static void eat_pill(void)
{
    g.pill = -1;
    g.pill_timer = 0;
    add_score(5);
    g.grow = 0;
    for (int i = 0; i < PILL_SHRINK && g.length > MIN_LENGTH; i++) {
        remove_tail();
    }
    sound(900, 220, GS_WAVE_SQUARE, -70, 60);
}

static bool step(void)
{
    if (g.turn_count > 0) {
        g.dir = (g.dir + g.turns[0] + 4) & 3;
        g.turns[0] = g.turns[1];
        g.turn_count--;
    }
    int from = head_cell();
    int col = from % COLS + DX[g.dir];
    int row = from / COLS + DY[g.dir];
    if (col < 0 || col >= COLS || row < 0 || row >= ROWS) {
        if (g.mode != SNAKE_WRAP) {
            die();
            return false;
        }
        col = (col + COLS) % COLS;
        row = (row + ROWS) % ROWS;
    }
    int next = row * COLS + col;
    SnakeKind kind = (SnakeKind)g.kind[next];
    if (kind == SNAKE_WALL || (kind == SNAKE_BODY && !(next == tail_cell() && g.grow == 0))) {
        die();
        return false;
    }
    if (kind == SNAKE_NOTE) {
        eat_note();
    } else if (kind == SNAKE_GOLD) {
        eat_gold();
    } else if (kind == SNAKE_PILL) {
        eat_pill();
    }
    if (g.grow > 0) {
        g.grow--;
    } else {
        remove_tail();
    }
    g.aux[from] = (uint8_t)(g.aux[from] | (1 << g.dir));
    g.head = (g.head + 1) % CELLS;
    g.body[g.head] = (uint16_t)next;
    g.length++;
    g.kind[next] = SNAKE_BODY;
    g.aux[next] = (uint8_t)((1 << ((g.dir + 2) & 3)) | (g.serial % BAND_EVERY == 0 ? BIT_BAND : 0));
    g.serial++;
    draw_cell(from);
    draw_cell(next);
    if (g.mode == SNAKE_MAZE && g.stage_notes >= NOTES_PER_STAGE) {
        g.screen = SNAKE_CLEAR;
        g.timer = CLEAR_FRAMES;
        g.score += 100u * (uint32_t)(g.stage + 1);
        g.stage++;
        draw_hud_left();
        draw_clear();
        queue_sfx(0, 784, 90, GS_WAVE_TRIANGLE);
        queue_sfx(3, 988, 90, GS_WAVE_TRIANGLE);
        queue_sfx(6, 1175, 90, GS_WAVE_TRIANGLE);
        queue_sfx(9, 1568, 200, GS_WAVE_TRIANGLE);
        return false;
    }
    return true;
}

static void queue_turn(int turn, bool cancels)
{
    if (cancels && g.turn_count > 0 && g.turns[g.turn_count - 1] == -turn) {
        g.turn_count--;
        return;
    }
    if (g.turn_count < MAX_TURNS) {
        g.turns[g.turn_count++] = (int8_t)turn;
        sound(turn > 0 ? 1800 : 1500, 12, GS_WAVE_SQUARE, 0, 18);
    }
}

static void steer(const GsInput *input)
{
    if (g.wheel_cool > 0) {
        g.wheel_cool--;
    }
    if (input->wheel != 0) {
        int sign = input->wheel > 0 ? 1 : -1;
        if (g.wheel_cool == 0 || sign != g.wheel_sign) {
            queue_turn(sign, true);
            g.wheel_cool = WHEEL_COOL;
            g.wheel_sign = sign;
        }
    }
    if ((input->pressed & GS_BTN_UP) != 0) {
        queue_turn(1, false);
    }
    if ((input->pressed & GS_BTN_DOWN) != 0) {
        queue_turn(-1, false);
    }
}

static int speed(void)
{
    int length = g.length > 72 ? 72 : g.length;
    int q8 = 48 + length + (g.mode == SNAKE_MAZE ? g.stage * 3 : 0);
    if (g.mode == SNAKE_BEAT) {
        int p = (int)(g.beat_phase >> 8);
        int pulse = (255 - p) * (255 - p) >> 8;
        q8 = q8 * (128 + pulse * 3 / 2) >> 8;
    }
    if (g.boost) {
        q8 = q8 * 3 / 2;
    }
    return q8;
}

static void beat(void)
{
    uint32_t before = g.beat_phase;
    g.beat_phase = (g.beat_phase + (uint32_t)bpm() * 65536u / 1800u) & 0xFFFFu;
    if (g.beat_phase < before) {
        g.beats++;
        sound(g.beats % 4u == 0 ? 90 : 70, 90, GS_WAVE_TRIANGLE, -40, 70);
        draw_hud_right();
    } else if (before < 0x8000u && g.beat_phase >= 0x8000u) {
        sound(6000, 25, GS_WAVE_NOISE, 0, 25);
    }
}

static void tick_items(void)
{
    if (g.gold >= 0) {
        g.gold_timer--;
        if (g.gold_timer <= 0) {
            remove_gold();
        } else {
            int shown = g.gold_timer < BLINK_FRAMES && (g.gold_timer / 5) % 2 == 1
                            ? -1
                            : (int)(gs_frame() / 6u % 4u);
            if (shown != g.gold_drawn) {
                g.gold_drawn = shown;
                draw_gold();
            }
        }
    }
    draw_gold_bar();
    if (g.pill >= 0) {
        g.pill_timer--;
        if (g.pill_timer <= 0) {
            remove_pill();
        } else {
            bool shown = !(g.pill_timer < BLINK_FRAMES && (g.pill_timer / 5) % 2 == 1);
            if (shown != g.pill_drawn) {
                g.pill_drawn = shown;
                draw_cell(g.pill);
            }
        }
    }
}

static void run(const GsInput *input)
{
    steer(input);
    g.boost = (input->down & GS_BTN_OK) != 0;
    if (g.mode == SNAKE_BEAT) {
        beat();
    }
    g.accum += speed();
    for (int steps = 0; g.accum >= 256 && steps < 2; steps++) {
        g.accum -= 256;
        if (!step()) {
            g.accum = 0;
            return;
        }
    }
    if (g.accum > 256) {
        g.accum = 256;
    }
    tick_items();
}

static void dying(void)
{
    for (int i = 0; i < 2 && g.burned < g.length; i++) {
        draw_burnt(g.body[(g.head - g.burned + CELLS) % CELLS]);
        g.burned++;
    }
    if (--g.timer <= 0) {
        finish();
    }
}

static void title(const GsInput *input)
{
    if ((input->held & GS_BTN_UP) != 0) {
        g.save.sound_off = g.save.sound_off != 0 ? 0 : 1;
        g.save_dirty = true;
        gs_sound_enable(g.save.sound_off == 0);
        draw_sound_line();
        sound(880, 60, GS_WAVE_TRIANGLE, 0, 60);
        return;
    }
    int move = input->wheel > 0 ? 1 : input->wheel < 0 ? -1 : 0;
    if ((input->released & GS_BTN_DOWN) != 0) {
        move = 1;
    }
    if (move != 0) {
        int old = (int)g.mode;
        g.mode = (SnakeMode)((old + SNAKE_MODES + move) % SNAKE_MODES);
        draw_mode_row(old);
        draw_mode_row((int)g.mode);
        draw_title_info();
        draw_title_cable();
        sound(1200, 20, GS_WAVE_SQUARE, 0, 30);
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        begin_game();
    }
}

static void frame(const GsInput *input)
{
    run_sfx();
    switch (g.screen) {
    case SNAKE_TITLE:
        title(input);
        break;
    case SNAKE_READY:
        steer(input);
        if (--g.timer <= 0 || (input->pressed & GS_BTN_OK) != 0) {
            g.screen = SNAKE_RUN;
            draw_area(24, READY_Y, GS_W - 48, READY_H);
            sound(1047, 60, GS_WAVE_TRIANGLE, 30, 60);
        }
        break;
    case SNAKE_RUN:
        run(input);
        break;
    case SNAKE_DYING:
        dying();
        break;
    case SNAKE_CLEAR:
        if (--g.timer <= 0) {
            begin_stage();
        }
        break;
    case SNAKE_OVER:
        if (g.timer > 0) {
            g.timer--;
        } else if ((input->pressed & GS_BTN_OK) != 0) {
            begin_game();
        } else if ((input->released & GS_BTN_DOWN) != 0) {
            g.screen = SNAKE_TITLE;
            gs_redraw();
        }
        break;
    }
}

SnakeProbe snake_probe(void)
{
    SnakeProbe probe = {.screen = g.screen,
                        .mode = g.mode,
                        .dir = g.dir,
                        .length = g.length,
                        .head_col = head_cell() % COLS,
                        .head_row = head_cell() / COLS,
                        .tail_col = tail_cell() % COLS,
                        .tail_row = tail_cell() / COLS,
                        .stage = g.stage,
                        .pending_turns = g.turn_count,
                        .score = g.score};
    for (int i = 0; i < SNAKE_MODES; i++) {
        probe.best[i] = g.save.best[i];
    }
    return probe;
}

SnakeKind snake_cell(int col, int row)
{
    return (SnakeKind)g.kind[row * COLS + col];
}

void snake_put(int col, int row, SnakeKind kind)
{
    int cell = row * COLS + col;
    if (kind == SNAKE_GOLD) {
        remove_gold();
        g.gold = cell;
        g.gold_timer = GOLD_FRAMES;
        g.gold_drawn = 0;
        set_gold(cell, SNAKE_GOLD);
        draw_gold();
        return;
    }
    if (kind == SNAKE_PILL) {
        remove_pill();
        g.pill = cell;
        g.pill_timer = PILL_FRAMES;
        g.pill_drawn = true;
    }
    g.kind[cell] = (uint8_t)kind;
    g.aux[cell] = 0;
    draw_cell(cell);
}

const GsGame snake_game = {.fps = 30,
                           .background = GS_RGB(20, 21, 27),
                           .start = start,
                           .frame = frame,
                           .redraw = redraw,
                           .leave = store};

#include <stddef.h>

#include "drop.h"
#include "sprites.h"

enum {
    WX = 12,
    WY = 36,
    WW = DROP_COLS * DROP_CELL,
    WH = DROP_ROWS * DROP_CELL,
    PX = 140,
    PW = 92,
    NEXT_Y = 36,
    NEXT_H = 74,
    BOX_H = 38,
    SCORE_Y = 118,
    LEVEL_Y = 164,
    INFO_Y = 210,
    BEST_Y = 256,
    POPUPS = 3,
    FLASH_FRAMES = 14,
    POP_FRAMES = 9,
    LOCK_FRAMES = 15,
    SOFT_LOCK_FRAMES = 3,
    LOCK_RESETS = 10,
    SOFT_SPEED = 128,
    MAX_SPEED = 160,
    PER_LEVEL = 20,
    MAX_LEVEL = 30,
    SPAWN_COL = 3,
    ALL_ROWS = (1 << DROP_ROWS) - 1
};

enum {
    LOOK_NORMAL = 0,
    LOOK_LIT = 1,
    LOOK_FX = 2,
    LOOK_SPARK1 = 3,
    LOOK_SPARK2 = 4,
    LOOK_PULSE = 5,
    LOOK_DEAD = 6
};

typedef struct Popup {
    int16_t x;
    int16_t y;
    int16_t top;
    int16_t bottom;
    uint8_t life;
    bool word;
    GsColor color;
    char text[12];
} Popup;

typedef struct PieceLook {
    DropPiece piece;
    bool on;
    bool pulse;
    int16_t ghost;
} PieceLook;

typedef struct Drop {
    int mode;
    int phase;
    int game_mode;
    int title_mode;
    DropBoard board;
    DropMarks marks;
    DropPiece piece;
    DropPiece next;
    int32_t y16;
    int lock;
    int lock_resets;
    int soft_from;
    int timer;
    int chain;
    int max_chain;
    int level;
    int cleared;
    int marked;
    int time_left;
    int dead_rows;
    int shake;
    int shake_amp;
    int sx;
    int sy;
    int since_beat;
    int over_wait;
    bool time_up;
    bool new_best;
    bool save_dirty;
    uint32_t score;
    DropSave save;
    uint32_t dirty;
    uint8_t drawn[DROP_ROWS][DROP_COLS];
    PieceLook drawn_piece;
    int drawn_sx;
    int drawn_sy;
    uint32_t shown_score;
    int shown_level;
    int shown_info;
    uint32_t shown_best;
    int shown_title_lit;
    Popup popups[POPUPS];
} Drop;

static const GsColor BASE = GS_RGB(34, 24, 22);
static const GsColor WELL = GS_RGB(12, 12, 16);
static const GsColor TICK = GS_RGB(30, 30, 40);
static const GsColor PANEL = GS_RGB(14, 14, 20);
static const GsColor BEVEL_HI = GS_RGB(80, 84, 100);
static const GsColor BEVEL_LO = GS_RGB(6, 6, 8);
static const GsColor LABEL = GS_RGB(150, 154, 170);
static const GsColor GOLD = GS_RGB(255, 206, 70);
static const GsColor ORANGE = GS_RGB(255, 140, 30);
static const GsColor INK = GS_RGB(255, 255, 255);
static const GsColor SHADOW = GS_RGB(20, 10, 8);
static const GsColor ALERT = GS_RGB(255, 70, 60);
static const GsColor CHROME = GS_RGB(180, 184, 200);
static const GsColor GHOST = GS_RGB(255, 224, 120);
static const GsColor PIECE_EDGE = GS_RGB(255, 224, 120);
static const GsColor PIECE_PLATE = GS_RGB(58, 46, 26);

static const GsColor WOOD[8] = {GS_RGB(86, 54, 30),  GS_RGB(120, 78, 44), GS_RGB(140, 92, 54),
                                GS_RGB(160, 108, 64), GS_RGB(160, 108, 64), GS_RGB(140, 92, 54),
                                GS_RGB(120, 78, 44), GS_RGB(86, 54, 30)};
static const GsColor SLEEVES[6] = {GS_RGB(60, 40, 60), GS_RGB(40, 50, 70), GS_RGB(70, 50, 40),
                                   GS_RGB(50, 60, 50), GS_RGB(80, 70, 40), GS_RGB(36, 36, 44)};
static const GsColor TONES[DROP_COLOURS] = {GS_RGB(255, 70, 70),  GS_RGB(255, 210, 50), GS_RGB(70, 220, 110),
                                            GS_RGB(70, 200, 255), GS_RGB(170, 110, 255), GS_RGB(255, 120, 200)};
static const GsSprite *const CRATES[DROP_COLOURS] = {&CRATE_0_RED,  &CRATE_1_YELLOW, &CRATE_2_GREEN,
                                                     &CRATE_3_CYAN, &CRATE_4_VIOLET, &CRATE_5_PINK};
static const GsSprite *const LITS[DROP_COLOURS] = {&LIT_0_RED,  &LIT_1_YELLOW, &LIT_2_GREEN,
                                                   &LIT_3_CYAN, &LIT_4_VIOLET, &LIT_5_PINK};
static const GsSprite *const CLEARS[DROP_COLOURS] = {&CLEAR_RED_1,  &CLEAR_YELLOW_1, &CLEAR_GREEN_1,
                                                     &CLEAR_CYAN_1, &CLEAR_VIOLET_1, &CLEAR_PINK_1};
static const char *const MODE_NAMES[DROP_GAME_MODES] = {"Classic", "Countdown"};
static const char *const MODE_HINTS[DROP_GAME_MODES] = {"Endless: speed keeps rising", "2 minutes: score attack"};
static const char *const MODE_NAMES_IT[DROP_GAME_MODES] = {"Classico", "Contro il tempo"};
static const char *const MODE_HINTS_IT[DROP_GAME_MODES] = {"Senza fine: sempre più veloce",
                                                           "2 minuti: caccia ai punti"};

_Static_assert(sizeof(DropSave) == DROP_SAVE_BYTES, "save size");

static Drop drop;

static int floor16(int32_t value)
{
    return value >= 0 ? (int)(value / 16) : -(int)((-value + 15) / 16);
}

static char *put_number(char *text, uint32_t value)
{
    char digits[11];
    int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0);
    while (count > 0) {
        *text++ = digits[--count];
    }
    *text = '\0';
    return text;
}

static const char *mode_name(int mode)
{
    return gs_italian() ? MODE_NAMES_IT[mode] : MODE_NAMES[mode];
}

static const char *mode_hint(int mode)
{
    return gs_italian() ? MODE_HINTS_IT[mode] : MODE_HINTS[mode];
}

static char *put_text(char *text, const char *source)
{
    while (*source != '\0') {
        *text++ = *source++;
    }
    *text = '\0';
    return text;
}

static void put_time(char *text, int frames)
{
    int seconds = (frames + 29) / 30;
    text = put_number(text, (uint32_t)(seconds / 60));
    *text++ = ':';
    *text++ = (char)('0' + seconds % 60 / 10);
    *text++ = (char)('0' + seconds % 10);
    *text = '\0';
}

static int speed16(void)
{
    int speed = 8 + (drop.level - 1) * 5;
    return speed > MAX_SPEED ? MAX_SPEED : speed;
}

static int colours_in_play(void)
{
    return drop.level >= 4 ? DROP_COLOURS : DROP_COLOURS - 1;
}

static void sound(uint16_t hertz, uint16_t ms, uint8_t wave, int16_t slide, uint8_t volume)
{
    gs_blip(hertz, ms, wave, slide, volume);
}

static void shake(int frames, int amp)
{
    if (frames > drop.shake || amp > drop.shake_amp) {
        drop.shake = frames;
        drop.shake_amp = amp;
    }
}

static void mark_span(int top, int bottom)
{
    int first = floor16(top) < 0 ? 0 : floor16(top);
    int last = floor16(bottom) >= DROP_ROWS ? DROP_ROWS - 1 : floor16(bottom);
    for (int row = first; row <= last; row++) {
        drop.dirty |= 1u << row;
    }
}

static void piece_span(const DropPiece *piece, int y, int *top, int *bottom)
{
    int low = 0;
    int high = 0;
    for (int i = 0; i < piece->size; i++) {
        int dx;
        int dy;
        drop_piece_offset(piece, i, &dx, &dy);
        low = dy < low ? dy : low;
        high = dy > high ? dy : high;
    }
    *top = y + low * DROP_CELL;
    *bottom = y + high * DROP_CELL + DROP_CELL - 1;
}

static void new_piece(DropPiece *piece)
{
    *piece = (DropPiece){0};
    piece->size = gs_rand_below(100) < 30 ? 2 : 3;
    int colours = colours_in_play();
    for (int i = 0; i < piece->size; i++) {
        piece->cells[i] = (uint8_t)(1 + gs_rand_below((uint32_t)colours));
    }
    if (piece->size == 3 && piece->cells[0] == piece->cells[1] && piece->cells[1] == piece->cells[2]) {
        piece->cells[2] = (uint8_t)(1 + piece->cells[2] % colours);
    }
    bool beats = drop.game_mode == DROP_COUNTDOWN || drop.level >= 2;
    drop.since_beat++;
    if (beats && drop.since_beat >= 6 && gs_rand_below(12) == 0) {
        piece->cells[gs_rand_below(piece->size)] = DROP_BEAT;
        drop.since_beat = 0;
    }
}

static void add_popup(int x, int y, const char *text, GsColor color, bool word)
{
    Popup *slot = &drop.popups[0];
    for (int i = 0; i < POPUPS; i++) {
        if (drop.popups[i].life == 0) {
            slot = &drop.popups[i];
            break;
        }
        if (drop.popups[i].life < slot->life) {
            slot = &drop.popups[i];
        }
    }
    if (slot->life != 0) {
        mark_span(slot->top, slot->bottom);
    }
    *slot = (Popup){.x = (int16_t)x, .y = (int16_t)y, .life = 45, .word = word, .color = color};
    put_text(slot->text, text);
    slot->top = (int16_t)(y - 2);
    slot->bottom = (int16_t)(y + 40);
}

static void popup_box(const Popup *popup, int *left, int *width)
{
    int text_w = gs_text_width(popup->text, GS_FONT_BIG);
    *width = popup->word ? WORD_CHAIN.w + 4 + text_w : text_w;
    *left = popup->x - *width / 2;
    if (*left < 1) {
        *left = 1;
    }
    if (*left + *width > WW - 1) {
        *left = WW - 1 - *width;
    }
}

static void draw_popups(void)
{
    for (int i = 0; i < POPUPS; i++) {
        const Popup *popup = &drop.popups[i];
        if (popup->life == 0) {
            continue;
        }
        int left;
        int width;
        popup_box(popup, &left, &width);
        int x = WX + left;
        int y = WY + popup->y;
        if (popup->word) {
            gs_sprite(&WORD_CHAIN, x, y);
            x += WORD_CHAIN.w + 4;
            y -= 2;
        }
        gs_text(x + 1, y + 1, popup->text, GS_FONT_BIG, SHADOW, GS_NONE);
        gs_text(x, y, popup->text, GS_FONT_BIG, popup->color, GS_NONE);
    }
}

static void update_popups(void)
{
    for (int i = 0; i < POPUPS; i++) {
        Popup *popup = &drop.popups[i];
        if (popup->life == 0) {
            continue;
        }
        mark_span(popup->top, popup->bottom);
        popup->life--;
        if (popup->life > 25 && popup->y > 4) {
            popup->y--;
        }
        if (popup->life == 0) {
            continue;
        }
        popup->top = (int16_t)(popup->y - 2);
        popup->bottom = (int16_t)(popup->y + 20);
        mark_span(popup->top, popup->bottom);
    }
}

static uint8_t cell_look(int row, int col)
{
    int value = drop.board.cell[row][col];
    if (value == DROP_EMPTY) {
        return 0;
    }
    int look = LOOK_NORMAL;
    if (row >= DROP_ROWS - drop.dead_rows) {
        look = LOOK_DEAD;
    } else if (drop.marks[row][col] != 0 && drop.phase == DROP_PHASE_FLASH) {
        look = (drop.timer / 2) % 2 == 0 ? LOOK_LIT : LOOK_NORMAL;
    } else if (drop.marks[row][col] != 0 && drop.phase == DROP_PHASE_POP) {
        look = LOOK_FX + drop.timer / 3;
    } else if (value == DROP_BEAT && (gs_frame() / 8) % 2 != 0) {
        look = LOOK_PULSE;
    }
    return (uint8_t)(value + look * 8);
}

static void draw_sparks(int x, int y, int value, int stage)
{
    GsColor tone = value <= DROP_COLOURS ? TONES[value - 1] : ALERT;
    int r = stage == 0 ? 4 : 7;
    gs_fill(x + 7 - r, y + 7, 2, 2, tone);
    gs_fill(x + 7 + r, y + 7, 2, 2, tone);
    gs_fill(x + 7, y + 7 - r, 2, 2, stage == 0 ? tone : INK);
    gs_fill(x + 7, y + 7 + r, 2, 2, stage == 0 ? tone : INK);
    if (stage == 0) {
        gs_fill(x + 6, y + 6, 4, 4, INK);
    } else {
        gs_fill(x + 7, y + 6, 2, 4, GOLD);
        gs_fill(x + 6, y + 7, 4, 2, GOLD);
    }
}

static void draw_look(int x, int y, uint8_t look)
{
    int value = look % 8;
    int state = look / 8;
    if (value == 0) {
        return;
    }
    if (state == LOOK_DEAD) {
        gs_fill(x, y + 5, 16, 11, GS_RGB(70, 70, 80));
        gs_fill(x + 1, y + 6, 14, 1, GS_RGB(110, 110, 124));
        gs_fill(x + 5, y + 8, 6, 1, GS_RGB(40, 40, 48));
        gs_fill(x + 3, y + 1, 10, 4, GS_RGB(30, 30, 36));
        return;
    }
    if (state == LOOK_SPARK1 || state == LOOK_SPARK2) {
        draw_sparks(x, y, value, state - LOOK_SPARK1);
        return;
    }
    if (value == DROP_BEAT) {
        gs_sprite(state == LOOK_NORMAL ? &SUB_0 : &SUB_1, x, y);
        return;
    }
    const GsSprite *sprite = CRATES[value - 1];
    if (state == LOOK_LIT) {
        sprite = LITS[value - 1];
    } else if (state == LOOK_FX) {
        sprite = CLEARS[value - 1];
    }
    gs_sprite(sprite, x, y);
}

static void piece_box(const DropPiece *piece, int y, int *x0, int *y0, int *w, int *h)
{
    int min_x = 0;
    int max_x = 0;
    int min_y = 0;
    int max_y = 0;
    for (int i = 0; i < piece->size; i++) {
        int dx;
        int dy;
        drop_piece_offset(piece, i, &dx, &dy);
        min_x = dx < min_x ? dx : min_x;
        max_x = dx > max_x ? dx : max_x;
        min_y = dy < min_y ? dy : min_y;
        max_y = dy > max_y ? dy : max_y;
    }
    *x0 = WX + (piece->col + min_x) * DROP_CELL;
    *y0 = WY + y + min_y * DROP_CELL;
    *w = (max_x - min_x + 1) * DROP_CELL;
    *h = (max_y - min_y + 1) * DROP_CELL;
}

static void draw_ghost(int x, int y, int w, int h)
{
    for (int i = 0; i < w; i += 4) {
        gs_fill(x + i, y, 2, 1, GHOST);
        gs_fill(x + i, y + h - 1, 2, 1, GHOST);
    }
    for (int i = 0; i < h; i += 4) {
        gs_fill(x, y + i, 1, 2, GHOST);
        gs_fill(x + w - 1, y + i, 1, 2, GHOST);
    }
}

static void draw_outline(int x, int y, int w, int h)
{
    gs_fill(x - 1, y - 1, w + 2, 1, PIECE_EDGE);
    gs_fill(x - 1, y + h, w + 2, 1, PIECE_EDGE);
    gs_fill(x - 1, y, 1, h, PIECE_EDGE);
    gs_fill(x + w, y, 1, h, PIECE_EDGE);
    gs_fill(x - 1, y - 1, 2, 2, INK);
    gs_fill(x + w - 1, y - 1, 2, 2, INK);
    gs_fill(x - 1, y + h - 1, 2, 2, INK);
    gs_fill(x + w - 1, y + h - 1, 2, 2, INK);
}

static const GsSprite *piece_sprite(uint8_t value, bool pulse)
{
    if (value == DROP_BEAT) {
        return pulse ? &SUB_1 : &SUB_0;
    }
    return CRATES[value - 1];
}

static void draw_seam(int x, int y, bool vertical)
{
    if (vertical) {
        gs_fill(x + 1, y - 3, 2, 6, PIECE_EDGE);
        gs_fill(x + 13, y - 3, 2, 6, PIECE_EDGE);
    } else {
        gs_fill(x - 3, y + 7, 6, 2, PIECE_EDGE);
        gs_fill(x - 3, y + 13, 6, 2, PIECE_EDGE);
    }
}

static bool piece_visible(void)
{
    return drop.mode == DROP_MODE_PLAY && drop.phase == DROP_PHASE_FALL;
}

static void draw_piece_cells(const PieceLook *look, int sx, int sy)
{
    if (!look->on) {
        return;
    }
    const DropPiece *piece = &look->piece;
    int x0;
    int y0;
    int w;
    int h;
    if (look->ghost != piece->y) {
        piece_box(piece, look->ghost, &x0, &y0, &w, &h);
        draw_ghost(x0 + sx, y0 + sy, w, h);
    }
    piece_box(piece, piece->y, &x0, &y0, &w, &h);
    gs_fill(x0 + sx, y0 + sy, w, h, PIECE_PLATE);
    int dx[3];
    int dy[3];
    for (int i = 0; i < piece->size; i++) {
        drop_piece_offset(piece, i, &dx[i], &dy[i]);
    }
    for (int i = 0; i < piece->size; i++) {
        int x = WX + (piece->col + dx[i]) * DROP_CELL + sx;
        int y = WY + piece->y + dy[i] * DROP_CELL + sy;
        const GsSprite *sprite = piece_sprite(piece->cells[i], look->pulse);
        gs_sprite(sprite, x, y);
        for (int j = 0; j < piece->size; j++) {
            if (dx[j] == dx[i] && dy[j] == dy[i] + 1) {
                gs_blit(x + 1, y + 15, 14, 1, &sprite->pixels[14 * DROP_CELL + 1]);
            }
        }
    }
    for (int i = 0; i < piece->size; i++) {
        for (int j = 0; j < piece->size; j++) {
            int x = WX + (piece->col + dx[j]) * DROP_CELL + sx;
            int y = WY + piece->y + dy[j] * DROP_CELL + sy;
            if (dx[j] == dx[i] && dy[j] == dy[i] + 1) {
                draw_seam(x, y, true);
            } else if (dy[j] == dy[i] && dx[j] == dx[i] + 1) {
                draw_seam(x, y, false);
            }
        }
    }
    draw_outline(x0 + sx, y0 + sy, w, h);
}

static void draw_band(int first, int count)
{
    int top = WY + first * DROP_CELL;
    int height = count * DROP_CELL;
    if (!gs_begin(WX, top, WW, height, WELL)) {
        return;
    }
    if (first + count == DROP_ROWS) {
        for (int c = 1; c < DROP_COLS; c++) {
            gs_fill(WX + c * DROP_CELL, WY + WH - 4, 1, 4, TICK);
        }
    }
    int from = first - 1 < 0 ? 0 : first - 1;
    int to = first + count + 1 > DROP_ROWS ? DROP_ROWS : first + count + 1;
    for (int row = from; row < to; row++) {
        for (int col = 0; col < DROP_COLS; col++) {
            if (drop.drawn[row][col] != 0) {
                draw_look(WX + col * DROP_CELL + drop.sx, WY + row * DROP_CELL + drop.sy, drop.drawn[row][col]);
            }
        }
    }
    draw_piece_cells(&drop.drawn_piece, drop.sx, drop.sy);
    draw_popups();
    gs_end();
}

static bool same_piece(const PieceLook *a, const PieceLook *b)
{
    if (a->on != b->on) {
        return false;
    }
    if (!a->on) {
        return true;
    }
    const DropPiece *p = &a->piece;
    const DropPiece *q = &b->piece;
    return p->size == q->size && p->turn == q->turn && p->col == q->col && p->y == q->y &&
           p->cells[0] == q->cells[0] && p->cells[1] == q->cells[1] && p->cells[2] == q->cells[2] &&
           a->pulse == b->pulse && a->ghost == b->ghost;
}

static void mark_piece(const PieceLook *look)
{
    if (!look->on) {
        return;
    }
    int top;
    int bottom;
    piece_span(&look->piece, look->piece.y, &top, &bottom);
    mark_span(top - 1, bottom + 1);
    piece_span(&look->piece, look->ghost, &top, &bottom);
    mark_span(top - 1, bottom + 1);
}

static void render_well(void)
{
    for (int row = 0; row < DROP_ROWS; row++) {
        for (int col = 0; col < DROP_COLS; col++) {
            uint8_t look = cell_look(row, col);
            if (look != drop.drawn[row][col]) {
                drop.drawn[row][col] = look;
                drop.dirty |= 1u << row;
            }
        }
    }
    PieceLook now = {.on = piece_visible()};
    if (now.on) {
        now.piece = drop.piece;
        now.pulse = (gs_frame() / 8) % 2 != 0;
        now.ghost = (int16_t)drop_piece_landing(&drop.board, &drop.piece);
    }
    if (!same_piece(&now, &drop.drawn_piece)) {
        mark_piece(&drop.drawn_piece);
        mark_piece(&now);
        drop.drawn_piece = now;
    }
    if (drop.shake > 0) {
        drop.shake--;
        int amp = drop.shake > 0 ? drop.shake_amp : 0;
        drop.sx = (drop.shake % 2 == 0) ? amp : -amp;
        drop.sy = (drop.shake % 4 < 2) ? amp / 2 : 0;
    } else {
        drop.sx = 0;
        drop.sy = 0;
    }
    if (drop.sx != drop.drawn_sx || drop.sy != drop.drawn_sy || drop.sx != 0 || drop.sy != 0) {
        drop.dirty = ALL_ROWS;
        drop.drawn_sx = drop.sx;
        drop.drawn_sy = drop.sy;
    }
    int row = 0;
    while (row < DROP_ROWS) {
        if ((drop.dirty & (1u << row)) == 0) {
            row++;
            continue;
        }
        int count = row + 1 < DROP_ROWS && (drop.dirty & (1u << (row + 1))) != 0 ? 2 : 1;
        draw_band(row, count);
        row += count;
    }
    drop.dirty = 0;
}

static void bevel_box(int x, int y, int w, int h)
{
    gs_fill(x, y, w, h, PANEL);
    gs_fill(x, y, w, 1, BEVEL_HI);
    gs_fill(x, y, 1, h, BEVEL_HI);
    gs_fill(x, y + h - 1, w, 1, BEVEL_LO);
    gs_fill(x + w - 1, y, 1, h, BEVEL_LO);
}

static void draw_shelves(void)
{
    uint32_t seed = 2;
    gs_clear(BASE);
    for (int sy = 28; sy < GS_H; sy += 52) {
        int x = 0;
        while (x < GS_W) {
            seed = seed * 1103515245u + 12345u;
            int w = 7 + 2 * (int)((seed >> 16) % 4u);
            int top = sy + 8 + (int)((seed >> 20) % 6u);
            gs_fill(x, top, w - 1, sy + 44 - top, SLEEVES[(seed >> 24) % 6u]);
            x += w;
        }
        gs_fill(0, sy + 44, GS_W, 4, GS_RGB(70, 46, 30));
        gs_fill(0, sy + 44, GS_W, 1, GS_RGB(110, 74, 46));
    }
}

static void draw_corner(int x, int y)
{
    gs_fill(x, y, 8, 8, CHROME);
    gs_fill(x, y + 7, 8, 1, GS_RGB(90, 94, 110));
    gs_fill(x + 7, y, 1, 8, GS_RGB(90, 94, 110));
    gs_fill(x, y, 8, 1, INK);
    gs_fill(x + 3, y + 3, 2, 2, GS_RGB(40, 42, 52));
}

static void draw_label_box(int y, int h, const char *label)
{
    bevel_box(PX, y, PW, h);
    gs_text(PX + 6, y + 3, label, GS_FONT_SMALL, LABEL, PANEL);
}

static void draw_frame(void)
{
    draw_shelves();
    gs_fill(0, 0, GS_W, 28, BASE);
    gs_text(8, 4, "CRATE DROP", GS_FONT_BIG, ORANGE, BASE);
    const char *name = mode_name(drop.game_mode);
    gs_text(GS_W - 8 - gs_text_width(name, GS_FONT_SMALL), 8, name, GS_FONT_SMALL, LABEL, BASE);
    for (int i = 0; i < 8; i++) {
        gs_fill(WX - 8 + i, WY, 1, WH, WOOD[i]);
        gs_fill(WX + WW + i, WY, 1, WH, WOOD[i]);
        gs_fill(WX, WY + WH + i, WW, 1, WOOD[i]);
    }
    draw_corner(WX - 8, WY - 8);
    draw_corner(WX + WW, WY - 8);
    draw_corner(WX - 8, WY + WH);
    draw_corner(WX + WW, WY + WH);
    draw_label_box(NEXT_Y, NEXT_H, gs_tr("NEXT", "PROSSIMO"));
    draw_label_box(SCORE_Y, BOX_H, gs_tr("SCORE", "PUNTI"));
    draw_label_box(LEVEL_Y, BOX_H, gs_tr("LEVEL", "LIVELLO"));
    bool timed = drop.game_mode == DROP_COUNTDOWN;
    draw_label_box(INFO_Y, BOX_H, timed ? gs_tr("TIME", "TEMPO") : gs_tr("CHAIN", "CATENA"));
    draw_label_box(BEST_Y, BOX_H, gs_tr("BEST", "RECORD"));
}

static void draw_value(int y, const char *text, GsColor color)
{
    if (gs_begin(PX + 3, y + 17, PW - 6, 20, PANEL)) {
        gs_text(PX + 6, y + 17, text, GS_FONT_BIG, color, GS_NONE);
        gs_end();
    }
}

static int info_value(void)
{
    if (drop.game_mode == DROP_COUNTDOWN) {
        return (drop.time_left + 29) / 30;
    }
    return drop.max_chain;
}

static void draw_next(void)
{
    if (!gs_begin(PX + PW / 2 - 20, NEXT_Y + 18, 40, NEXT_H - 21, PANEL)) {
        return;
    }
    PieceLook look = {.piece = drop.next, .on = true};
    look.piece.col = 0;
    look.piece.turn = 0;
    look.piece.y = (int16_t)((look.piece.size - 1) * DROP_CELL);
    look.ghost = look.piece.y;
    int top = NEXT_Y + 21 + (3 - look.piece.size) * 8;
    draw_piece_cells(&look, PX + PW / 2 - 8 - WX, top - WY);
    gs_end();
}

static void update_panel(bool force)
{
    char text[16];
    if (force || drop.shown_score != drop.score) {
        drop.shown_score = drop.score;
        put_number(text, drop.score);
        draw_value(SCORE_Y, text, GOLD);
    }
    if (force || drop.shown_level != drop.level) {
        drop.shown_level = drop.level;
        put_number(text, (uint32_t)drop.level);
        draw_value(LEVEL_Y, text, GOLD);
    }
    int info = info_value();
    if (force || drop.shown_info != info) {
        drop.shown_info = info;
        if (drop.game_mode == DROP_COUNTDOWN) {
            put_time(text, drop.time_left);
            draw_value(INFO_Y, text, info <= 10 ? ALERT : GOLD);
        } else {
            text[0] = 'x';
            put_number(text + 1, (uint32_t)info);
            draw_value(INFO_Y, text, GOLD);
        }
    }
    uint32_t best = drop.save.best[drop.game_mode];
    best = drop.score > best ? drop.score : best;
    if (force || drop.shown_best != best) {
        drop.shown_best = best;
        put_number(text, best);
        draw_value(BEST_Y, text, drop.score >= best && best > 0 ? INK : LABEL);
    }
}

static void draw_over_panel(void)
{
    char text[40];
    bevel_box(20, 104, 200, 128);
    if (drop.time_up && gs_italian()) {
        gs_text_center(122, "TEMPO SCADUTO!", GS_FONT_BIG, GOLD, PANEL);
    } else if (drop.time_up) {
        gs_text_center(112, "TIME UP!", GS_FONT_BIG_2X, GOLD, PANEL);
    } else {
        gs_sprite(&WORD_FULL, (GS_W - WORD_FULL.w) / 2, 122);
    }
    put_number(put_text(text, gs_tr("Score ", "Punti ")), drop.score);
    gs_text_center(156, text, GS_FONT_BIG, INK, PANEL);
    char *end = put_number(put_text(text, gs_tr("Level ", "Livello ")), (uint32_t)drop.level);
    put_number(put_text(end, gs_tr("   Best chain x", "   Miglior catena x")),
               (uint32_t)drop.max_chain);
    gs_text_center(180, text, GS_FONT_SMALL, LABEL, PANEL);
    gs_text_center(208, gs_tr("OK: title", "OK: titolo"), GS_FONT_SMALL, LABEL, PANEL);
}

static void draw_new_best(void)
{
    if (!drop.new_best) {
        return;
    }
    bool on = (gs_frame() / 10) % 2 == 0;
    if (gs_begin(40, 194, 160, 14, PANEL)) {
        gs_text_center(193, gs_tr("NEW BEST!", "NUOVO RECORD!"), GS_FONT_SMALL, on ? GOLD : ORANGE,
                       GS_NONE);
        gs_end();
    }
}

static void draw_title_crates(void)
{
    int lit = drop.shown_title_lit;
    for (int i = 0; i < DROP_COLOURS; i++) {
        int x = GS_W / 2 - 3 * 20 + i * 20 + 2;
        if (gs_begin(x, 166, 16, 16, PANEL)) {
            gs_sprite(i == lit ? LITS[i] : CRATES[i], x, i == lit ? 165 : 166);
            gs_end();
        }
    }
}

static void draw_title_mode(void)
{
    char text[24];
    gs_fill(18, 192, GS_W - 36, 64, PANEL);
    char *end = put_text(text, "<  ");
    end = put_text(end, mode_name(drop.title_mode));
    put_text(end, "  >");
    gs_text_center(194, text, GS_FONT_BIG, INK, PANEL);
    gs_text_center(216, mode_hint(drop.title_mode), GS_FONT_SMALL, LABEL, PANEL);
    put_number(put_text(text, gs_tr("Best ", "Record ")), drop.save.best[drop.title_mode]);
    gs_text_center(236, text, GS_FONT_SMALL, GOLD, PANEL);
}

static void draw_title_sound(void)
{
    const char *label = gs_sound_enabled() ? gs_tr("VOL-: sound on ", "VOL-: suoni sì  ")
                                           : gs_tr("VOL-: sound off", "VOL-: suoni no");
    gs_text_center(296, label, GS_FONT_SMALL, LABEL, PANEL);
}

static void logo_word(int y, const char *word, GsColor color)
{
    int w = gs_text_width(word, GS_FONT_BIG_3X) + 3;
    int x = (GS_W - w) / 2;
    int h = gs_text_height(GS_FONT_BIG_3X) + 3;
    int rows = GS_BOX_PIXELS / w;
    for (int top = y; top < y + h; top += rows) {
        int strip = top + rows > y + h ? y + h - top : rows;
        if (gs_begin(x, top, w, strip, PANEL)) {
            gs_text(x + 3, y + 3, word, GS_FONT_BIG_3X, SHADOW, GS_NONE);
            gs_text(x, y, word, GS_FONT_BIG_3X, color, GS_NONE);
            gs_end();
        }
    }
}

static void draw_title(void)
{
    draw_shelves();
    bevel_box(14, 24, 212, 292);
    logo_word(30, "CRATE", ORANGE);
    logo_word(90, "DROP", GS_RGB(110, 210, 255));
    draw_title_crates();
    draw_title_mode();
    gs_text_center(264, gs_tr("Wheel: move   OK: turn", "Rotella: muovi   OK: ruota"),
                   GS_FONT_SMALL, LABEL, PANEL);
    gs_text_center(280, gs_tr("VOL-: soft   VOL+: hard drop", "VOL-: scendi   VOL+: lascia cadere"),
                   GS_FONT_SMALL, LABEL, PANEL);
    draw_title_sound();
}

static void redraw(void)
{
    if (drop.mode == DROP_MODE_TITLE) {
        draw_title();
        return;
    }
    draw_frame();
    for (int row = 0; row < DROP_ROWS; row++) {
        for (int col = 0; col < DROP_COLS; col++) {
            drop.drawn[row][col] = cell_look(row, col);
        }
    }
    drop.drawn_piece.on = false;
    drop.dirty = ALL_ROWS;
    render_well();
    update_panel(true);
    draw_next();
    if (drop.mode == DROP_MODE_OVER) {
        draw_over_panel();
        draw_new_best();
    }
}

static void write_save(void)
{
    if (drop.save_dirty && gs_write("save.bin", &drop.save, sizeof drop.save)) {
        drop.save_dirty = false;
    }
}

static void leave(void)
{
    write_save();
}

static void start(void)
{
    drop = (Drop){.mode = DROP_MODE_TITLE, .level = 1, .shown_title_lit = -1};
    DropSave save;
    if (gs_read("save.bin", 0, &save, sizeof save) && save.magic == DROP_SAVE_MAGIC) {
        drop.save = save;
    } else {
        drop.save = (DropSave){.magic = DROP_SAVE_MAGIC, .version = 1};
    }
}

static void spawn(void)
{
    drop.piece = drop.next;
    drop.piece.col = SPAWN_COL;
    drop.piece.turn = 0;
    drop.piece.y = -DROP_CELL;
    drop.y16 = drop.piece.y * 16;
    drop.lock = 0;
    drop.lock_resets = 0;
    drop.soft_from = drop.piece.y;
    drop.chain = 0;
    drop.phase = DROP_PHASE_FALL;
    new_piece(&drop.next);
    draw_next();
}

static void begin_play(int game_mode)
{
    DropSave save = drop.save;
    int title_mode = drop.title_mode;
    drop = (Drop){.mode = DROP_MODE_PLAY, .game_mode = game_mode, .title_mode = title_mode, .level = 1,
                  .save = save, .time_left = DROP_COUNTDOWN_FRAMES};
    new_piece(&drop.next);
    spawn();
    sound(523, 70, GS_WAVE_TRIANGLE, 0, 70);
    sound(784, 120, GS_WAVE_TRIANGLE, 20, 60);
    gs_redraw();
}

static void finish(void)
{
    drop.mode = DROP_MODE_OVER;
    drop.over_wait = 20;
    int m = drop.game_mode;
    drop.save.games++;
    if (drop.score > drop.save.best[m]) {
        drop.save.best[m] = drop.score;
        drop.new_best = drop.score > 0;
    }
    if (drop.level > drop.save.best_level[m]) {
        drop.save.best_level[m] = (uint16_t)drop.level;
    }
    if (drop.max_chain > drop.save.best_chain[m]) {
        drop.save.best_chain[m] = (uint16_t)drop.max_chain;
    }
    drop.save_dirty = true;
    write_save();
    gs_redraw();
}

static void start_dead(bool time_up)
{
    drop.phase = DROP_PHASE_DEAD;
    drop.time_up = time_up;
    drop.timer = 0;
    drop.dead_rows = 0;
    sound(330, 500, GS_WAVE_SQUARE, -60, 70);
    sound(110, 600, GS_WAVE_NOISE, 0, 40);
    shake(12, 3);
}

static void score_clear(void)
{
    int count = 0;
    int sum_x = 0;
    int top = WH;
    int beats = 0;
    for (int row = 0; row < DROP_ROWS; row++) {
        for (int col = 0; col < DROP_COLS; col++) {
            if (drop.marks[row][col] != 0) {
                count++;
                sum_x += col * DROP_CELL + 8;
                top = row * DROP_CELL < top ? row * DROP_CELL : top;
                beats += drop.board.cell[row][col] == DROP_BEAT;
            }
        }
    }
    drop.marked = count;
    uint32_t base = (uint32_t)(count * 10 + (count > 3 ? (count - 3) * 10 : 0));
    uint32_t points = base * (uint32_t)drop.chain * (uint32_t)drop.level;
    drop.score += points;
    char text[12];
    text[0] = '+';
    put_number(text + 1, points);
    int x = count > 0 ? sum_x / count : WW / 2;
    int y = top > 30 ? top - 22 : top + 4;
    if (drop.chain >= 2) {
        char chain[8];
        chain[0] = 'x';
        put_number(chain + 1, (uint32_t)drop.chain);
        add_popup(WW / 2, y > 60 ? y - 24 : y + 24, chain, GOLD, true);
    }
    add_popup(x, y, text, beats > 0 ? ALERT : INK, false);
    uint16_t pitch = (uint16_t)(440 + 110 * (drop.chain > 8 ? 8 : drop.chain));
    sound(pitch, 90, GS_WAVE_TRIANGLE, 30, 75);
    if (drop.chain >= 2) {
        sound((uint16_t)(pitch * 3 / 2), 140, GS_WAVE_SQUARE, 40, 45);
        shake(8 + drop.chain * 2, drop.chain > 4 ? 4 : drop.chain);
    }
    if (beats > 0) {
        sound(90, 260, GS_WAVE_NOISE, 0, 80);
        sound(60, 300, GS_WAVE_SQUARE, -20, 70);
        shake(16, 4);
    }
}

static void resolve(void)
{
    for (int row = 0; row < DROP_ROWS; row++) {
        for (int col = 0; col < DROP_COLS; col++) {
            drop.marks[row][col] = 0;
        }
    }
    int count = drop_mark_beats(&drop.board, drop.marks);
    count += drop_mark_matches(&drop.board, drop.marks);
    if (count == 0) {
        spawn();
        return;
    }
    drop.chain++;
    drop.max_chain = drop.chain > drop.max_chain ? drop.chain : drop.max_chain;
    score_clear();
    drop.phase = DROP_PHASE_FLASH;
    drop.timer = 0;
}

static void lock_piece(void)
{
    if (!drop_piece_lock(&drop.board, &drop.piece)) {
        start_dead(false);
        return;
    }
    sound(140, 50, GS_WAVE_NOISE, 0, 50);
    drop.phase = DROP_PHASE_DROP;
    drop.timer = 0;
}

static void try_move(int step)
{
    int col = drop.piece.col + step;
    if (drop_piece_fits(&drop.board, &drop.piece, col, drop.piece.y)) {
        drop.piece.col = (int8_t)col;
        sound(1200, 12, GS_WAVE_SQUARE, 0, 25);
    }
}

static void fall(const GsInput *input)
{
    int steps = input->wheel < 0 ? -input->wheel : input->wheel;
    for (int i = 0; i < steps && i < DROP_COLS; i++) {
        try_move(input->wheel > 0 ? 1 : -1);
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        int before = drop.piece.y;
        if (drop_piece_rotate(&drop.board, &drop.piece)) {
            drop.y16 += (drop.piece.y - before) * 16;
            sound(880, 30, GS_WAVE_TRIANGLE, 20, 45);
        } else {
            sound(200, 30, GS_WAVE_SQUARE, 0, 30);
        }
    }
    int landing = drop_piece_landing(&drop.board, &drop.piece);
    if ((input->pressed & GS_BTN_UP) != 0) {
        int rows = (landing - drop.piece.y + DROP_CELL - 1) / DROP_CELL;
        drop.score += (uint32_t)(rows > 0 ? rows * 2 : 0);
        drop.piece.y = (int16_t)landing;
        shake(5, 2);
        sound(220, 60, GS_WAVE_SQUARE, -30, 55);
        lock_piece();
        return;
    }
    bool soft = (input->down & GS_BTN_DOWN) != 0;
    if (!soft) {
        drop.soft_from = drop.piece.y;
    }
    drop.y16 += soft && speed16() < SOFT_SPEED ? SOFT_SPEED : speed16();
    if (drop.y16 >= landing * 16) {
        drop.y16 = landing * 16;
        drop.lock++;
    } else if (drop.lock > 0) {
        if (drop.lock_resets < LOCK_RESETS) {
            drop.lock = 0;
        }
        drop.lock_resets++;
    }
    drop.piece.y = (int16_t)floor16(drop.y16);
    if (soft && drop.piece.y - drop.soft_from >= DROP_CELL) {
        drop.score += (uint32_t)((drop.piece.y - drop.soft_from) / DROP_CELL);
        drop.soft_from += (drop.piece.y - drop.soft_from) / DROP_CELL * DROP_CELL;
    }
    if (drop.lock >= (soft ? SOFT_LOCK_FRAMES : LOCK_FRAMES)) {
        lock_piece();
    }
}

static void level_check(void)
{
    int level = 1 + drop.cleared / PER_LEVEL;
    level = level > MAX_LEVEL ? MAX_LEVEL : level;
    if (level > drop.level) {
        drop.level = level;
        char text[12];
        put_number(put_text(text, gs_tr("LEVEL ", "LIVELLO ")), (uint32_t)level);
        add_popup(WW / 2, 60, text, GS_RGB(110, 210, 255), false);
        sound(660, 80, GS_WAVE_TRIANGLE, 0, 60);
        sound(990, 160, GS_WAVE_TRIANGLE, 30, 60);
    }
}

static void play(const GsInput *input)
{
    if (drop.game_mode == DROP_COUNTDOWN && drop.phase != DROP_PHASE_DEAD) {
        drop.time_left--;
        if (drop.time_left <= 300 && drop.time_left > 0 && drop.time_left % 30 == 0) {
            sound(1500, 25, GS_WAVE_SQUARE, 0, 35);
        }
        if (drop.time_left <= 0) {
            drop.time_left = 0;
            start_dead(true);
        }
    }
    drop.timer++;
    switch (drop.phase) {
    case DROP_PHASE_FALL:
        fall(input);
        break;
    case DROP_PHASE_FLASH:
        if (drop.timer >= FLASH_FRAMES) {
            drop.phase = DROP_PHASE_POP;
            drop.timer = 0;
            sound(1320, 40, GS_WAVE_NOISE, 0, 30);
        }
        break;
    case DROP_PHASE_POP:
        if (drop.timer >= POP_FRAMES) {
            drop.cleared += drop_clear_marked(&drop.board, drop.marks);
            for (int row = 0; row < DROP_ROWS; row++) {
                for (int col = 0; col < DROP_COLS; col++) {
                    drop.marks[row][col] = 0;
                }
            }
            level_check();
            drop.phase = DROP_PHASE_DROP;
            drop.timer = 0;
        }
        break;
    case DROP_PHASE_DROP:
        if (drop.timer % 2 == 0 && !drop_fall_step(&drop.board)) {
            resolve();
        }
        break;
    case DROP_PHASE_DEAD:
        if (drop.timer % 2 == 0) {
            drop.dead_rows++;
        }
        if (drop.dead_rows > DROP_ROWS + 4) {
            finish();
            return;
        }
        break;
    default:
        break;
    }
    update_popups();
    render_well();
    update_panel(false);
}

static void title(const GsInput *input)
{
    if (input->wheel != 0) {
        drop.title_mode = (drop.title_mode + (input->wheel > 0 ? 1 : DROP_GAME_MODES - 1)) % DROP_GAME_MODES;
        sound(1000, 15, GS_WAVE_SQUARE, 0, 30);
        draw_title_mode();
    }
    if ((input->pressed & GS_BTN_DOWN) != 0) {
        gs_sound_enable(!gs_sound_enabled());
        draw_title_sound();
    }
    if (gs_frame() % 6 == 0) {
        drop.shown_title_lit = (drop.shown_title_lit + 1) % (DROP_COLOURS + 4);
        draw_title_crates();
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        begin_play(drop.title_mode);
    }
}

static void over(const GsInput *input)
{
    if (drop.over_wait > 0) {
        drop.over_wait--;
    } else if ((input->pressed & GS_BTN_OK) != 0) {
        drop.mode = DROP_MODE_TITLE;
        drop.shown_title_lit = -1;
        gs_redraw();
        return;
    }
    if (gs_frame() % 10 == 0) {
        draw_new_best();
    }
}

static void frame(const GsInput *input)
{
    switch (drop.mode) {
    case DROP_MODE_TITLE:
        title(input);
        break;
    case DROP_MODE_PLAY:
        play(input);
        break;
    default:
        over(input);
        break;
    }
}

DropInfo drop_info(void)
{
    return (DropInfo){.mode = drop.mode,
                      .phase = drop.phase,
                      .game_mode = drop.game_mode,
                      .score = drop.score,
                      .best = {drop.save.best[0], drop.save.best[1]},
                      .level = drop.level,
                      .chain = drop.chain,
                      .max_chain = drop.max_chain,
                      .cleared = drop.cleared,
                      .time_left = drop.time_left,
                      .new_best = drop.new_best};
}

DropBoard *drop_board(void)
{
    return &drop.board;
}

DropPiece *drop_current(void)
{
    return &drop.piece;
}

DropPiece *drop_next(void)
{
    return &drop.next;
}

const GsGame drop_game = {.fps = 30,
                          .background = GS_RGB(34, 24, 22),
                          .start = start,
                          .frame = frame,
                          .redraw = redraw,
                          .leave = leave};

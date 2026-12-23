#include <stddef.h>

#include "art.h"
#include "klondike.h"
#include "soli.h"

enum {
    CW = 30,
    CH = 42,
    HUD_H = 20,
    TOP_Y = 24,
    TAB_Y = 74,
    COL_X0 = 6,
    COL_STEP = 33,
    GAP_DOWN = 4,
    GAP_UP = 12,
    FAN = 11,
    FLIGHTS = 32,
    DIRTY = 24,
    MOVE_FRAMES = 7,
    AUTO_FRAMES = 5,
    DEAL_FRAMES = 8,
    TOAST_FRAMES = 60,
    SAVE_MAGIC = 0x494C4F53,
    SAVE_VERSION = 1,
    MENU_X = 28,
    MENU_W = 184,
    MENU_Y = 56,
    MENU_ROW = 24,
    MENU_ITEMS = 6,
    MENU_H = 40 + MENU_ITEMS * MENU_ROW + 44,
    WIN_X = 20,
    WIN_Y = 96,
    WIN_W = 200,
    WIN_H = 132,
    SLOT_TABLEAU = 4,
    SLOT_STOCK = 5,
    SLOT_WASTE = 6
};

typedef struct Rect {
    int x;
    int y;
    int w;
    int h;
} Rect;

typedef struct Flight {
    uint8_t pile;
    uint8_t first;
    uint8_t count;
    uint8_t delay;
    uint8_t frame;
    uint8_t frames;
    int16_t sx;
    int16_t sy;
    int16_t gx;
    int16_t gy;
    Rect drawn;
} Flight;

typedef struct Save {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint32_t wins;
    uint32_t played;
    uint32_t best_ms;
    uint32_t elapsed_ms;
    uint16_t best_moves;
    uint8_t draw_pref;
    uint8_t sound;
    uint8_t in_game;
    uint8_t spare[3];
    KGame game;
    uint32_t check;
} Save;

typedef struct Soli {
    KGame game;
    uint8_t cursor_pile;
    uint8_t cursor_depth;
    bool holding;
    uint8_t src;
    uint8_t count;
    bool menu;
    bool want_menu;
    uint8_t menu_sel;
    bool won;
    bool autoplay;
    bool have_game;
    bool record;
    bool sound;
    uint8_t draw_pref;
    uint32_t wins;
    uint32_t played;
    uint32_t best_ms;
    uint16_t best_moves;
    uint32_t elapsed_ms;
    uint32_t last_ms;
    uint32_t shown_seconds;
    uint16_t shown_moves;
    const char *toast;
    uint32_t toast_until;
    uint32_t won_frame;
    int flight_count;
    Flight flights[FLIGHTS];
    int dirty_count;
    Rect dirty[DIRTY];
    GsColor *buf;
    int bx;
    int by;
    int bw;
    int bh;
    int cx0;
    int cy0;
    int cx1;
    int cy1;
} Soli;

#define FELT GS_RGB(24, 105, 65)
static const GsColor FELT_BANDS[3] = {GS_RGB(24, 85, 49), GS_RGB(24, 93, 57), GS_RGB(24, 97, 57)};
static const GsColor FELT_RING = GS_RGB(41, 117, 74);
static const GsColor FELT_HUB = GS_RGB(24, 97, 57);
static const GsColor SHADOW = GS_RGB(10, 56, 32);
static const GsColor PAPER = GS_RGB(250, 249, 244);
static const GsColor EDGE = GS_RGB(120, 124, 140);
static const GsColor EDGE_DARK = GS_RGB(90, 94, 108);
static const GsColor FOOT = GS_RGB(222, 220, 212);
static const GsColor INK_RED = GS_RGB(212, 28, 44);
static const GsColor INK_BLACK = GS_RGB(26, 26, 34);
static const GsColor SLOT = GS_RGB(110, 190, 140);
static const GsColor SELECT = GS_RGB(110, 170, 255);
static const GsColor SELECT_HI = GS_RGB(154, 196, 255);
static const GsColor TARGET = GS_RGB(255, 206, 30);
static const GsColor TARGET_HI = GS_RGB(255, 221, 98);
static const GsColor HUD_TEXT = GS_RGB(230, 232, 240);
static const GsColor HUD_DIM = GS_RGB(150, 156, 176);
static const GsColor HUD_GOLD = GS_RGB(255, 206, 30);
static const GsColor PANEL = GS_RGB(22, 23, 30);
static const GsColor PANEL_EDGE = GS_RGB(88, 92, 107);
static const GsColor PANEL_PICK = GS_RGB(48, 92, 170);
static const GsColor HUD_ROWS[HUD_H] = {
    GS_RGB(88, 92, 107), GS_RGB(63, 67, 80), GS_RGB(63, 67, 80), GS_RGB(59, 63, 75), GS_RGB(54, 57, 69),
    GS_RGB(54, 57, 69),  GS_RGB(49, 52, 63), GS_RGB(45, 48, 59), GS_RGB(42, 44, 54), GS_RGB(38, 41, 50),
    GS_RGB(23, 24, 31),  GS_RGB(22, 23, 30), GS_RGB(22, 23, 30), GS_RGB(20, 21, 28), GS_RGB(19, 20, 26),
    GS_RGB(19, 20, 26),  GS_RGB(17, 18, 24), GS_RGB(17, 18, 24), GS_RGB(15, 16, 21), GS_RGB(8, 8, 12),
};
static const char *const MENU_LABELS[2][MENU_ITEMS] = {
    {"Resume", "New game", "Draw", "Undo", "Sound", "Quit"},
    {"Riprendi", "Nuova partita", "Pesca", "Annulla mossa", "Suoni", "Esci"}};

static Soli S;
static Save save_file;

static int min_i(int a, int b)
{
    return a < b ? a : b;
}

static int max_i(int a, int b)
{
    return a > b ? a : b;
}

static KBoard *board(void)
{
    return &S.game.b;
}

static void blip(uint16_t hertz, uint16_t ms, uint8_t wave, int16_t slide, uint8_t volume)
{
    if (S.sound) {
        gs_blip(hertz, ms, wave, slide, volume);
    }
}

static char *put_text(char *at, const char *text)
{
    while (*text != '\0') {
        *at++ = *text++;
    }
    *at = '\0';
    return at;
}

static char *put_number(char *at, uint32_t value, int width)
{
    char digits[10];
    int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0 && count < 10);
    while (count < width) {
        digits[count++] = '0';
    }
    while (count > 0) {
        *at++ = digits[--count];
    }
    *at = '\0';
    return at;
}

static char *put_time(char *at, uint32_t ms)
{
    uint32_t seconds = ms / 1000u;
    if (seconds > 99u * 60u + 59u) {
        seconds = 99u * 60u + 59u;
    }
    at = put_number(at, seconds / 60u, 2);
    at = put_text(at, ":");
    return put_number(at, seconds % 60u, 2);
}

static int col_x(int column)
{
    return COL_X0 + column * COL_STEP;
}

static int held_count(int pile)
{
    return S.holding && pile == S.src ? S.count : 0;
}

static int fan_count(void)
{
    int n = board()->n[K_WASTE];
    return S.game.draw == 3 ? min_i(3, n) : min_i(1, n);
}

static void pile_xy(int pile, int index, int *x, int *y)
{
    const KBoard *b = board();
    *y = TOP_Y;
    if (pile == K_STOCK) {
        *x = col_x(0);
    } else if (pile == K_WASTE) {
        int first_fan = b->n[K_WASTE] - fan_count();
        *x = col_x(1) + (index > first_fan ? (index - first_fan) * FAN : 0);
    } else if (k_is_foundation(pile)) {
        *x = col_x(pile - K_FOUND + 3);
    } else {
        *x = col_x(pile - K_TAB);
        int top = TAB_Y;
        for (int i = 0; i < index && i < b->n[pile]; i++) {
            top += k_up(b->c[pile][i]) ? GAP_UP : GAP_DOWN;
        }
        *y = top;
    }
}

static void landing_xy(int pile, int *x, int *y)
{
    int n = board()->n[pile] - held_count(pile);
    pile_xy(pile, pile == K_WASTE ? board()->n[K_WASTE] - 1 : n, x, y);
}

static void hand_xy(int *x, int *y)
{
    landing_xy(S.cursor_pile, x, y);
    *x += 3;
    *y += 3;
}

static Rect rect_pile(int pile)
{
    int x;
    int y;
    pile_xy(pile, 0, &x, &y);
    if (!k_is_tableau(pile)) {
        return (Rect){x - 2, y - 2, CW + 4 + (pile == K_WASTE ? 2 * FAN : 0), CH + 4};
    }
    int n = board()->n[pile];
    int last_y = y;
    if (n > 0) {
        pile_xy(pile, n - 1, &x, &last_y);
    }
    return (Rect){x - 2, y - 2, CW + 4, last_y - y + CH + 4};
}

static Rect rect_hand(void)
{
    int x;
    int y;
    hand_xy(&x, &y);
    return (Rect){x - 2, y - 2, CW + 6, (S.count - 1) * GAP_UP + CH + 6};
}

static Rect rect_cursor(void)
{
    int pile = S.cursor_pile;
    int n = board()->n[pile];
    int x;
    int y;
    if (k_is_tableau(pile) && n > 0) {
        int last_y;
        pile_xy(pile, n - 1 - S.cursor_depth, &x, &y);
        pile_xy(pile, n - 1, &x, &last_y);
        return (Rect){x - 2, y - 2, CW + 4, last_y - y + CH + 4};
    }
    pile_xy(pile, n > 0 ? n - 1 : 0, &x, &y);
    return (Rect){x - 2, y - 2, CW + 4, CH + 4};
}

static Rect rect_target(int pile)
{
    int n = board()->n[pile] - held_count(pile);
    int x;
    int y;
    pile_xy(pile, k_is_tableau(pile) && n > 0 ? n - 1 : 0, &x, &y);
    return (Rect){x - 2, y - 2, CW + 4, CH + 4};
}

static bool hidden(int pile, int index)
{
    for (int i = 0; i < S.flight_count; i++) {
        const Flight *f = &S.flights[i];
        if (f->pile == pile && index >= f->first && index < f->first + f->count) {
            return true;
        }
    }
    return false;
}

static bool is_target(int pile)
{
    return S.holding && pile != S.src && k_can_drop(board(), S.src, S.count, pile);
}

static bool cursor_shown(void)
{
    return !S.won && !S.autoplay;
}

static void clip_to(int x, int y, int w, int h)
{
    S.cx0 = max_i(x, S.bx);
    S.cy0 = max_i(y, S.by);
    S.cx1 = min_i(x + w, S.bx + S.bw);
    S.cy1 = min_i(y + h, S.by + S.bh);
}

static bool clip_empty(void)
{
    return S.cx0 >= S.cx1 || S.cy0 >= S.cy1;
}

static void px_fill(int x, int y, int w, int h, GsColor color)
{
    int x0 = max_i(x, S.cx0);
    int x1 = min_i(x + w, S.cx1);
    int y0 = max_i(y, S.cy0);
    int y1 = min_i(y + h, S.cy1);
    for (int row = y0; row < y1; row++) {
        GsColor *at = &S.buf[(row - S.by) * S.bw + (x0 - S.bx)];
        for (int col = x0; col < x1; col++) {
            *at++ = color;
        }
    }
}

static uint32_t row_bits(const void *rows, int size, int row)
{
    if (size == 1) {
        return ((const uint8_t *)rows)[row];
    }
    if (size == 2) {
        return ((const uint16_t *)rows)[row];
    }
    return ((const uint32_t *)rows)[row];
}

static void px_bits(const void *rows, int size, int w, int h, int x, int y, GsColor color, bool flip)
{
    int x0 = max_i(x, S.cx0);
    int x1 = min_i(x + w, S.cx1);
    int y0 = max_i(y, S.cy0);
    int y1 = min_i(y + h, S.cy1);
    for (int row = y0; row < y1; row++) {
        int r = row - y;
        uint32_t bits = row_bits(rows, size, flip ? h - 1 - r : r);
        GsColor *at = &S.buf[(row - S.by) * S.bw + (x0 - S.bx)];
        for (int col = x0; col < x1; col++, at++) {
            int c = col - x;
            int shift = flip ? c : w - 1 - c;
            if (((bits >> shift) & 1u) != 0) {
                *at = color;
            }
        }
    }
}

static void px_pal4(const uint8_t *data, const uint16_t *palette, int w, int h, int x, int y)
{
    int x0 = max_i(x, S.cx0);
    int x1 = min_i(x + w, S.cx1);
    int y0 = max_i(y, S.cy0);
    int y1 = min_i(y + h, S.cy1);
    for (int row = y0; row < y1; row++) {
        GsColor *at = &S.buf[(row - S.by) * S.bw + (x0 - S.bx)];
        for (int col = x0; col < x1; col++, at++) {
            int i = (row - y) * w + (col - x);
            int index = (i & 1) != 0 ? data[i >> 1] & 15 : data[i >> 1] >> 4;
            if (index != 0) {
                *at = palette[index];
            }
        }
    }
}

static void px_frame(int x, int y, int w, int h, GsColor color, GsColor light)
{
    px_fill(x + 1, y, w - 2, 1, color);
    px_fill(x, y + 1, 2, h - 2, color);
    px_fill(x + w - 2, y + 1, 2, h - 2, color);
    px_fill(x + 2, y + 1, w - 4, 1, light);
    px_fill(x + 2, y + h - 2, w - 4, 1, color);
    px_fill(x + 1, y + h - 1, w - 2, 1, color);
}

static GsColor felt_at(int x, int y)
{
    int edge = min_i(min_i(x, y), min_i(GS_W - 1 - x, GS_H - 1 - y));
    GsColor color = edge < 5 ? FELT_BANDS[0] : edge < 12 ? FELT_BANDS[1] : edge < 20 ? FELT_BANDS[2] : FELT;
    int dx = x - 120;
    int dy = y - 236;
    int d2 = dx * dx + dy * dy;
    if (d2 >= 3600) {
        return color;
    }
    if (d2 < 196) {
        return FELT_HUB;
    }
    for (int k = 2; k < 8; k++) {
        if (d2 >= 64 * k * k && d2 < (8 * k + 1) * (8 * k + 1)) {
            return FELT_RING;
        }
    }
    return color;
}

static void px_felt(void)
{
    for (int row = 0; row < S.bh; row++) {
        int y = S.by + row;
        GsColor *at = &S.buf[row * S.bw];
        int dy = y - 236;
        bool plain = (dy * dy >= 3600 || S.bx + S.bw <= 60 || S.bx >= 181) && y >= 20 && y < GS_H - 20;
        for (int col = 0; col < S.bw; col++) {
            int x = S.bx + col;
            at[col] = plain && x >= 20 && x < GS_W - 20 ? FELT : felt_at(x, y);
        }
    }
}

static void draw_card(uint8_t card, int x, int y, int visible)
{
    clip_to(x, y, CW, visible);
    if (clip_empty()) {
        return;
    }
    if (!k_up(card)) {
        px_pal4(ART_BACK, ART_BACK_PAL, CW, CH, x, y);
        return;
    }
    px_fill(x + 1, y, CW - 2, 1, EDGE);
    px_fill(x, y + 1, 1, CH - 2, EDGE);
    px_fill(x + 1, y + 1, CW - 2, CH - 3, PAPER);
    px_fill(x + 1, y + CH - 2, CW - 2, 1, FOOT);
    px_fill(x + CW - 1, y + 1, 1, CH - 2, EDGE_DARK);
    px_fill(x + 1, y + CH - 1, CW - 2, 1, EDGE_DARK);
    int rank = k_rank(card) - 1;
    int suit = k_suit(card);
    GsColor ink = k_red(card) ? INK_RED : INK_BLACK;
    int rank_w = ART_RANK_W[rank];
    px_bits(&ART_RANK[rank * 7], 2, rank_w, 7, x + 2, y + 2, ink, false);
    px_bits(&ART_SUIT[suit * 7], 1, 7, 7, x + CW - 9, y + 2, ink, false);
    if (y + 12 >= S.cy1) {
        return;
    }
    px_bits(&ART_RANK[rank * 7], 2, rank_w, 7, x + CW - 2 - rank_w, y + CH - 10, ink, true);
    if (rank >= 10) {
        int panel = (rank - 10) * 2 + (k_red(card) ? 0 : 1);
        px_pal4(&ART_EMBLEM[panel * 180], &ART_EMBLEM_PAL[panel * 16], 18, 20, x + 6, y + 14);
        px_bits(&ART_SUIT[suit * 7], 1, 7, 7, x + 2, y + CH - 10, ink, false);
    } else if (rank == 0) {
        px_bits(&ART_PIP_BIG[suit * 15], 2, 15, 15, x + 7, y + 15, ink, false);
    } else {
        px_bits(&ART_PIP[suit * 11], 2, 11, 11, x + 9, y + 18, ink, false);
        px_bits(&ART_SUIT[suit * 7], 1, 7, 7, x + 2, y + CH - 10, ink, false);
    }
}

static void draw_slot(int slot, int x, int y)
{
    clip_to(x, y, CW, CH);
    if (!clip_empty()) {
        px_bits(&ART_SLOT[slot * CH], 4, CW, CH, x, y, SLOT, false);
    }
}

static bool overlaps(Rect a)
{
    return a.x < S.bx + S.bw && a.x + a.w > S.bx && a.y < S.by + S.bh && a.y + a.h > S.by;
}

static void draw_top_pile(int pile, int slot)
{
    const KBoard *b = board();
    int n = b->n[pile] - held_count(pile);
    int x;
    int y;
    pile_xy(pile, 0, &x, &y);
    int i = n - 1;
    while (i >= 0 && hidden(pile, i)) {
        i--;
    }
    if (i < 0) {
        draw_slot(slot, x, y);
    } else {
        draw_card(b->c[pile][i], x, y, CH);
    }
}

static void draw_waste(void)
{
    const KBoard *b = board();
    int n = b->n[K_WASTE] - held_count(K_WASTE);
    int x;
    int y;
    pile_xy(K_WASTE, 0, &x, &y);
    if (n == 0 || hidden(K_WASTE, 0)) {
        draw_slot(SLOT_WASTE, x, y);
    }
    for (int i = max_i(0, b->n[K_WASTE] - fan_count() - 2); i < n; i++) {
        if (!hidden(K_WASTE, i)) {
            pile_xy(K_WASTE, i, &x, &y);
            draw_card(b->c[K_WASTE][i], x, y, CH);
        }
    }
}

static void draw_column(int pile)
{
    const KBoard *b = board();
    int n = b->n[pile] - held_count(pile);
    int x;
    int y;
    pile_xy(pile, 0, &x, &y);
    if (n == 0 || hidden(pile, 0)) {
        draw_slot(SLOT_TABLEAU, x, y);
    }
    for (int i = 0; i < n; i++) {
        uint8_t card = b->c[pile][i];
        int gap = k_up(card) ? GAP_UP : GAP_DOWN;
        if (!hidden(pile, i)) {
            bool covered = i + 1 < n && !hidden(pile, i + 1);
            draw_card(card, x, y, covered ? gap : CH);
        }
        y += gap;
    }
}

static void draw_hand(void)
{
    int x;
    int y;
    hand_xy(&x, &y);
    int h = (S.count - 1) * GAP_UP + CH;
    clip_to(x, y, CW + 2, h + 2);
    px_fill(x + CW, y + 3, 2, h - 1, SHADOW);
    px_fill(x + 3, y + h, CW - 1, 2, SHADOW);
    const KBoard *b = board();
    int first = b->n[S.src] - S.count;
    for (int i = 0; i < S.count; i++) {
        draw_card(b->c[S.src][first + i], x, y + i * GAP_UP, i + 1 < S.count ? GAP_UP : CH);
    }
    clip_to(x - 2, y - 2, CW + 4, h + 4);
    px_frame(x - 2, y - 2, CW + 4, h + 4, SELECT, SELECT_HI);
}

static void flight_xy(const Flight *f, int i, int *x, int *y)
{
    int ex;
    int ey;
    pile_xy(f->pile, f->first + i, &ex, &ey);
    int sx = f->sx + f->gx * i;
    int sy = f->sy + f->gy * i;
    int t = f->frame;
    int n = f->frames;
    int num = t * (2 * n - t);
    int den = n * n;
    *x = sx + (ex - sx) * num / den;
    *y = sy + (ey - sy) * num / den;
}

static Rect flight_rect(const Flight *f)
{
    int x0 = GS_W;
    int y0 = GS_H;
    int x1 = 0;
    int y1 = 0;
    for (int i = 0; i < f->count; i++) {
        int x;
        int y;
        flight_xy(f, i, &x, &y);
        x0 = min_i(x0, x);
        y0 = min_i(y0, y);
        x1 = max_i(x1, x + CW);
        y1 = max_i(y1, y + CH);
    }
    return (Rect){x0, y0, x1 - x0, y1 - y0};
}

static void draw_flights(void)
{
    for (int k = 0; k < S.flight_count; k++) {
        const Flight *f = &S.flights[k];
        if (f->delay > 0 || !overlaps(f->drawn)) {
            continue;
        }
        for (int i = 0; i < f->count; i++) {
            int x;
            int y;
            flight_xy(f, i, &x, &y);
            draw_card(board()->c[f->pile][f->first + i], x, y, CH);
        }
    }
}

static void render_box(int x, int y, int w, int h)
{
    S.buf = gs_buffer();
    S.bx = x;
    S.by = y;
    S.bw = w;
    S.bh = h;
    px_felt();
    if (overlaps(rect_pile(K_STOCK))) {
        draw_top_pile(K_STOCK, SLOT_STOCK);
    }
    if (overlaps(rect_pile(K_WASTE))) {
        draw_waste();
    }
    for (int f = K_FOUND; f < K_TAB; f++) {
        if (overlaps(rect_pile(f))) {
            draw_top_pile(f, f - K_FOUND);
        }
    }
    for (int p = K_TAB; p < K_PILES; p++) {
        if (overlaps(rect_pile(p))) {
            draw_column(p);
        }
    }
    if (S.holding) {
        for (int p = K_FOUND; p < K_PILES; p++) {
            Rect r = rect_target(p);
            if (is_target(p) && overlaps(r)) {
                clip_to(r.x, r.y, r.w, r.h);
                px_frame(r.x, r.y, r.w, r.h, TARGET, TARGET_HI);
            }
        }
        if (overlaps(rect_hand())) {
            draw_hand();
        }
    } else if (cursor_shown()) {
        Rect r = rect_cursor();
        if (overlaps(r)) {
            clip_to(r.x, r.y, r.w, r.h);
            px_frame(r.x, r.y, r.w, r.h, SELECT, SELECT_HI);
        }
    }
    draw_flights();
}

static void paint(Rect r)
{
    int x0 = max_i(r.x, 0);
    int y0 = max_i(r.y, HUD_H);
    int x1 = min_i(r.x + r.w, GS_W);
    int y1 = min_i(r.y + r.h, GS_H);
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    int w = x1 - x0;
    int rows = GS_BOX_PIXELS / w;
    for (int y = y0; y < y1; y += rows) {
        int h = min_i(rows, y1 - y);
        render_box(x0, y, w, h);
        gs_blit(x0, y, w, h, gs_buffer());
    }
}

static void flush(void)
{
    for (int i = 0; i < S.dirty_count; i++) {
        paint(S.dirty[i]);
    }
    S.dirty_count = 0;
}

static void mark(Rect r)
{
    int x0 = max_i(r.x, 0);
    int y0 = max_i(r.y, HUD_H);
    int x1 = min_i(r.x + r.w, GS_W);
    int y1 = min_i(r.y + r.h, GS_H);
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    for (int i = 0; i < S.dirty_count; i++) {
        Rect *d = &S.dirty[i];
        int ux0 = min_i(d->x, x0);
        int uy0 = min_i(d->y, y0);
        int ux1 = max_i(d->x + d->w, x1);
        int uy1 = max_i(d->y + d->h, y1);
        if ((ux1 - ux0) * (uy1 - uy0) <= d->w * d->h + (x1 - x0) * (y1 - y0)) {
            *d = (Rect){ux0, uy0, ux1 - ux0, uy1 - uy0};
            return;
        }
    }
    if (S.dirty_count == DIRTY) {
        flush();
    }
    S.dirty[S.dirty_count++] = (Rect){x0, y0, x1 - x0, y1 - y0};
}

static void mark_view(void)
{
    if (S.holding) {
        mark(rect_hand());
        for (int p = K_FOUND; p < K_PILES; p++) {
            if (is_target(p)) {
                mark(rect_target(p));
            }
        }
    } else if (cursor_shown()) {
        mark(rect_cursor());
    }
}

static void touch(int a, int b)
{
    mark_view();
    mark(rect_pile(a));
    mark(rect_pile(b));
}

static void draw_hud(void)
{
    char left[24];
    char right[12];
    char middle[16];
    put_number(put_text(left, gs_tr("Moves ", "Mosse ")), S.game.moves, 1);
    put_time(right, S.elapsed_ms);
    const char *center = S.toast;
    if (center == NULL) {
        put_text(middle, S.game.draw == 3 ? gs_tr("Draw 3", "Pesca 3") : gs_tr("Draw 1", "Pesca 1"));
        center = middle;
    }
    int right_w = gs_text_width(right, GS_FONT_SMALL);
    for (int part = 0; part < 2; part++) {
        int top = part == 0 ? 0 : 17;
        int h = part == 0 ? 17 : HUD_H - 17;
        if (!gs_begin(0, top, GS_W, h, GS_NONE)) {
            continue;
        }
        for (int row = 0; row < h; row++) {
            gs_fill(0, top + row, GS_W, 1, HUD_ROWS[top + row]);
        }
        gs_text(6, 3, left, GS_FONT_SMALL, HUD_TEXT, GS_NONE);
        gs_text_center(3, center, GS_FONT_SMALL, S.toast != NULL ? HUD_GOLD : HUD_DIM, GS_NONE);
        gs_text(GS_W - 6 - right_w, 3, right, GS_FONT_SMALL, HUD_GOLD, GS_NONE);
        gs_end();
    }
    S.shown_seconds = S.elapsed_ms / 1000u;
    S.shown_moves = S.game.moves;
}

static void show_toast(const char *text)
{
    S.toast = text;
    S.toast_until = gs_frame() + TOAST_FRAMES;
    draw_hud();
}

static void menu_row_text(int item, char *text)
{
    char *at = put_text(text, MENU_LABELS[gs_italian() ? 1 : 0][item]);
    if (item == 2) {
        at = put_text(at, S.draw_pref == 3 ? gs_tr(" 3 cards", " 3 carte") : gs_tr(" 1 card", " 1 carta"));
    } else if (item == 4) {
        put_text(at, S.sound ? gs_tr(": on", ": s\xC3\xAC") : gs_tr(": off", ": no"));
    }
}

static void draw_menu_item(int item)
{
    int y = MENU_Y + 36 + item * MENU_ROW;
    bool picked = item == S.menu_sel;
    GsColor bg = picked ? PANEL_PICK : PANEL;
    if (!gs_begin(MENU_X + 4, y, MENU_W - 8, MENU_ROW - 2, bg)) {
        return;
    }
    char text[32];
    menu_row_text(item, text);
    gs_text(MENU_X + 14, y + 4, text, GS_FONT_SMALL, HUD_TEXT, GS_NONE);
    if (item == 2 && S.draw_pref != S.game.draw) {
        const char *note = gs_tr("next game", "prossima");
        gs_text(MENU_X + MENU_W - 12 - gs_text_width(note, GS_FONT_SMALL), y + 4, note, GS_FONT_SMALL, HUD_GOLD,
                GS_NONE);
    }
    gs_end();
}

static void draw_menu(void)
{
    gs_fill(MENU_X, MENU_Y, MENU_W, MENU_H, PANEL_EDGE);
    gs_fill(MENU_X + 2, MENU_Y + 2, MENU_W - 4, MENU_H - 4, PANEL);
    gs_text(MENU_X + 14, MENU_Y + 9, gs_tr("Solitaire", "Solitario"), GS_FONT_BIG, HUD_TEXT, PANEL);
    for (int i = 0; i < MENU_ITEMS; i++) {
        draw_menu_item(i);
    }
    char text[40];
    int y = MENU_Y + 40 + MENU_ITEMS * MENU_ROW;
    char *at = put_number(put_text(text, gs_tr("Wins ", "Vittorie ")), S.wins, 1);
    put_number(put_text(at, gs_tr(" of ", " su ")), S.played, 1);
    gs_text(MENU_X + 14, y, text, GS_FONT_SMALL, HUD_DIM, PANEL);
    if (S.best_ms > 0) {
        put_time(put_text(text, gs_tr("Best ", "Record ")), S.best_ms);
        gs_text(MENU_X + 14, y + 18, text, GS_FONT_SMALL, HUD_DIM, PANEL);
    }
}

static void draw_win_pips(void)
{
    int x0 = WIN_X + 40;
    int y0 = WIN_Y + 50;
    S.buf = gs_buffer();
    S.bx = x0;
    S.by = y0;
    S.bw = WIN_W - 80;
    S.bh = 24;
    clip_to(S.bx, S.by, S.bw, S.bh);
    px_fill(S.bx, S.by, S.bw, S.bh, PANEL);
    uint32_t t = gs_frame() - S.won_frame;
    static const int8_t HOP[16] = {0, 2, 4, 6, 7, 8, 8, 8, 7, 6, 4, 2, 0, 0, 0, 0};
    for (int s = 0; s < 4; s++) {
        int hop = HOP[(t / 2u + (uint32_t)s * 3u) % 16u];
        px_bits(&ART_PIP[s * 11], 2, 11, 11, x0 + 10 + s * 28, y0 + 10 - hop, s < 2 ? INK_RED : PAPER, false);
    }
    gs_blit(S.bx, S.by, S.bw, S.bh, gs_buffer());
}

static void draw_win(void)
{
    char text[48];
    gs_fill(WIN_X, WIN_Y, WIN_W, WIN_H, HUD_GOLD);
    gs_fill(WIN_X + 2, WIN_Y + 2, WIN_W - 4, WIN_H - 4, PANEL);
    gs_text_center(WIN_Y + 12, gs_tr("You win!", "Hai vinto!"), GS_FONT_BIG_2X, HUD_GOLD, PANEL);
    draw_win_pips();
    char *at = put_number(put_text(text, gs_tr("Moves ", "Mosse ")), S.game.moves, 1);
    put_time(put_text(at, gs_tr("   Time ", "   Tempo ")), S.elapsed_ms);
    gs_text_center(WIN_Y + 78, text, GS_FONT_SMALL, HUD_TEXT, PANEL);
    const char *wins = S.record ? gs_tr("New best!  Wins ", "Nuovo record!  Vittorie ")
                                : gs_tr("Wins ", "Vittorie ");
    put_number(put_text(text, wins), S.wins, 1);
    gs_text_center(WIN_Y + 94, text, GS_FONT_SMALL, S.record ? HUD_GOLD : HUD_DIM, PANEL);
    gs_text_center(WIN_Y + 112, gs_tr("OK: new game", "OK: nuova partita"), GS_FONT_SMALL, HUD_DIM, PANEL);
}

static void redraw(void)
{
    S.dirty_count = 0;
    draw_hud();
    paint((Rect){0, HUD_H, GS_W, GS_H - HUD_H});
    if (S.menu) {
        draw_menu();
    } else if (S.won) {
        draw_win();
    }
}

static void add_flight(int pile, int first, int count, int sx, int sy, int gx, int gy, int frames, int delay)
{
    if (S.flight_count == FLIGHTS || count <= 0) {
        return;
    }
    Flight *f = &S.flights[S.flight_count++];
    *f = (Flight){(uint8_t)pile, (uint8_t)first, (uint8_t)count, (uint8_t)delay, 0, (uint8_t)frames,
                  (int16_t)sx, (int16_t)sy, (int16_t)gx, (int16_t)gy, {0, 0, 0, 0}};
    f->drawn = flight_rect(f);
}

static void remove_flight(int k)
{
    mark(S.flights[k].drawn);
    mark(rect_pile(S.flights[k].pile));
    S.flight_count--;
    for (int i = k; i < S.flight_count; i++) {
        S.flights[i] = S.flights[i + 1];
    }
}

static void finish_flights(void)
{
    while (S.flight_count > 0) {
        remove_flight(S.flight_count - 1);
    }
}

static void step_flights(void)
{
    for (int k = 0; k < S.flight_count; k++) {
        Flight *f = &S.flights[k];
        if (f->delay > 0) {
            f->delay--;
            continue;
        }
        f->frame++;
        if (f->frame >= f->frames) {
            remove_flight(k);
            k--;
            continue;
        }
        mark(f->drawn);
        f->drawn = flight_rect(f);
        mark(f->drawn);
    }
}

static int stack_gap(int pile)
{
    return k_is_tableau(pile) ? GAP_UP : 0;
}

static bool is_stop(int pile)
{
    const KBoard *b = board();
    if (S.holding) {
        return pile == S.src || is_target(pile);
    }
    if (pile == K_STOCK) {
        return b->n[K_STOCK] + b->n[K_WASTE] > 0;
    }
    return b->n[pile] > 0;
}

static int max_depth(int pile)
{
    return !S.holding && k_is_tableau(pile) ? max_i(0, k_run(board(), pile) - 1) : 0;
}

static void settle_cursor(void)
{
    for (int i = 0; i < K_PILES && !is_stop(S.cursor_pile); i++) {
        S.cursor_pile = (uint8_t)((S.cursor_pile + 1) % K_PILES);
    }
    S.cursor_depth = (uint8_t)min_i(S.cursor_depth, max_depth(S.cursor_pile));
}

static void step_cursor(int direction)
{
    int pile = S.cursor_pile;
    if (direction > 0 && S.cursor_depth < max_depth(pile)) {
        S.cursor_depth++;
        return;
    }
    if (direction < 0 && S.cursor_depth > 0) {
        S.cursor_depth--;
        return;
    }
    for (int i = 1; i <= K_PILES; i++) {
        int next = (pile + direction * i + K_PILES * 2) % K_PILES;
        if (is_stop(next)) {
            S.cursor_pile = (uint8_t)next;
            S.cursor_depth = 0;
            return;
        }
    }
}

static void after_move(void)
{
    settle_cursor();
    mark_view();
    if (!S.autoplay && !k_won(board()) && k_auto_finishes(&S.game)) {
        S.autoplay = true;
        mark_view();
        show_toast(gs_tr("Auto finish", "Finale automatico"));
    }
}

static void do_move(int from, int count, int to, bool from_hand, int frames)
{
    int sx;
    int sy;
    int gy = stack_gap(from);
    if (from_hand) {
        hand_xy(&sx, &sy);
        gy = GAP_UP;
    } else {
        pile_xy(from, board()->n[from] - count, &sx, &sy);
    }
    touch(from, to);
    S.holding = false;
    if (from_hand) {
        mark(rect_pile(from));
    }
    if (!k_move(&S.game, from, count, to, NULL)) {
        return;
    }
    add_flight(to, board()->n[to] - count, count, sx, sy, 0, gy, frames, 0);
    touch(from, to);
    if (k_is_foundation(to)) {
        blip((uint16_t)(600 + board()->n[to] * 40), 70, GS_WAVE_TRIANGLE, 60, 60);
    } else {
        blip(420, 50, GS_WAVE_TRIANGLE, -20, 55);
    }
    if (from_hand) {
        S.cursor_pile = (uint8_t)from;
        S.cursor_depth = 0;
    }
    after_move();
}

static void do_draw(int frames)
{
    touch(K_STOCK, K_WASTE);
    KMove move;
    if (!k_draw(&S.game, &move)) {
        blip(150, 80, GS_WAVE_SQUARE, 0, 40);
        return;
    }
    if ((move.flags & KM_DRAW) != 0) {
        add_flight(K_WASTE, board()->n[K_WASTE] - move.count, move.count, col_x(0), TOP_Y, 0, 0, frames, 0);
        blip(2400, 25, GS_WAVE_NOISE, 0, 30);
    } else {
        add_flight(K_STOCK, 0, move.count, col_x(1), TOP_Y, 0, 0, frames, 0);
        blip(300, 90, GS_WAVE_TRIANGLE, 80, 45);
    }
    touch(K_STOCK, K_WASTE);
    after_move();
}

static void undo(void)
{
    if (S.holding) {
        mark_view();
        mark(rect_pile(S.src));
        S.holding = false;
        S.cursor_pile = S.src;
        S.cursor_depth = 0;
        settle_cursor();
        mark_view();
        blip(300, 40, GS_WAVE_TRIANGLE, -30, 40);
        return;
    }
    const KBoard *b = board();
    if (S.game.history_len == 0) {
        show_toast(gs_tr("Nothing to undo", "Niente da annullare"));
        blip(150, 80, GS_WAVE_SQUARE, 0, 40);
        return;
    }
    KMove move = S.game.history[S.game.history_len - 1];
    int sx;
    int sy;
    pile_xy(move.to, b->n[move.to] - move.count, &sx, &sy);
    int gy = stack_gap(move.to);
    if ((move.flags & KM_DRAW) != 0) {
        pile_xy(K_WASTE, b->n[K_WASTE] - 1, &sx, &sy);
    }
    touch(move.from, move.to);
    S.autoplay = false;
    k_undo(&S.game, NULL);
    add_flight(move.from, b->n[move.from] - move.count, move.count, sx, sy, 0, gy, MOVE_FRAMES, 0);
    touch(move.from, move.to);
    S.cursor_pile = move.from;
    S.cursor_depth = 0;
    settle_cursor();
    mark_view();
    blip(330, 60, GS_WAVE_TRIANGLE, -60, 45);
}

static int best_target(void)
{
    int f = K_FOUND + k_suit(board()->c[S.src][board()->n[S.src] - S.count]);
    if (is_target(f)) {
        return f;
    }
    for (int i = 1; i <= K_PILES; i++) {
        int p = (S.src + i) % K_PILES;
        if (is_target(p)) {
            return p;
        }
    }
    return -1;
}

static void press_ok(void)
{
    if (S.holding) {
        if (S.cursor_pile == S.src) {
            undo();
        } else {
            do_move(S.src, S.count, S.cursor_pile, true, MOVE_FRAMES);
        }
        return;
    }
    int pile = S.cursor_pile;
    if (pile == K_STOCK) {
        do_draw(MOVE_FRAMES);
        return;
    }
    int count = k_is_tableau(pile) ? S.cursor_depth + 1 : 1;
    if (board()->n[pile] < count) {
        return;
    }
    mark_view();
    S.holding = true;
    S.src = (uint8_t)pile;
    S.count = (uint8_t)count;
    int target = best_target();
    if (target < 0) {
        S.holding = false;
        mark_view();
        show_toast(gs_tr("No moves", "Nessuna mossa"));
        blip(150, 80, GS_WAVE_SQUARE, 0, 40);
        return;
    }
    mark(rect_pile(pile));
    S.cursor_pile = (uint8_t)target;
    S.cursor_depth = 0;
    mark_view();
    blip(660, 40, GS_WAVE_TRIANGLE, 30, 50);
}

static void press_home(void)
{
    if (S.holding) {
        int f = K_FOUND + k_suit(board()->c[S.src][board()->n[S.src] - S.count]);
        if (is_target(f)) {
            do_move(S.src, S.count, f, true, MOVE_FRAMES);
        } else {
            blip(150, 80, GS_WAVE_SQUARE, 0, 40);
        }
        return;
    }
    int from = S.cursor_pile;
    if (S.cursor_depth != 0 || k_foundation_for(board(), from) < 0) {
        if (!k_next_home(board(), &from)) {
            show_toast(gs_tr("Nothing to send", "Niente da mandare"));
            blip(150, 80, GS_WAVE_SQUARE, 0, 40);
            return;
        }
    }
    do_move(from, 1, k_foundation_for(board(), from), false, MOVE_FRAMES);
}

static void write_save(void)
{
    Save *v = &save_file;
    *v = (Save){0};
    v->magic = SAVE_MAGIC;
    v->version = SAVE_VERSION;
    v->size = (uint16_t)sizeof(Save);
    v->wins = S.wins;
    v->played = S.played;
    v->best_ms = S.best_ms;
    v->best_moves = S.best_moves;
    v->elapsed_ms = S.elapsed_ms;
    v->draw_pref = S.draw_pref;
    v->sound = S.sound ? 1 : 0;
    v->in_game = S.won ? 0 : 1;
    v->game = S.game;
    uint32_t hash = 2166136261u;
    const uint8_t *bytes = (const uint8_t *)v;
    for (size_t i = 0; i < offsetof(Save, check); i++) {
        hash = (hash ^ bytes[i]) * 16777619u;
    }
    v->check = hash;
    gs_write("save.bin", v, sizeof(Save));
}

static bool read_save(void)
{
    Save *v = &save_file;
    if (!gs_read("save.bin", 0, v, sizeof(Save)) || v->magic != SAVE_MAGIC || v->version != SAVE_VERSION ||
        v->size != sizeof(Save)) {
        return false;
    }
    uint32_t hash = 2166136261u;
    const uint8_t *bytes = (const uint8_t *)v;
    for (size_t i = 0; i < offsetof(Save, check); i++) {
        hash = (hash ^ bytes[i]) * 16777619u;
    }
    return hash == v->check;
}

static void new_game(bool animate)
{
    k_deal(&S.game, S.draw_pref, gs_rand() | 1u);
    S.have_game = true;
    S.played++;
    S.elapsed_ms = 0;
    S.won = false;
    S.record = false;
    S.autoplay = false;
    S.holding = false;
    S.toast = NULL;
    S.flight_count = 0;
    S.cursor_pile = K_STOCK;
    S.cursor_depth = 0;
    if (animate) {
        int k = 0;
        for (int row = 0; row < 7; row++) {
            for (int col = row; col < 7; col++) {
                add_flight(K_TAB + col, row, 1, col_x(0), TOP_Y, 0, 0, DEAL_FRAMES, k++);
            }
        }
    }
    gs_redraw();
}

static void win(void)
{
    S.won = true;
    S.autoplay = false;
    S.wins++;
    S.record = S.best_ms == 0 || S.elapsed_ms < S.best_ms;
    if (S.record) {
        S.best_ms = S.elapsed_ms;
        S.best_moves = S.game.moves;
    }
    S.won_frame = gs_frame();
    S.toast = NULL;
    write_save();
    flush();
    draw_hud();
    draw_win();
    static const uint16_t NOTES[4] = {523, 659, 784, 1047};
    for (int i = 0; i < 4; i++) {
        blip(NOTES[i], (uint16_t)(90 + i * 60), GS_WAVE_TRIANGLE, 0, 50);
    }
}

static void start(void)
{
    S = (Soli){0};
    S.draw_pref = 1;
    S.sound = true;
    if (read_save()) {
        S.wins = save_file.wins;
        S.played = save_file.played;
        S.best_ms = save_file.best_ms;
        S.best_moves = save_file.best_moves;
        S.draw_pref = save_file.draw_pref == 3 ? 3 : 1;
        S.sound = save_file.sound != 0;
        if (save_file.in_game != 0 && k_valid(&save_file.game) && !k_won(&save_file.game.b)) {
            S.game = save_file.game;
            S.elapsed_ms = save_file.elapsed_ms;
            S.have_game = true;
        }
    }
    gs_sound_enable(S.sound);
    if (!S.have_game) {
        new_game(true);
    }
    settle_cursor();
    S.last_ms = gs_ms();
}

static void leave(void)
{
    write_save();
}

static bool power(void)
{
    if (S.menu) {
        return true;
    }
    S.want_menu = true;
    return false;
}

static void open_menu(void)
{
    finish_flights();
    flush();
    S.menu = true;
    S.menu_sel = 0;
    draw_menu();
}

static void close_menu(void)
{
    S.menu = false;
    mark((Rect){MENU_X, MENU_Y, MENU_W, MENU_H});
    flush();
}

static void menu_frame(const GsInput *input)
{
    if (input->wheel != 0) {
        int sel = max_i(0, min_i(MENU_ITEMS - 1, S.menu_sel + input->wheel));
        if (sel != S.menu_sel) {
            int old = S.menu_sel;
            S.menu_sel = (uint8_t)sel;
            draw_menu_item(old);
            draw_menu_item(sel);
            blip(1800, 6, GS_WAVE_SQUARE, 0, 12);
        }
    }
    if ((input->pressed & GS_BTN_DOWN) != 0) {
        close_menu();
        return;
    }
    if ((input->pressed & GS_BTN_OK) == 0) {
        return;
    }
    switch (S.menu_sel) {
    case 0:
        close_menu();
        break;
    case 1:
        S.menu = false;
        new_game(true);
        break;
    case 2:
        S.draw_pref = S.draw_pref == 3 ? 1 : 3;
        if (S.game.history_len == 0 && S.game.moves == 0) {
            S.game.draw = S.draw_pref;
            draw_hud();
        }
        draw_menu_item(2);
        break;
    case 3:
        close_menu();
        undo();
        break;
    case 4:
        S.sound = !S.sound;
        gs_sound_enable(S.sound);
        draw_menu_item(4);
        break;
    default:
        write_save();
        gs_quit();
        break;
    }
}

static void play_frame(const GsInput *input)
{
    bool acted = input->wheel != 0 || (input->pressed & (GS_BTN_OK | GS_BTN_UP | GS_BTN_DOWN)) != 0;
    if (acted && !S.autoplay) {
        finish_flights();
    }
    step_flights();
    if (S.autoplay) {
        if (S.flight_count == 0) {
            int from;
            if (k_next_home(board(), &from)) {
                do_move(from, 1, k_foundation_for(board(), from), false, AUTO_FRAMES);
            } else if (board()->n[K_STOCK] + board()->n[K_WASTE] > 0) {
                do_draw(AUTO_FRAMES);
            } else {
                S.autoplay = false;
                S.toast = NULL;
                mark_view();
            }
        }
    } else if (acted) {
        int steps = input->wheel > 4 ? 4 : input->wheel < -4 ? -4 : input->wheel;
        if (steps != 0) {
            mark_view();
            for (int i = 0; i < (steps > 0 ? steps : -steps); i++) {
                step_cursor(steps > 0 ? 1 : -1);
            }
            mark_view();
            blip(1800, 6, GS_WAVE_SQUARE, 0, 12);
        }
        if ((input->pressed & GS_BTN_OK) != 0) {
            press_ok();
        } else if ((input->pressed & GS_BTN_UP) != 0) {
            press_home();
        } else if ((input->pressed & GS_BTN_DOWN) != 0) {
            undo();
        }
    }
    if (k_won(board()) && S.flight_count == 0) {
        win();
    }
}

static void frame(const GsInput *input)
{
    uint32_t now = gs_ms();
    uint32_t delta = now - S.last_ms;
    S.last_ms = now;
    if (S.want_menu) {
        S.want_menu = false;
        if (!S.menu) {
            open_menu();
            return;
        }
    }
    if (S.menu) {
        menu_frame(input);
        return;
    }
    if (S.won) {
        draw_win_pips();
        if ((input->pressed & GS_BTN_OK) != 0) {
            new_game(true);
        }
        return;
    }
    if (S.game.moves > 0 || S.game.history_len > 0) {
        S.elapsed_ms += delta;
    }
    play_frame(input);
    if (S.toast != NULL && gs_frame() >= S.toast_until && !S.autoplay) {
        S.toast = NULL;
        draw_hud();
    }
    if (!S.won && (S.elapsed_ms / 1000u != S.shown_seconds || S.game.moves != S.shown_moves)) {
        draw_hud();
    }
    flush();
}

const GsGame soli_game = {.fps = 30,
                          .background = FELT,
                          .start = start,
                          .frame = frame,
                          .redraw = redraw,
                          .leave = leave,
                          .power = power};

const KGame *soli_state(void)
{
    return &S.game;
}

void soli_cursor(int *pile, int *depth, bool *holding)
{
    *pile = S.cursor_pile;
    *depth = S.cursor_depth;
    *holding = S.holding;
}

bool soli_won(void)
{
    return S.won;
}

bool soli_autoplay(void)
{
    return S.autoplay;
}

uint32_t soli_wins(void)
{
    return S.wins;
}

void soli_set_game(const KGame *game)
{
    S.game = *game;
    S.holding = false;
    S.autoplay = false;
    S.flight_count = 0;
    settle_cursor();
    gs_redraw();
}

/* Note Runner: a vinyl record with headphones collects notes in circuit-board
 * mazes while four noise blobs hunt it. Data: make_data.py -> maze_data.h. */
#include <stddef.h>

#include "maze.h"
#include "maze_data.h"

enum {
    COLS = MAZE_COLS,
    ROWS = MAZE_ROWS,
    TILES = COLS * ROWS,
    MX = MAZE_X,
    MY = MAZE_Y,
    MW = COLS * 8,
    MH = ROWS * 8,
    HUD_H = 20,
    ENEMIES = MAZE_ENEMIES,
    LIVES = 3,
    MAX_LIVES = 5,
    EXTRA_LIFE = 10000,
    READY_FRAMES = 75,
    CATCH_FRAMES = 18,
    DASH_FRAMES = 24,
    DASH_CHARGE = 150,
    BONUS_FRAMES = 300,
    TRAIL_FRESH = 150,
    DIRTY_MAX = 32,
    MUTE_SPOTS = 8,
    SAVE_MAGIC = 0x31525A4D, /* "MZR1" */
    SLOT_BONUS = 0,
    SLOT_HERO = 5,
    SLOTS = 6,
    TILESET_SPRITES = SPR_NEON_WALL_0 - SPR_CIRCUIT_WALL_0
};

enum { T_FLOOR, T_NOTE, T_MUTE, T_WALL, T_DOOR, T_PEN, T_TUNNEL };
enum { UP, RIGHT, DOWN, LEFT };
enum { M_TITLE, M_READY, M_PLAY, M_CATCH, M_DYING, M_CLEAR, M_OVER };
enum { E_PEN, E_LEAVE, E_ROAM, E_RETREAT, E_ENTER };
enum { SCREECH, HUM, HISS, CRACKLE };

typedef struct Save {
    uint32_t magic;
    uint32_t best;
    uint8_t best_track;
    uint8_t sound;
    uint8_t spare[2];
} Save;

typedef struct Hero {
    int x, y, dir, sub;
    int queued;
    bool moving;
    int anim;
    int dash;
    int charge;
} Hero;

typedef struct Enemy {
    int x, y, dir, sub;
    int state;
    int release;
    int waypoint;
    bool muted;
    bool charging;
} Enemy;

typedef struct Rect {
    int x, y, w, h;
} Rect;

typedef struct Drawn {
    int x, y, id;
} Drawn;

typedef struct Popup {
    Rect rect;
    int timer;
    char text[8];
} Popup;

typedef struct Game {
    int mode;
    int timer;
    int level;
    int lives;
    uint32_t score;
    uint32_t best;
    uint32_t next_extra;
    int best_track;
    bool save_dirty;
    int notes_left;
    int notes_total;
    int clock;
    int frames;
    int mute_frames;
    int mute_total;
    int combo;
    int bonus_timer;
    int bonuses;
    int melody;
    int tileset;
    int door_col, door_row;
    int bonus_col, bonus_row;
    int hero_col, hero_row;
    int mute_count;
    int mute_spot[MUTE_SPOTS];
    bool mute_blink;
    Hero hero;
    Enemy enemy[ENEMIES];
    Drawn drawn[SLOTS];
    Popup popup;
    Rect dirty[DIRTY_MAX];
    int dirty_count;
    uint32_t hud_sig;
} Game;

static const int DX[4] = {0, 1, 0, -1};
static const int DY[4] = {-1, 0, 1, 0};
static const int PEN_SLOT[ENEMIES] = {-18, 18, -6, 6};
static const int RELEASE[ENEMIES] = {20, 110, 230, 350};
static const int WAYPOINT[4][2] = {{1, 1}, {27, 1}, {27, 35}, {1, 35}};
static const uint16_t MELODY[12] = {523, 659, 784, 880, 784, 659, 587, 698, 880, 1047, 880, 698};
static const int BONUS_SPRITE[5] = {SPR_BONUS_CASSETTE, SPR_BONUS_MIC, SPR_BONUS_CD, SPR_BONUS_METRONOME,
                                    SPR_BONUS_PHONES};
static const uint16_t BONUS_POINTS[5] = {300, 500, 800, 1200, 2000};
static const GsColor HUD_GRADIENT[HUD_H] = {
    GS_RGB(88, 92, 107), GS_RGB(63, 67, 80), GS_RGB(63, 67, 80), GS_RGB(59, 63, 75), GS_RGB(54, 57, 69),
    GS_RGB(54, 57, 69),  GS_RGB(49, 52, 63), GS_RGB(45, 48, 59), GS_RGB(42, 44, 54), GS_RGB(38, 41, 50),
    GS_RGB(23, 24, 31),  GS_RGB(22, 23, 30), GS_RGB(22, 23, 30), GS_RGB(20, 21, 28), GS_RGB(19, 20, 26),
    GS_RGB(19, 20, 26),  GS_RGB(17, 18, 24), GS_RGB(17, 18, 24), GS_RGB(15, 16, 21), GS_RGB(8, 8, 12)};
static const char *const ENEMY_NAMES[ENEMIES] = {"Screech", "Hum", "Hiss", "Crackle"};
static const char *const ENEMY_ROLES[ENEMIES] = {"follows your trail", "patrols, charges on sight",
                                                 "cuts you off ahead", "fast and erratic"};
static const char *const ENEMY_NAMES_IT[ENEMIES] = {"Stridio", "Ronzio", "Sibilo", "Crepitio"};
static const char *const ENEMY_ROLES_IT[ENEMIES] = {"segue la tua scia", "pattuglia, carica a vista",
                                                    "ti taglia la strada", "veloce e imprevedibile"};
static const char *const MAZE_NAMES_IT[MAZE_COUNT] = {"Scheda madre",      "Vicolo al neon",  "Pannello patch",
                                                      "Equalizzatore",     "Giradischi",      "Banco di mixaggio",
                                                      "Laboratorio synth", "Palco principale"};

static const GsColor BACKGROUND = GS_RGB(10, 10, 22);
static const GsColor INK = GS_RGB(255, 255, 255);
static const GsColor DIM = GS_RGB(150, 160, 190);
static const GsColor GOLD = GS_RGB(255, 210, 90);
static const GsColor PINK = GS_RGB(255, 95, 200);
static const GsColor CYAN = GS_RGB(90, 220, 255);
static const GsColor PANEL = GS_RGB(16, 14, 34);

static Game g;
static uint8_t map[TILES];
static uint8_t look[TILES];
static uint16_t trail[TILES];
static uint16_t home[TILES];
static uint16_t path[TILES];
static uint16_t bfs_queue[TILES];

/* The compose target: gs_buffer() viewed as a w x h box at x, y. */
static GsColor *g_buf;
static Rect g_box;

/* ------------------------------------------------------------ helpers */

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

static int wrap(int value, int size)
{
    value %= size;
    return value < 0 ? value + size : value;
}

static int wrapped_gap(int a, int b, int size)
{
    int d = abs_int(a - b) % size;
    return d > size / 2 ? size - d : d;
}

static int tile_index(int col, int row)
{
    return wrap(row, ROWS) * COLS + wrap(col, COLS);
}

static int tile_at(int col, int row)
{
    return map[tile_index(col, row)];
}

static bool walkable(int tile)
{
    return tile <= T_MUTE || tile == T_TUNNEL;
}

static bool at_centre(int x, int y)
{
    return (x & 7) == 4 && (y & 7) == 4;
}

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

/* ------------------------------------------------------------ sound */

static void sound_note(void)
{
    gs_blip(MELODY[g.melody], 45, GS_WAVE_TRIANGLE, 0, 30);
    g.melody = (g.melody + 1) % 12;
}

/* ------------------------------------------------------------ drawing */

static void put_art(int id, int x, int y, int scale)
{
    const ArtSprite *s = &ART_SPRITES[id];
    int x0 = max_int(x, g_box.x);
    int y0 = max_int(y, g_box.y);
    int x1 = min_int(x + s->w * scale, g_box.x + g_box.w);
    int y1 = min_int(y + s->h * scale, g_box.y + g_box.h);
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    const uint8_t *pixels = &ART_PIXELS[s->pixels];
    const uint16_t *palette = &ART_PALETTE[s->palette];
    int stride = (s->w + 1) / 2;
    for (int py = y0; py < y1; py++) {
        const uint8_t *row = pixels + ((py - y) / scale) * stride;
        GsColor *out = g_buf + (py - g_box.y) * g_box.w + (x0 - g_box.x);
        for (int px = x0; px < x1; px++, out++) {
            int sx = scale == 1 ? px - x : (px - x) / scale;
            int value = (sx & 1) != 0 ? row[sx >> 1] & 15 : row[sx >> 1] >> 4;
            if (value != 0) {
                *out = palette[value - 1];
            }
        }
    }
}

/* Opens a box on the screen to compose into; false if it does not fit. */
static bool open_box(int x, int y, int w, int h, int32_t bg)
{
    if (!gs_begin(x, y, w, h, bg)) {
        return false;
    }
    g_buf = gs_buffer();
    g_box = (Rect){x, y, w, h};
    return true;
}

static void art_on_screen(int id, int x, int y, int scale, GsColor bg)
{
    const ArtSprite *s = &ART_SPRITES[id];
    if (open_box(x, y, s->w * scale, s->h * scale, bg)) {
        put_art(id, x, y, scale);
        gs_end();
    }
}

static Rect panel_rect(void)
{
    int h = g.mode == M_OVER ? 64 : 44;
    int y = MY + (g.door_row + 2) * 8 - h / 2;
    return (Rect){44, y, 152, h};
}

static bool overlaps(Rect a, Rect b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static void text_centered_in(Rect r, int y, const char *text, int font, GsColor color)
{
    gs_text(r.x + (r.w - gs_text_width(text, font)) / 2, y, text, font, color, GS_NONE);
}

static void draw_overlays(void)
{
    if (g.mode == M_READY || g.mode == M_OVER) {
        Rect p = panel_rect();
        if (overlaps(p, g_box)) {
            char text[24];
            GsColor edge = g.mode == M_OVER ? PINK : CYAN;
            gs_fill(p.x, p.y, p.w, p.h, edge);
            gs_fill(p.x + 2, p.y + 2, p.w - 4, p.h - 4, PANEL);
            if (g.mode == M_READY) {
                write_number(text, gs_tr("TRACK ", "TRACCIA "), (uint32_t)g.level);
                text_centered_in(p, p.y + 4, text, GS_FONT_BIG, GOLD);
                int maze = (g.level - 1) % MAZE_COUNT;
                text_centered_in(p, p.y + 24, gs_tr(MAZES[maze].name, MAZE_NAMES_IT[maze]), GS_FONT_SMALL, DIM);
            } else {
                text_centered_in(p, p.y + 4, gs_tr("GAME OVER", "FINE PARTITA"), GS_FONT_BIG, PINK);
                write_number(text, gs_tr("Score ", "Punti "), g.score);
                text_centered_in(p, p.y + 25, text, GS_FONT_SMALL, INK);
                text_centered_in(p, p.y + 43, gs_tr("OK: title", "OK: titolo"), GS_FONT_SMALL, DIM);
            }
        }
    }
    if (g.popup.timer > 0 && overlaps(g.popup.rect, g_box)) {
        gs_text(g.popup.rect.x, g.popup.rect.y, g.popup.text, GS_FONT_SMALL, GOLD, GS_NONE);
    }
}

static void draw_slot(const Drawn *d)
{
    if (d->id < 0) {
        return;
    }
    int w = ART_SPRITES[d->id].w;
    int h = ART_SPRITES[d->id].h;
    int sx = MX + d->x - w / 2;
    int sy = MY + d->y - h / 2;
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            int x = sx + ox * MW;
            int y = sy + oy * MH;
            if (x + w > MX && x < MX + MW && y + h > MY && y < MY + MH) {
                put_art(d->id, x, y, 1);
            }
        }
    }
}

/* Paints a rectangle of the maze (screen coordinates) from the drawn state. */
static void render(int x, int y, int w, int h)
{
    int left = max_int(x, MX);
    int top = max_int(y, MY);
    int right = min_int(x + w, MX + MW);
    int bottom = min_int(y + h, MY + MH);
    if (left >= right || top >= bottom) {
        return;
    }
    w = right - left;
    h = bottom - top;
    if (w * h > GS_BOX_PIXELS) {
        int rows = GS_BOX_PIXELS / w;
        for (int row = top; row < bottom; row += rows) {
            render(left, row, w, min_int(rows, bottom - row));
        }
        return;
    }
    if (!open_box(left, top, w, h, GS_NONE)) {
        return;
    }
    int c0 = (left - MX) >> 3;
    int c1 = (right - 1 - MX) >> 3;
    int r0 = (top - MY) >> 3;
    int r1 = (bottom - 1 - MY) >> 3;
    for (int r = r0; r <= r1; r++) {
        for (int c = c0; c <= c1; c++) {
            put_art(look[r * COLS + c], MX + c * 8, MY + r * 8, 1);
        }
    }
    for (int r = max_int(r0 - 1, 0); r <= min_int(r1 + 1, ROWS - 1); r++) {
        for (int c = max_int(c0 - 1, 0); c <= min_int(c1 + 1, COLS - 1); c++) {
            int t = map[r * COLS + c];
            if (t == T_NOTE) {
                put_art(SPR_NOTE, MX + c * 8, MY + r * 8, 1);
            } else if (t == T_MUTE) {
                put_art(g.mute_blink ? SPR_MUTE_1 : SPR_MUTE_0, MX + c * 8 - 2, MY + r * 8 - 2, 1);
            }
        }
    }
    for (int s = 0; s < SLOTS; s++) {
        draw_slot(&g.drawn[s]);
    }
    draw_overlays();
    gs_end();
}

static void render_maze(void)
{
    render(MX, MY, MW, MH);
}

static void add_dirty(int x, int y, int w, int h)
{
    int left = max_int(x, MX);
    int top = max_int(y, MY);
    int right = min_int(x + w, MX + MW);
    int bottom = min_int(y + h, MY + MH);
    if (left >= right || top >= bottom) {
        return;
    }
    Rect r = {left, top, right - left, bottom - top};
    for (int i = 0; i < g.dirty_count; i++) {
        Rect *d = &g.dirty[i];
        int ux = min_int(d->x, r.x);
        int uy = min_int(d->y, r.y);
        int uw = max_int(d->x + d->w, r.x + r.w) - ux;
        int uh = max_int(d->y + d->h, r.y + r.h) - uy;
        if (uw * uh <= d->w * d->h + r.w * r.h + 64 && uw * uh <= GS_BOX_PIXELS) {
            *d = (Rect){ux, uy, uw, uh};
            return;
        }
    }
    if (g.dirty_count == DIRTY_MAX) {
        for (int i = 0; i < g.dirty_count; i++) {
            render(g.dirty[i].x, g.dirty[i].y, g.dirty[i].w, g.dirty[i].h);
        }
        g.dirty_count = 0;
    }
    g.dirty[g.dirty_count++] = r;
}

static void add_dirty_rect(Rect r)
{
    add_dirty(r.x, r.y, r.w, r.h);
}

/* Marks a sprite area dirty, with its copies across the wrapped edges. */
static void dirty_sprite(int x, int y, int id)
{
    int w = ART_SPRITES[id].w;
    int h = ART_SPRITES[id].h;
    int sx = MX + x - w / 2;
    int sy = MY + y - h / 2;
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            add_dirty(sx + ox * MW, sy + oy * MH, w, h);
        }
    }
}

static void flush(void)
{
    for (int i = 0; i < g.dirty_count; i++) {
        render(g.dirty[i].x, g.dirty[i].y, g.dirty[i].w, g.dirty[i].h);
    }
    g.dirty_count = 0;
}

static void set_slot(int slot, int x, int y, int id)
{
    Drawn *d = &g.drawn[slot];
    if (d->id == id && d->x == x && d->y == y) {
        return;
    }
    if (d->id >= 0) {
        dirty_sprite(d->x, d->y, d->id);
    }
    *d = (Drawn){x, y, id};
    if (id >= 0) {
        dirty_sprite(x, y, id);
    }
}

static int hero_sprite(void)
{
    const Hero *h = &g.hero;
    if (g.mode == M_DYING && g.timer >= 20) {
        int step = (g.timer - 20) / 6;
        return step < 6 ? SPR_HERO_DEATH_0 + step : -1;
    }
    int frame = h->moving ? (h->anim / 3) % 3 : 0;
    return SPR_HERO_RIGHT_0 + ((h->dir + 3) & 3) * 3 + frame;
}

static int enemy_sprite(int i)
{
    const Enemy *e = &g.enemy[i];
    int art_dir = (e->dir + 3) & 3;
    int frame = (g.frames / 6) & 1;
    if (e->state == E_RETREAT || e->state == E_ENTER) {
        return SPR_RETREAT_RIGHT + art_dir;
    }
    if (e->muted) {
        bool flash = g.mute_frames < 60 && ((g.frames / 6) & 1) != 0;
        return (flash ? SPR_MUTED_FLASH_0 : SPR_MUTED_0) + frame;
    }
    return SPR_SCREECH_RIGHT_0 + i * 8 + art_dir * 2 + frame;
}

static void sync_slots(void)
{
    bool hide_enemies = g.mode == M_CLEAR || g.mode == M_OVER || (g.mode == M_DYING && g.timer >= 20);
    set_slot(SLOT_BONUS, g.bonus_col * 8 + 4, g.bonus_row * 8 + 4,
             g.bonus_timer > 0 ? BONUS_SPRITE[(g.level - 1) % 5] : -1);
    for (int i = 0; i < ENEMIES; i++) {
        set_slot(1 + i, g.enemy[i].x, g.enemy[i].y, hide_enemies ? -1 : enemy_sprite(i));
    }
    set_slot(SLOT_HERO, g.hero.x, g.hero.y, g.mode == M_OVER ? -1 : hero_sprite());
}

/* ------------------------------------------------------------ HUD */

static void draw_turn_arrow(int x, int y, int turn)
{
    /* a small bent arrow: up then left or right */
    gs_fill(x + 5, y + 4, 2, 8, GOLD);
    if (turn > 0) {
        gs_fill(x + 5, y + 4, 6, 2, GOLD);
        for (int i = 0; i < 4; i++) {
            gs_fill(x + 10 + i - 3, y + 1 + i, 1, 8 - 2 * i, GOLD);
        }
    } else {
        gs_fill(x + 1, y + 4, 6, 2, GOLD);
        for (int i = 0; i < 4; i++) {
            gs_fill(x + 1 - i + 3, y + 1 + i, 1, 8 - 2 * i, GOLD);
        }
    }
}

static void draw_hud(void)
{
    char text[24];
    for (int half = 0; half < 2; half++) {
        if (!open_box(half * 120, 0, 120, HUD_H, GS_NONE)) {
            continue;
        }
        for (int row = 0; row < HUD_H; row++) {
            gs_fill(0, row, GS_W, 1, HUD_GRADIENT[row]);
        }
        write_number(text, "", g.score);
        gs_text(4, 1, text, GS_FONT_SMALL, INK, GS_NONE);
        write_number(text, gs_tr("HI ", "REC "), g.best);
        gs_text(62, 1, text, GS_FONT_SMALL, DIM, GS_NONE);
        write_number(text, "T", (uint32_t)g.level);
        gs_text(134, 1, text, GS_FONT_SMALL, GOLD, GS_NONE);
        if (g.hero.queued != 0) {
            draw_turn_arrow(156, 2, g.hero.queued);
        }
        for (int i = 0; i < g.lives && i < 4; i++) {
            put_art(SPR_HERO_RIGHT_0, GS_W - 16 - i * 14, 2, 1);
        }
        int charge = g.hero.dash > 0 ? 0 : g.hero.charge;
        gs_fill(4, 17, 40, 2, GS_RGB(40, 40, 50));
        gs_fill(4, 17, charge * 40 / DASH_CHARGE, 2, charge == DASH_CHARGE ? GOLD : GS_RGB(130, 100, 40));
        if (g.mute_frames > 0 && g.mute_total > 0) {
            gs_fill(62, 17, g.mute_frames * 60 / g.mute_total, 2, CYAN);
        }
        gs_end();
    }
}

static uint32_t hud_signature(void)
{
    uint32_t sig = g.score * 2654435761u;
    sig ^= g.best * 40503u;
    sig ^= (uint32_t)(g.lives * 7 + g.level * 131 + (g.hero.queued + 1) * 4099);
    sig ^= (uint32_t)((g.hero.dash > 0 ? 0 : g.hero.charge * 20 / DASH_CHARGE) << 20);
    sig ^= (uint32_t)((g.mute_total > 0 ? g.mute_frames * 30 / g.mute_total : 0) << 25);
    return sig;
}

static void update_hud(void)
{
    uint32_t sig = hud_signature();
    if (sig != g.hud_sig) {
        g.hud_sig = sig;
        draw_hud();
    }
}

/* ------------------------------------------------------------ maze */

static bool look_wall(int c, int r)
{
    if (c < 0 || c >= COLS || r < 0 || r >= ROWS) {
        return true;
    }
    int t = map[r * COLS + c];
    return t == T_WALL || t == T_DOOR;
}

/* Walls are lines through tile centres along the edges of wall areas, so a
 * thick block shows as an outline and its inside as the fill tile. */
static void compute_looks(int tileset)
{
    int base = SPR_CIRCUIT_WALL_0 + tileset * TILESET_SPRITES;
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            int t = map[r * COLS + c];
            int id = base + 17; /* floor */
            if (t == T_DOOR) {
                id = base + 16;
            } else if (t == T_WALL) {
                bool w = look_wall(c - 1, r), e = look_wall(c + 1, r);
                bool n = look_wall(c, r - 1), s = look_wall(c, r + 1);
                bool nw = look_wall(c - 1, r - 1), ne = look_wall(c + 1, r - 1);
                bool sw = look_wall(c - 1, r + 1), se = look_wall(c + 1, r + 1);
                int mask = 0;
                mask |= n && !(w && nw && e && ne) ? 1 : 0;
                mask |= e && !(n && ne && s && se) ? 2 : 0;
                mask |= s && !(w && sw && e && se) ? 4 : 0;
                mask |= w && !(n && nw && s && sw) ? 8 : 0;
                id = base + mask;
                if (mask == 0 && n && s && e && w && nw && ne && sw && se) {
                    id = base + 18; /* fill */
                }
            }
            look[r * COLS + c] = (uint8_t)id;
        }
    }
}

/* Breadth-first distances (in tiles, through corridors and tunnels) from
 * one tile to every other. */
static void distances_from(uint16_t *dist, int col, int row)
{
    for (int i = 0; i < TILES; i++) {
        dist[i] = 0xFFFF;
    }
    int start = tile_index(col, row);
    int head = 0;
    int tail = 0;
    dist[start] = 0;
    bfs_queue[tail++] = (uint16_t)start;
    while (head < tail) {
        int t = bfs_queue[head++];
        int c = t % COLS;
        int r = t / COLS;
        for (int d = 0; d < 4; d++) {
            int n = tile_index(c + DX[d], r + DY[d]);
            if (dist[n] == 0xFFFF && walkable(map[n])) {
                dist[n] = (uint16_t)(dist[t] + 1);
                bfs_queue[tail++] = (uint16_t)n;
            }
        }
    }
}

static void compute_home(void)
{
    distances_from(home, g.door_col, g.door_row - 1);
}

static void load_maze(void)
{
    const MazeLevel *m = &MAZES[(g.level - 1) % MAZE_COUNT];
    g.notes_left = 0;
    g.mute_count = 0;
    for (int i = 0; i < TILES; i++) {
        uint8_t byte = m->tiles[i >> 1];
        uint8_t t = (i & 1) != 0 ? byte & 15 : (uint8_t)(byte >> 4);
        map[i] = t;
        trail[i] = 0;
        if (t == T_NOTE || t == T_MUTE) {
            g.notes_left++;
        }
        if (t == T_MUTE && g.mute_count < MUTE_SPOTS) {
            g.mute_spot[g.mute_count++] = i;
        }
    }
    g.notes_total = g.notes_left;
    g.door_col = m->door_col;
    g.door_row = m->door_row;
    g.bonus_col = m->bonus_col;
    g.bonus_row = m->bonus_row;
    g.hero_col = m->hero_col;
    g.hero_row = m->hero_row;
    g.tileset = m->tileset;
    compute_looks(g.tileset);
    compute_home();
}

/* ------------------------------------------------------------ actors */

static int level_step(void)
{
    return min_int(g.level - 1, 10);
}

static int hero_speed(void)
{
    int speed = 384 + 14 * level_step();
    return g.hero.dash > 0 ? speed * 8 / 5 : speed;
}

static int pen_y(void)
{
    return (g.door_row + 2) * 8;
}

static int exit_y(void)
{
    return (g.door_row - 1) * 8 + 4;
}

static int door_x(void)
{
    return g.door_col * 8 + 4;
}

static int enemy_speed(const Enemy *e, int i)
{
    if (e->state == E_RETREAT || e->state == E_ENTER) {
        return 640;
    }
    if (e->state == E_PEN || e->state == E_LEAVE) {
        return 160;
    }
    int speed = 352 + 18 * level_step();
    if (e->muted) {
        speed = 200;
    } else if (i == CRACKLE) {
        speed = speed * 23 / 20;
    } else if (i == HUM) {
        speed = e->charging ? speed * 6 / 5 : speed * 19 / 20;
    }
    if (tile_at(e->x >> 3, e->y >> 3) == T_TUNNEL) {
        speed /= 2;
    }
    return speed;
}

static void reset_actors(void)
{
    g.hero = (Hero){.x = g.hero_col * 8 + 4,
                    .y = g.hero_row * 8 + 4,
                    .dir = LEFT,
                    .moving = true,
                    .charge = DASH_CHARGE};
    int percent = max_int(40, 100 - 10 * level_step());
    for (int i = 0; i < ENEMIES; i++) {
        g.enemy[i] = (Enemy){.x = door_x() + PEN_SLOT[i],
                             .y = pen_y() + ((i & 1) != 0 ? 2 : -2),
                             .dir = (i & 1) != 0 ? DOWN : UP,
                             .state = E_PEN,
                             .release = RELEASE[i] * percent / 100,
                             .waypoint = i};
    }
    g.clock = 0;
    g.mute_frames = 0;
    g.combo = 0;
    g.bonus_timer = 0;
    g.popup.timer = 0;
}

static bool hero_open(int c, int r, int d)
{
    return walkable(tile_at(c + DX[d], r + DY[d]));
}

static int turned(int dir, int turn)
{
    return (dir + (turn > 0 ? 1 : 3)) & 3;
}

/* At a tile centre: queued turn first, then straight on, then follow a
 * corner by itself; stop when the hero faces a wall at a fork. */
static void hero_decide(void)
{
    Hero *h = &g.hero;
    int c = h->x >> 3;
    int r = h->y >> 3;
    if (h->queued != 0) {
        int nd = turned(h->dir, h->queued);
        if (hero_open(c, r, nd)) {
            h->dir = nd;
            h->queued = 0;
            h->moving = true;
            return;
        }
    }
    if (hero_open(c, r, h->dir)) {
        h->moving = true;
        return;
    }
    bool left = hero_open(c, r, (h->dir + 3) & 3);
    bool right = hero_open(c, r, (h->dir + 1) & 3);
    if (left != right) {
        h->dir = (h->dir + (right ? 1 : 3)) & 3;
        h->moving = true;
        return;
    }
    h->moving = false;
}

static void popup(int x, int y, uint32_t points)
{
    if (g.popup.timer > 0) {
        add_dirty_rect(g.popup.rect);
    }
    write_number(g.popup.text, "", points);
    int w = gs_text_width(g.popup.text, GS_FONT_SMALL);
    int h = gs_text_height(GS_FONT_SMALL);
    int sx = min_int(max_int(MX + x - w / 2, MX), MX + MW - w);
    int sy = min_int(max_int(MY + y - h / 2, MY), MY + MH - h);
    g.popup.rect = (Rect){sx, sy, w, h};
    g.popup.timer = 40;
    add_dirty_rect(g.popup.rect);
}

static void add_score(uint32_t points)
{
    g.score += points;
    if (g.score >= g.next_extra) {
        g.next_extra += EXTRA_LIFE;
        if (g.lives < MAX_LIVES) {
            g.lives++;
            gs_blip(1047, 220, GS_WAVE_TRIANGLE, 30, 60);
        }
    }
    if (g.score > g.best) {
        g.best = g.score;
        g.save_dirty = true;
    }
    if (g.level > g.best_track && g.score > 0) {
        g.best_track = g.level;
    }
}

static void start_mute(void)
{
    g.mute_total = max_int(90, 270 - 25 * level_step());
    g.mute_frames = g.mute_total;
    g.combo = 0;
    for (int i = 0; i < ENEMIES; i++) {
        Enemy *e = &g.enemy[i];
        if (e->state != E_RETREAT && e->state != E_ENTER) {
            e->muted = true;
        }
    }
    gs_blip(220, 320, GS_WAVE_SQUARE, 60, 55);
}

static void hero_arrive(void)
{
    Hero *h = &g.hero;
    int c = h->x >> 3;
    int r = h->y >> 3;
    int t = tile_index(c, r);
    trail[t] = (uint16_t)(g.clock + 1);
    if (map[t] == T_NOTE || map[t] == T_MUTE) {
        bool mute = map[t] == T_MUTE;
        map[t] = T_FLOOR;
        g.notes_left--;
        add_dirty(MX + c * 8 - 2, MY + r * 8 - 2, 12, 12);
        if (mute) {
            add_score(50);
            start_mute();
        } else {
            add_score(10);
            sound_note();
        }
        int eaten = g.notes_total - g.notes_left;
        if ((eaten == 70 || eaten == 200) && g.bonuses < 2) {
            g.bonuses++;
            g.bonus_timer = BONUS_FRAMES;
            gs_blip(1320, 60, GS_WAVE_TRIANGLE, 0, 40);
        }
    }
    if (g.bonus_timer > 0 && c == g.bonus_col && r == g.bonus_row) {
        int kind = (g.level - 1) % 5;
        g.bonus_timer = 0;
        add_score(BONUS_POINTS[kind]);
        popup(h->x, h->y, BONUS_POINTS[kind]);
        gs_blip(660, 200, GS_WAVE_TRIANGLE, 80, 60);
    }
}

static void move_one(int *x, int *y, int dir)
{
    *x = wrap(*x + DX[dir], MW);
    *y = wrap(*y + DY[dir], MH);
}

static void turn_input(int detents)
{
    Hero *h = &g.hero;
    int step = detents > 0 ? 1 : -1;
    for (int i = 0; i != detents; i += step) {
        h->queued = h->queued == -step ? 0 : step;
    }
    gs_blip(2400, 8, GS_WAVE_SQUARE, 0, 12);
    if (h->queued == 0) {
        return;
    }
    if (!h->moving) {
        if (at_centre(h->x, h->y)) {
            hero_decide();
        }
        return;
    }
    /* a turn asked just after passing a centre still takes that junction */
    bool horizontal = h->dir == LEFT || h->dir == RIGHT;
    int along = horizontal ? h->x : h->y;
    int past = (h->dir == RIGHT || h->dir == DOWN) ? (along & 7) - 4 : 4 - (along & 7);
    if (past >= 1 && past <= 3) {
        int nd = turned(h->dir, h->queued);
        if (hero_open(h->x >> 3, h->y >> 3, nd)) {
            if (horizontal) {
                h->x = (h->x & ~7) | 4;
            } else {
                h->y = (h->y & ~7) | 4;
            }
            h->dir = nd;
            h->queued = 0;
            h->sub = 0;
        }
    }
}

static void reverse_hero(void)
{
    Hero *h = &g.hero;
    h->dir = (h->dir + 2) & 3;
    h->queued = 0;
    if (!h->moving && at_centre(h->x, h->y)) {
        h->moving = hero_open(h->x >> 3, h->y >> 3, h->dir);
    }
    gs_blip(330, 50, GS_WAVE_TRIANGLE, -20, 30);
}

static void move_hero(void)
{
    Hero *h = &g.hero;
    if (h->dash > 0) {
        h->dash--;
    } else if (h->charge < DASH_CHARGE) {
        h->charge++;
    }
    if (!h->moving && at_centre(h->x, h->y)) {
        hero_decide();
    }
    if (!h->moving) {
        h->sub = 0;
        return;
    }
    h->sub += hero_speed();
    int steps = h->sub >> 8;
    h->sub &= 255;
    for (int i = 0; i < steps && h->moving; i++) {
        move_one(&h->x, &h->y, h->dir);
        if (at_centre(h->x, h->y)) {
            hero_arrive();
            hero_decide();
        }
    }
    h->anim++;
}

/* --- enemy minds */

static int dist2(int c, int r, int tc, int tr)
{
    int dx = c - tc;
    int dy = r - tr;
    return dx * dx + dy * dy;
}

static int hero_col(void)
{
    return g.hero.x >> 3;
}

static int hero_row(void)
{
    return g.hero.y >> 3;
}

/* Hum hears the hero down a straight, open corridor up to 10 tiles away. */
static bool line_of_sight(int c, int r)
{
    int hc = hero_col();
    int hr = hero_row();
    if (c != hc && r != hr) {
        return false;
    }
    int dc = hc > c ? 1 : hc < c ? -1 : 0;
    int dr = hr > r ? 1 : hr < r ? -1 : 0;
    int n = abs_int(hc - c) + abs_int(hr - r);
    if (n > 10) {
        return false;
    }
    for (int i = 1; i < n; i++) {
        if (!walkable(tile_at(c + dc * i, r + dr * i))) {
            return false;
        }
    }
    return true;
}

/* Hiss walks the hero's road ahead the way the hero would (queued turn,
 * straight on, corners) and waits where it leads. */
static void predict_hero(int *pc, int *pr)
{
    int c = hero_col();
    int r = hero_row();
    int d = g.hero.dir;
    int q = g.hero.queued;
    for (int i = 0; i < 6; i++) {
        int nd = d;
        if (q != 0 && hero_open(c, r, turned(d, q))) {
            nd = turned(d, q);
            q = 0;
        } else if (!hero_open(c, r, d)) {
            bool left = hero_open(c, r, (d + 3) & 3);
            bool right = hero_open(c, r, (d + 1) & 3);
            if (left == right) {
                break;
            }
            nd = (d + (right ? 1 : 3)) & 3;
        }
        c = wrap(c + DX[nd], COLS);
        r = wrap(r + DY[nd], ROWS);
        d = nd;
    }
    *pc = c;
    *pr = r;
}

static int pick_toward(int c, int r, const int *options, int count, int tc, int tr, bool away)
{
    if (!away) {
        distances_from(path, tc, tr);
    }
    int best = options[0];
    int best_value = 0x7FFFFFFF;
    for (int k = 0; k < count; k++) {
        int d = options[k];
        int value;
        if (away) {
            value = -dist2(c + DX[d], r + DY[d], tc, tr);
        } else {
            value = path[tile_index(c + DX[d], r + DY[d])];
        }
        if (value < best_value) {
            best_value = value;
            best = d;
        }
    }
    return best;
}

static void enemy_decide(int i)
{
    Enemy *e = &g.enemy[i];
    int c = e->x >> 3;
    int r = e->y >> 3;
    int back = (e->dir + 2) & 3;
    int options[4];
    int count = 0;
    for (int d = 0; d < 4; d++) {
        if (d != back && walkable(tile_at(c + DX[d], r + DY[d]))) {
            options[count++] = d;
        }
    }
    if (count == 0) {
        e->dir = back;
        return;
    }
    if (count == 1) {
        e->dir = options[0];
        return;
    }
    int tc = hero_col();
    int tr = hero_row();
    if (e->muted) {
        e->dir = gs_rand_below(4) == 0 ? options[gs_rand_below((uint32_t)count)]
                                       : pick_toward(c, r, options, count, tc, tr, true);
        return;
    }
    switch (i) {
    case SCREECH: {
        uint16_t freshest = 0;
        int dir = -1;
        for (int k = 0; k < count; k++) {
            uint16_t stamp = trail[tile_index(c + DX[options[k]], r + DY[options[k]])];
            if (stamp != 0 && (uint16_t)(g.clock + 1 - stamp) < TRAIL_FRESH && stamp > freshest) {
                freshest = stamp;
                dir = options[k];
            }
        }
        if (dir >= 0) {
            e->dir = dir;
            return;
        }
        break;
    }
    case HUM:
        e->charging = line_of_sight(c, r);
        if (!e->charging) {
            const int *w = WAYPOINT[e->waypoint];
            if (abs_int(c - w[0]) + abs_int(r - w[1]) <= 4) {
                e->waypoint = (e->waypoint + 1) & 3;
                w = WAYPOINT[e->waypoint];
            }
            tc = w[0];
            tr = w[1];
        }
        break;
    case HISS:
        if (abs_int(c - tc) + abs_int(r - tr) > 3) {
            predict_hero(&tc, &tr);
        }
        break;
    default:
        if (gs_rand_below(3) != 0) {
            e->dir = options[gs_rand_below((uint32_t)count)];
            return;
        }
        break;
    }
    e->dir = pick_toward(c, r, options, count, tc, tr, false);
}

static void retreat_decide(Enemy *e)
{
    int c = e->x >> 3;
    int r = e->y >> 3;
    int best = e->dir;
    int best_d = 0xFFFF;
    for (int d = 0; d < 4; d++) {
        int n = tile_index(c + DX[d], r + DY[d]);
        if (walkable(map[n]) && home[n] < best_d) {
            best_d = home[n];
            best = d;
        }
    }
    e->dir = best;
}

static void move_enemy(int i)
{
    Enemy *e = &g.enemy[i];
    e->sub += enemy_speed(e, i);
    int steps = e->sub >> 8;
    e->sub &= 255;
    for (int s = 0; s < steps; s++) {
        switch (e->state) {
        case E_PEN:
            e->y += DY[e->dir];
            if (e->y <= pen_y() - 3) {
                e->dir = DOWN;
            } else if (e->y >= pen_y() + 3) {
                e->dir = UP;
            }
            if (g.clock >= e->release) {
                e->state = E_LEAVE;
            }
            break;
        case E_LEAVE:
            if (e->x != door_x()) {
                e->dir = e->x < door_x() ? RIGHT : LEFT;
                e->x += DX[e->dir];
            } else {
                e->dir = UP;
                e->y--;
                if (e->y <= exit_y()) {
                    e->y = exit_y();
                    e->state = E_ROAM;
                    e->dir = (i & 1) != 0 ? RIGHT : LEFT;
                    enemy_decide(i);
                }
            }
            break;
        case E_ROAM:
            move_one(&e->x, &e->y, e->dir);
            if (at_centre(e->x, e->y)) {
                enemy_decide(i);
            }
            break;
        case E_RETREAT:
            move_one(&e->x, &e->y, e->dir);
            if (at_centre(e->x, e->y)) {
                if ((e->x >> 3) == g.door_col && (e->y >> 3) == g.door_row - 1) {
                    e->state = E_ENTER;
                    e->dir = DOWN;
                } else {
                    retreat_decide(e);
                }
            }
            break;
        default: /* E_ENTER */
            e->y++;
            if (e->y >= pen_y()) {
                e->state = E_PEN;
                e->muted = false;
                e->release = g.clock + 45;
                e->dir = UP;
            }
            break;
        }
    }
}

/* ------------------------------------------------------------ flow */

static void save_best(void)
{
    Save save = {SAVE_MAGIC, g.best, (uint8_t)g.best_track, (uint8_t)(gs_sound_enabled() ? 1 : 0), {0, 0}};
    if (g.save_dirty && gs_write("save.bin", &save, sizeof save)) {
        g.save_dirty = false;
    }
}

static void start_level(void)
{
    load_maze();
    g.bonuses = 0;
    reset_actors();
    g.mode = M_READY;
    g.timer = 0;
    gs_redraw();
}

static void new_game(int level)
{
    g.score = 0;
    g.lives = LIVES;
    g.level = level;
    g.next_extra = EXTRA_LIFE;
    g.melody = 0;
    start_level();
}

static void catch_enemy(int i)
{
    Enemy *e = &g.enemy[i];
    e->state = E_RETREAT;
    e->muted = false;
    g.combo = min_int(g.combo + 1, 4);
    uint32_t points = 300u * (uint32_t)g.combo;
    add_score(points);
    popup(e->x, e->y, points);
    g.mode = M_CATCH;
    g.timer = 0;
    gs_blip(140, 160, GS_WAVE_NOISE, 0, 50);
    gs_blip(880, 160, GS_WAVE_TRIANGLE, 90, 50);
}

static void check_collisions(void)
{
    for (int i = 0; i < ENEMIES; i++) {
        Enemy *e = &g.enemy[i];
        if (e->state != E_ROAM && e->state != E_LEAVE) {
            continue;
        }
        if (wrapped_gap(e->x, g.hero.x, MW) < 8 && wrapped_gap(e->y, g.hero.y, MH) < 8) {
            if (e->muted) {
                catch_enemy(i);
                return;
            }
            g.mode = M_DYING;
            g.timer = 0;
            g.hero.dash = 0;
            gs_blip(440, 700, GS_WAVE_SQUARE, -45, 60);
            return;
        }
    }
}

static void play(const GsInput *input)
{
    if (input->wheel != 0) {
        turn_input(input->wheel);
    }
    if ((input->pressed & (GS_BTN_UP | GS_BTN_DOWN)) != 0) {
        reverse_hero();
    }
    if ((input->pressed & GS_BTN_OK) != 0 && g.hero.dash == 0 && g.hero.charge >= DASH_CHARGE) {
        g.hero.dash = DASH_FRAMES;
        g.hero.charge = 0;
        gs_blip(900, 70, GS_WAVE_NOISE, 0, 25);
    }
    g.clock++;
    move_hero();
    check_collisions();
    if (g.mode != M_PLAY) {
        return;
    }
    for (int i = 0; i < ENEMIES; i++) {
        move_enemy(i);
    }
    check_collisions();
    if (g.mode != M_PLAY) {
        return;
    }
    if (g.mute_frames > 0 && --g.mute_frames == 0) {
        for (int i = 0; i < ENEMIES; i++) {
            g.enemy[i].muted = false;
        }
    }
    if (g.bonus_timer > 0) {
        g.bonus_timer--;
    }
    if (g.notes_left == 0) {
        g.mode = M_CLEAR;
        g.timer = 0;
        g.popup.timer = 0;
    }
}

static void clear_flash(void)
{
    static const uint16_t JINGLE[4] = {784, 988, 1175, 1568};
    if (g.timer % 6 == 0 && g.timer < 24) {
        gs_blip(JINGLE[g.timer / 6], 140, GS_WAVE_TRIANGLE, 0, 50);
    }
    if (g.timer % 8 == 0) {
        int set = (g.timer / 8) % 2 == 0 ? (g.tileset + 1) % 3 : g.tileset;
        compute_looks(set);
        sync_slots();
        g.dirty_count = 0;
        render_maze();
    }
    if (g.timer >= 64) {
        g.level++;
        if (g.level > g.best_track) {
            g.best_track = g.level;
            g.save_dirty = true;
        }
        start_level();
    }
}

static void dying(void)
{
    if (g.timer == 80) {
        g.lives--;
        if (g.lives <= 0) {
            g.mode = M_OVER;
            save_best();
            gs_redraw();
            return;
        }
        reset_actors();
        g.mode = M_READY;
        g.timer = 0;
        gs_redraw();
    }
}

/* ------------------------------------------------------------ title */

static void draw_title(void)
{
    char text[32];
    gs_clear(BACKGROUND);
    gs_text_center(10, "NOTE", GS_FONT_BIG_2X, PINK, BACKGROUND);
    gs_text_center(46, "RUNNER", GS_FONT_BIG_2X, CYAN, BACKGROUND);
    art_on_screen(SPR_HERO_RIGHT_1, GS_W / 2 - 21, 88, 3, BACKGROUND);
    art_on_screen(SPR_NOTE, GS_W / 2 + 30, 104, 2, BACKGROUND);
    art_on_screen(SPR_NOTE, GS_W / 2 - 46, 96, 2, BACKGROUND);
    for (int i = 0; i < ENEMIES; i++) {
        int y = 142 + i * 18;
        art_on_screen(SPR_SCREECH_RIGHT_0 + i * 8, 14, y, 1, BACKGROUND);
        gs_text(34, y - 1, gs_tr(ENEMY_NAMES[i], ENEMY_NAMES_IT[i]), GS_FONT_SMALL, INK, BACKGROUND);
        gs_text(96, y - 1, gs_tr(ENEMY_ROLES[i], ENEMY_ROLES_IT[i]), GS_FONT_SMALL, DIM, BACKGROUND);
    }
    gs_text_center(220, gs_tr("Wheel: turn at the next junction", "Rotella: gira al prossimo incrocio"), GS_FONT_SMALL, DIM, BACKGROUND);
    gs_text_center(236, gs_tr("VOL+/-: turn around   OK: dash", "VOL+/-: inversione   OK: scatto"), GS_FONT_SMALL, DIM, BACKGROUND);
    gs_text_center(258, gs_tr("OK: start", "OK: gioca"), GS_FONT_BIG, GOLD, BACKGROUND);
    write_number(text, gs_tr("Best ", "Record "), g.best);
    gs_text_center(282, text, GS_FONT_SMALL, INK, BACKGROUND);
    gs_text_center(300, gs_sound_enabled() ? gs_tr("Sound on (VOL)", "Suoni sì (VOL)") : gs_tr("Sound off (VOL)", "Suoni no (VOL)"), GS_FONT_SMALL, DIM,
                   BACKGROUND);
}

/* ------------------------------------------------------------ GsGame */

static void redraw(void)
{
    if (g.mode == M_TITLE) {
        draw_title();
        return;
    }
    gs_fill(0, HUD_H, GS_W, MY - HUD_H, BACKGROUND);
    gs_fill(0, MY, MX, MH, BACKGROUND);
    gs_fill(MX + MW, MY, GS_W - MX - MW, MH, BACKGROUND);
    gs_fill(0, MY + MH, GS_W, GS_H - MY - MH, BACKGROUND);
    g.hud_sig = hud_signature();
    draw_hud();
    sync_slots();
    g.dirty_count = 0;
    render_maze();
}

static void start(void)
{
    g = (Game){.mode = M_TITLE, .level = 1};
    for (int s = 0; s < SLOTS; s++) {
        g.drawn[s].id = -1;
    }
    Save save;
    if (gs_read("save.bin", 0, &save, sizeof save) && save.magic == SAVE_MAGIC) {
        g.best = save.best;
        g.best_track = save.best_track;
        gs_sound_enable(save.sound != 0);
    }
    load_maze();
}

static void frame(const GsInput *input)
{
    if (g.mode == M_TITLE) {
        if ((input->pressed & GS_BTN_OK) != 0) {
            gs_blip(660, 90, GS_WAVE_TRIANGLE, 40, 60);
            new_game(1);
        } else if ((input->pressed & (GS_BTN_UP | GS_BTN_DOWN)) != 0) {
            gs_sound_enable(!gs_sound_enabled());
            g.save_dirty = true;
            gs_blip(990, 40, GS_WAVE_SQUARE, 0, 40);
            gs_redraw();
        }
        return;
    }
    g.frames++;
    g.timer++;
    switch (g.mode) {
    case M_READY:
        if (input->wheel != 0) {
            turn_input(input->wheel);
        }
        if (g.timer >= READY_FRAMES) {
            g.mode = M_PLAY;
            add_dirty_rect(panel_rect());
        }
        break;
    case M_PLAY:
        play(input);
        break;
    case M_CATCH:
        if (g.timer >= CATCH_FRAMES) {
            g.mode = M_PLAY;
        }
        break;
    case M_DYING:
        dying();
        break;
    case M_CLEAR:
        clear_flash();
        break;
    default: /* M_OVER */
        if ((input->pressed & GS_BTN_OK) != 0) {
            g.mode = M_TITLE;
            gs_redraw();
        }
        return;
    }
    if (g.mode == M_TITLE || g.mode == M_OVER) {
        return;
    }
    if (g.popup.timer > 0 && g.mode != M_CATCH && --g.popup.timer == 0) {
        add_dirty_rect(g.popup.rect);
    }
    bool blink = ((g.frames / 10) & 1) != 0;
    if (blink != g.mute_blink) {
        g.mute_blink = blink;
        for (int k = 0; k < g.mute_count; k++) {
            int t = g.mute_spot[k];
            if (map[t] == T_MUTE) {
                add_dirty(MX + (t % COLS) * 8 - 2, MY + (t / COLS) * 8 - 2, 12, 12);
            }
        }
    }
    sync_slots();
    flush();
    update_hud();
}

const GsGame maze_game = {.fps = 30,
                          .background = GS_RGB(10, 10, 22),
                          .start = start,
                          .frame = frame,
                          .redraw = redraw,
                          .leave = save_best};

/* ------------------------------------------------------------ tests */

void maze_view(MazeView *view)
{
    *view = (MazeView){.mode = g.mode,
                       .level = g.level,
                       .lives = g.lives,
                       .score = g.score,
                       .best = g.best,
                       .notes_left = g.notes_left,
                       .hero_x = g.hero.x,
                       .hero_y = g.hero.y,
                       .hero_dir = g.hero.dir,
                       .hero_queued = g.hero.queued,
                       .hero_moving = g.hero.moving,
                       .dash_frames = g.hero.dash,
                       .mute_frames = g.mute_frames,
                       .bonus_shown = g.bonus_timer > 0};
    for (int i = 0; i < ENEMIES; i++) {
        view->enemy_x[i] = g.enemy[i].x;
        view->enemy_y[i] = g.enemy[i].y;
        view->enemy_dir[i] = g.enemy[i].dir;
        view->enemy_state[i] = g.enemy[i].state;
        view->enemy_muted[i] = g.enemy[i].muted;
    }
}

void maze_test_start(int level)
{
    new_game(level);
    g.mode = M_PLAY;
    for (int i = 0; i < ENEMIES; i++) {
        g.enemy[i].release = 0x7FFFFFFF;
    }
}

void maze_test_place_hero(int col, int row, int dir)
{
    g.hero.x = col * 8 + 4;
    g.hero.y = row * 8 + 4;
    g.hero.dir = dir;
    g.hero.moving = true;
    g.hero.queued = 0;
    g.hero.sub = 0;
}

void maze_test_place_enemy(int index, int col, int row, int dir, int state)
{
    Enemy *e = &g.enemy[index];
    e->x = col * 8 + 4;
    e->y = row * 8 + 4;
    e->dir = dir;
    e->state = state;
    e->sub = 0;
    e->muted = g.mute_frames > 0 && state == E_ROAM;
}

int maze_test_tile(int col, int row)
{
    return tile_at(col, row);
}

void maze_test_set_tile(int col, int row, int tile)
{
    int t = tile_index(col, row);
    bool was_note = map[t] == T_NOTE || map[t] == T_MUTE;
    bool is_note = tile == T_NOTE || tile == T_MUTE;
    g.notes_left += (is_note ? 1 : 0) - (was_note ? 1 : 0);
    map[t] = (uint8_t)tile;
}

int maze_test_decide(int index)
{
    enemy_decide(index);
    return g.enemy[index].dir;
}

void maze_test_trail(int col, int row, int age)
{
    if (g.clock < 1000) {
        g.clock = 1000;
    }
    trail[tile_index(col, row)] = (uint16_t)(g.clock + 1 - age);
}

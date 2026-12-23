#include <stddef.h>

#include "dash_internal.h"

enum {
    KEY = 0xF81F,
    DEPTH = 12,
    PAR_BASE = 124,
    PAR_RANGE = 48,
    SUN_X = 172,
    SUN_Y = 46,
    SUN_R = 28,
    FAR = 9999
};

typedef struct Palette {
    uint32_t sky_top;
    uint32_t sky_bottom;
    uint32_t sun;
    uint32_t hills_top;
    uint32_t hills_bottom;
    uint32_t hills_edge;
    uint32_t glow;
    uint32_t glow_soft;
    uint32_t earth_top;
    uint32_t earth_bottom;
    uint32_t fill_line;
    uint32_t cable;
    uint32_t cable_light;
} Palette;

static const Palette PALETTES[DASH_LEVEL_COUNT] = {
    {0x1A1040, 0xFF7088, 0xFFC860, 0x3C1E64, 0x1E0E36, 0x8A50C8, 0xB8FFFF, 0x30C8E6, 0x5A3496,
     0x281450, 0x3A2070, 0x20A0E0, 0xC0F0FF},
    {0x081830, 0x30A0A8, 0xE0FFB0, 0x143C50, 0x0A1E2C, 0x40A0B0, 0xD8FF90, 0x60D040, 0x1E4A40,
     0x10241E, 0x1C3A32, 0x50D070, 0xE0FFC0},
    {0x2A0820, 0xFF8C3C, 0xFFF0A0, 0x5A1E32, 0x2C0C1C, 0xD05A60, 0xFFE0A0, 0xFF9040, 0x6A2430,
     0x30101A, 0x48182A, 0xFF8040, 0xFFE8C0},
    {0x0A0414, 0x5A1440, 0xFF3060, 0x280A28, 0x140414, 0x902070, 0xFFA0E0, 0xE040A0, 0x3A1038,
     0x1A0818, 0x2C0C2A, 0xE040A0, 0xFFC0F0},
};

typedef struct Box {
    GsColor *buf;
    int x;
    int y;
    int w;
    int h;
} Box;

typedef struct DrawState {
    GsColor sky[PF_H];
    GsColor hills[PF_H];
    GsColor earth[DEPTH];
    GsColor fill;
    GsColor fill_line;
    GsColor hills_edge;
    GsColor sun;
    GsColor glow;
    GsColor cable;
    GsColor cable_light;
    int16_t sun_l[PF_H];
    int16_t sun_r[PF_H];
    uint8_t hill_h[256];
    uint8_t angle[HERO_BOX * HERO_BOX];
    uint8_t dtop[CELL_ROWS][CELL_COLS];
    uint8_t dbot[CELL_ROWS][CELL_COLS];
    int palette;
    int par_drawn;
    uint32_t hero_look;
    bool full;
    bool ready;
} DrawState;

static DrawState ds;
static Box box;

static GsColor rgb(uint32_t c)
{
    return GS_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
}

static GsColor mix(uint32_t a, uint32_t b, int t, int range)
{
    int r = (int)((a >> 16) & 0xFF) + ((int)((b >> 16) & 0xFF) - (int)((a >> 16) & 0xFF)) * t / range;
    int g = (int)((a >> 8) & 0xFF) + ((int)((b >> 8) & 0xFF) - (int)((a >> 8) & 0xFF)) * t / range;
    int bl = (int)(a & 0xFF) + ((int)(b & 0xFF) - (int)(a & 0xFF)) * t / range;
    return GS_RGB(r, g, bl);
}

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

static int angle_of(int dx, int dy)
{
    if (dx == 0 && dy == 0) {
        return 0;
    }
    int ax = iabs(dx);
    int ay = iabs(dy);
    int a = ax >= ay ? 32 * ay / ax : 64 - 32 * ax / ay;
    if (dx < 0) {
        a = 128 - a;
    }
    if (dy < 0) {
        a = 256 - a;
    }
    return a & 255;
}

static void load_palette(int index)
{
    const Palette *p = &PALETTES[index];
    for (int y = 0; y < PF_H; y++) {
        int band = y / 8 * 8;
        ds.sky[y] = mix(p->sky_top, p->sky_bottom, band, PF_H);
        int hy = y - (PAR_BASE - PAR_RANGE);
        ds.hills[y] = mix(p->hills_top, p->hills_bottom, hy < 0 ? 0 : hy > 80 ? 80 : hy, 80);
    }
    ds.earth[0] = rgb(p->glow);
    ds.earth[1] = rgb(p->glow);
    ds.earth[2] = rgb(p->glow_soft);
    ds.earth[3] = mix(p->glow_soft, p->earth_top, 1, 2);
    for (int d = 4; d < DEPTH; d++) {
        ds.earth[d] = mix(p->earth_top, p->earth_bottom, d - 4, DEPTH - 4);
    }
    ds.fill = rgb(p->earth_bottom);
    ds.fill_line = rgb(p->fill_line);
    ds.hills_edge = rgb(p->hills_edge);
    ds.sun = rgb(p->sun);
    ds.glow = rgb(p->glow);
    ds.cable = rgb(p->cable);
    ds.cable_light = rgb(p->cable_light);
    for (int y = 0; y < PF_H; y++) {
        int dy = y - SUN_Y;
        ds.sun_l[y] = -1;
        ds.sun_r[y] = -1;
        if (index == DASH_BOSS_LEVEL || iabs(dy) > SUN_R || (dy > 2 && dy % 6 < 2)) {
            continue;
        }
        int half = dash_isqrt(SUN_R * SUN_R - dy * dy);
        ds.sun_l[y] = (int16_t)(SUN_X - half);
        ds.sun_r[y] = (int16_t)(SUN_X + half);
    }
    ds.palette = index;
}

void draw_init(void)
{
    for (int i = 0; i < 256; i++) {
        int h = 24 + (10 * dash_sin(i * 3) + 8 * dash_sin(i * 7 + 40) + 5 * dash_sin(i * 17 + 90)) / 256;
        ds.hill_h[i] = (uint8_t)(h < 1 ? 1 : h > PAR_RANGE - 1 ? PAR_RANGE - 1 : h);
    }
    for (int dy = -HERO_R; dy <= HERO_R; dy++) {
        for (int dx = -HERO_R; dx <= HERO_R; dx++) {
            ds.angle[(dy + HERO_R) * HERO_BOX + dx + HERO_R] = (uint8_t)angle_of(dx, dy);
        }
    }
    ds.palette = -1;
    ds.ready = true;
}

static void mark(int x, int y, int w, int h)
{
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > PF_W ? PF_W : x + w;
    int y1 = y + h > PF_H ? PF_H : y + h;
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    for (int r = y0 / TILE; r <= (y1 - 1) / TILE; r++) {
        int top = y0 - r * TILE < 0 ? 0 : y0 - r * TILE;
        int bot = y1 - r * TILE > TILE ? TILE : y1 - r * TILE;
        for (int c = x0 / TILE; c <= (x1 - 1) / TILE; c++) {
            if (ds.dtop[r][c] >= ds.dbot[r][c]) {
                ds.dtop[r][c] = (uint8_t)top;
                ds.dbot[r][c] = (uint8_t)bot;
            } else {
                if (top < ds.dtop[r][c]) {
                    ds.dtop[r][c] = (uint8_t)top;
                }
                if (bot > ds.dbot[r][c]) {
                    ds.dbot[r][c] = (uint8_t)bot;
                }
            }
        }
    }
}

void draw_mark_all(void)
{
    ds.full = true;
}

static void mark_ring(int cx, int cy)
{
    int x0 = cx - LOOP_RING_OUT;
    int x1 = cx + LOOP_RING_OUT;
    int y0 = cy - LOOP_RING_OUT;
    int y1 = cy + LOOP_RING_OUT;
    if (x1 < 0 || x0 >= PF_W || y1 < 0 || y0 >= PF_H) {
        return;
    }
    int c0 = (x0 < 0 ? 0 : x0) / TILE;
    int c1 = (x1 >= PF_W ? PF_W - 1 : x1) / TILE;
    int r0 = (y0 < 0 ? 0 : y0) / TILE;
    int r1 = (y1 >= PF_H ? PF_H - 1 : y1) / TILE;
    for (int r = r0; r <= r1; r++) {
        for (int c = c0; c <= c1; c++) {
            int x = c * TILE;
            int y = r * TILE;
            int nx = cx < x ? x : cx > x + TILE - 1 ? x + TILE - 1 : cx;
            int ny = cy < y ? y : cy > y + TILE - 1 ? y + TILE - 1 : cy;
            int near2 = (nx - cx) * (nx - cx) + (ny - cy) * (ny - cy);
            int fx = iabs(x - cx) > iabs(x + TILE - 1 - cx) ? x : x + TILE - 1;
            int fy = iabs(y - cy) > iabs(y + TILE - 1 - cy) ? y : y + TILE - 1;
            int far2 = (fx - cx) * (fx - cx) + (fy - cy) * (fy - cy);
            if (near2 > (LOOP_RING_OUT + 1) * (LOOP_RING_OUT + 1) || far2 < (LOOP_RING_IN - 1) * (LOOP_RING_IN - 1)) {
                continue;
            }
            mark(x, y, TILE, TILE);
        }
    }
}

static bool object_rect(const DashObjectDef *d, int *x, int *y, int *w, int *h)
{
    switch (d->kind) {
    case OBJ_NOTE:
        *x = d->x - 6, *y = d->y - 6, *w = 12, *h = 12;
        return true;
    case OBJ_SPRING:
    case OBJ_SPIKES:
        *x = d->x - 8, *y = d->y - 16, *w = 16, *h = 16;
        return true;
    case OBJ_PLATFORM:
        *x = d->x, *y = d->y, *w = d->param * TILE, *h = 8;
        return true;
    case OBJ_CHECKPOINT:
        *x = d->x - 8, *y = d->y - 32, *w = 16, *h = 32;
        return true;
    case OBJ_GOAL:
        *x = d->x - 16, *y = d->y - 58, *w = 32, *h = 58;
        return true;
    default:
        return false;
    }
}

static void mark_terrain(int ocx, int ocy, int cx, int cy)
{
    const DashLevel *level = dash_world.level;
    bool moved_y = ocy != cy;
    if (!moved_y && ocx == cx) {
        return;
    }
    int left = ocx < cx ? ocx : cx;
    int right = ocx < cx ? cx : ocx;
    for (int c = 0; c < CELL_COLS; c++) {
        int first = (left + c * TILE) >> 4;
        int last = (right + c * TILE + TILE - 1) >> 4;
        int lo = FAR;
        int hi = -FAR;
        bool deep = false;
        for (int k = first; k <= last && k < level->columns; k++) {
            int h0 = level->heights[k * 2];
            int h1 = level->heights[k * 2 + 1];
            if (h0 == PIT_H) {
                deep = true;
                continue;
            }
            int top = h0 < h1 ? h0 : h1;
            int bottom = h0 < h1 ? h1 : h0;
            lo = top < lo ? top : lo;
            hi = bottom > hi ? bottom : hi;
            if (level->styles[k] == STYLE_EQ) {
                deep = true;
            }
        }
        if (lo == FAR) {
            continue;
        }
        if (moved_y) {
            int top = (lo - cy < lo - ocy ? lo - cy : lo - ocy) - 1;
            mark(c * TILE, top, TILE, PF_H - top);
        } else {
            int top = lo - cy - 1;
            int bottom = deep ? PF_H : hi + DEPTH - cy + 1;
            mark(c * TILE, top, TILE, bottom - top);
        }
    }
}

static void mark_hills(int old, int now)
{
    for (int c = 0; c < CELL_COLS; c++) {
        int top = PAR_BASE;
        int bottom = PAR_BASE - PAR_RANGE;
        for (int x = c * TILE; x < c * TILE + TILE; x++) {
            int a = PAR_BASE - ds.hill_h[(x + old) & 255];
            int b = PAR_BASE - ds.hill_h[(x + now) & 255];
            int lo = a < b ? a : b;
            int hi = a < b ? b : a;
            top = lo < top ? lo : top;
            bottom = hi > bottom ? hi : bottom;
        }
        if (top <= bottom) {
            mark(c * TILE, top, TILE, bottom - top + 1);
        }
    }
}

static void entity_size(int kind, int *w, int *h)
{
    switch (kind) {
    case ENT_BOSS:
        *w = 52, *h = 42;
        break;
    case ENT_SPARK:
        *w = 12, *h = 12;
        break;
    case ENT_SHOT:
        *w = 9, *h = 9;
        break;
    default:
        *w = 16, *h = 16;
        break;
    }
}

static void mark_moving(void)
{
    DashWorld *w = &dash_world;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &w->entities[i];
        if (e->drawn) {
            mark(e->drawn_x, e->drawn_y, e->drawn_w, e->drawn_h);
            e->drawn = false;
        }
        if (e->kind == ENT_NONE) {
            continue;
        }
        int ew = 0;
        int eh = 0;
        entity_size(e->kind, &ew, &eh);
        int x = (e->x >> 8) - w->cam_x - ew / 2;
        int y = (e->y >> 8) - w->cam_y - eh / 2;
        if (x + ew <= 0 || x >= PF_W || y + eh <= 0 || y >= PF_H) {
            continue;
        }
        mark(x, y, ew, eh);
        e->drawn = true;
        e->drawn_x = (int16_t)x;
        e->drawn_y = (int16_t)y;
        e->drawn_w = (uint8_t)ew;
        e->drawn_h = (uint8_t)eh;
    }
    int hx = (w->hero.x >> 8) - w->cam_x - HERO_R;
    int hy = (w->hero.y >> 8) - w->cam_y - HERO_R;
    bool blink = w->hero.invuln > 0 && (w->frames & 2) != 0;
    uint32_t look = (uint32_t)((w->hero.rot >> 8) & 255) | (uint32_t)(w->hero.hp & 7) << 8 |
                    (uint32_t)(w->hero.facing > 0) << 11 | (uint32_t)blink << 12;
    if (w->hero_drawn && hx == w->hero_drawn_x && hy == w->hero_drawn_y && look == ds.hero_look) {
        return;
    }
    ds.hero_look = look;
    if (w->hero_drawn) {
        mark(w->hero_drawn_x, w->hero_drawn_y, HERO_BOX, HERO_BOX);
    }
    mark(hx, hy, HERO_BOX, HERO_BOX);
    w->hero_drawn = true;
    w->hero_drawn_x = (int16_t)hx;
    w->hero_drawn_y = (int16_t)hy;
}

static void mark_objects(int ocx, int ocy, int cx, int cy)
{
    DashWorld *w = &dash_world;
    bool moved = ocx != cx || ocy != cy;
    for (int i = w->obj_lo; i < w->obj_hi; i++) {
        const DashObjectDef *d = &w->level->objects[i];
        uint8_t st = w->obj_state[i];
        bool changed = (st & OS_CHANGED) != 0 || (d->kind == OBJ_NOTE && w->notes_anim && (st & OS_DONE) == 0);
        if (d->kind == OBJ_NOTE && (st & OS_DONE) != 0 && (st & OS_CHANGED) == 0) {
            continue;
        }
        w->obj_state[i] = (uint8_t)(st & ~OS_CHANGED);
        if (!moved && !changed) {
            continue;
        }
        if (d->kind == OBJ_LOOP) {
            int ry = d->y - HERO_R - LOOP_PATH_R;
            mark_ring(d->x - ocx, ry - ocy);
            mark_ring(d->x - cx, ry - cy);
            continue;
        }
        int x = 0;
        int y = 0;
        int ow = 0;
        int oh = 0;
        if (!object_rect(d, &x, &y, &ow, &oh)) {
            continue;
        }
        mark(x - ocx, y - ocy, ow, oh);
        mark(x - cx, y - cy, ow, oh);
    }
}

static void box_span(int y, int x0, int x1, GsColor c)
{
    if (y < box.y || y >= box.y + box.h) {
        return;
    }
    if (x0 < box.x) {
        x0 = box.x;
    }
    if (x1 > box.x + box.w - 1) {
        x1 = box.x + box.w - 1;
    }
    GsColor *row = box.buf + (y - box.y) * box.w - box.x;
    for (int x = x0; x <= x1; x++) {
        row[x] = c;
    }
}

static void box_fill(int x, int y, int w, int h, GsColor c)
{
    for (int row = y; row < y + h; row++) {
        box_span(row, x, x + w - 1, c);
    }
}

static void box_disc(int cx, int cy, int r, GsColor c)
{
    for (int dy = -r; dy <= r; dy++) {
        int half = dash_isqrt(r * r + r - dy * dy);
        box_span(cy + dy, cx - half, cx + half, c);
    }
}

static void box_ring(int cx, int cy, int rin, int rout, GsColor c)
{
    int top = cy - rout < box.y ? box.y - cy : -rout;
    int bottom = cy + rout >= box.y + box.h ? box.y + box.h - 1 - cy : rout;
    for (int dy = top; dy <= bottom; dy++) {
        int outer = dash_isqrt(rout * rout + rout - dy * dy);
        int inner = iabs(dy) <= rin ? dash_isqrt(rin * rin - rin - dy * dy) : -1;
        if (inner < 0) {
            box_span(cy + dy, cx - outer, cx + outer, c);
        } else {
            box_span(cy + dy, cx - outer, cx - inner - 1, c);
            box_span(cy + dy, cx + inner + 1, cx + outer, c);
        }
    }
}

static void blit(int id, int x, int y, bool flip)
{
    const DashSprite *s = &DASH_SPRITES[id];
    int x0 = x < box.x ? box.x : x;
    int y0 = y < box.y ? box.y : y;
    int x1 = x + s->w > box.x + box.w ? box.x + box.w : x + s->w;
    int y1 = y + s->h > box.y + box.h ? box.y + box.h : y + s->h;
    for (int row = y0; row < y1; row++) {
        const GsColor *src = s->px + (row - y) * s->w;
        GsColor *dst = box.buf + (row - box.y) * box.w + (x0 - box.x);
        for (int col = x0; col < x1; col++, dst++) {
            GsColor c = flip ? src[s->w - 1 - (col - x)] : src[col - x];
            if (c != KEY) {
                *dst = c;
            }
        }
    }
}

static bool overlaps(int x, int y, int w, int h)
{
    return x < box.x + box.w && x + w > box.x && y < box.y + box.h && y + h > box.y;
}

static GsColor eq_pixel(int d, int wx, int wy)
{
    int inside = wx & 15;
    if (inside == 0 || inside == 15) {
        return ds.fill;
    }
    if (d < 2) {
        return ds.glow;
    }
    if ((wy & 7) >= 6) {
        return ds.fill;
    }
    if (d < 26) {
        return GS_RGB(255, 70, 70);
    }
    if (d < 58) {
        return GS_RGB(255, 210, 60);
    }
    return d < 120 ? GS_RGB(80, 230, 110) : GS_RGB(40, 140, 80);
}

static void compose_background(void)
{
    const DashWorld *w = &dash_world;
    int par = w->cam_x / 4;
    for (int i = 0; i < box.w; i++) {
        int sx = box.x + i;
        int wx = w->cam_x + sx;
        int32_t floor = world_floor(wx);
        int surf = floor >= NONE_Y ? FAR : floor - w->cam_y;
        int hill = PAR_BASE - ds.hill_h[(sx + par) & 255];
        GsColor *p = box.buf + i;
        int y = box.y;
        int end = box.y + box.h;
        int sky_end = surf < end ? surf : end;
        for (; y < sky_end; y++, p += box.w) {
            if (y > hill) {
                *p = ds.hills[y];
            } else if (y == hill) {
                *p = ds.hills_edge;
            } else if (sx >= ds.sun_l[y] && sx <= ds.sun_r[y]) {
                *p = ds.sun;
            } else {
                *p = ds.sky[y];
            }
        }
        if (y >= end) {
            continue;
        }
        if (world_style(wx) == STYLE_EQ) {
            for (; y < end; y++, p += box.w) {
                *p = eq_pixel(y - surf, wx, y + w->cam_y);
            }
            continue;
        }
        for (; y < end && y - surf < DEPTH; y++, p += box.w) {
            *p = ds.earth[y - surf];
        }
        for (; y < end; y++, p += box.w) {
            *p = ((y + w->cam_y) & 15) < 2 ? ds.fill_line : ds.fill;
        }
    }
}

static void draw_goal(int x, int y, bool done)
{
    int pulse = done && (dash_world.frames & 8) != 0 ? 1 : 0;
    box_fill(x, y, 32, 58, GS_RGB(60, 52, 80));
    box_fill(x + 2, y + 2, 28, 54, GS_RGB(26, 22, 38));
    for (int i = 0; i < 2; i++) {
        int cy = y + 15 + i * 27;
        box_disc(x + 16, cy, 11 + pulse, GS_RGB(110, 110, 130));
        box_disc(x + 16, cy, 8 + pulse, GS_RGB(40, 40, 52));
        box_disc(x + 16, cy, 3, done ? GS_RGB(255, 210, 80) : GS_RGB(150, 150, 170));
    }
    box_fill(x + 4, y + 28, 24, 2, done ? GS_RGB(80, 255, 140) : GS_RGB(255, 60, 80));
}

static void draw_objects(void)
{
    const DashWorld *w = &dash_world;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = w->obj_lo; i < w->obj_hi; i++) {
            const DashObjectDef *d = &w->level->objects[i];
            uint8_t st = w->obj_state[i];
            if (d->kind == OBJ_LOOP) {
                if (pass == 0) {
                    int cx = d->x - w->cam_x;
                    int cy = d->y - HERO_R - LOOP_PATH_R - w->cam_y;
                    if (overlaps(cx - LOOP_RING_OUT, cy - LOOP_RING_OUT, 2 * LOOP_RING_OUT + 1, 2 * LOOP_RING_OUT + 1)) {
                        box_ring(cx, cy, LOOP_RING_IN, LOOP_RING_OUT, ds.cable);
                        box_ring(cx, cy, LOOP_RING_IN + 1, LOOP_RING_IN + 2, ds.cable_light);
                    }
                }
                continue;
            }
            int x = 0;
            int y = 0;
            int ow = 0;
            int oh = 0;
            if (pass == 0 || !object_rect(d, &x, &y, &ow, &oh)) {
                continue;
            }
            x -= w->cam_x;
            y -= w->cam_y;
            if (!overlaps(x, y, ow, oh)) {
                continue;
            }
            switch (d->kind) {
            case OBJ_NOTE:
                if ((st & OS_DONE) == 0) {
                    blit(SPR_NOTE0 + (int)((w->frames >> 2) & 3), x, y, false);
                }
                break;
            case OBJ_SPRING:
                blit((st & OS_ANIM_MASK) != 0 ? SPR_SPRING1 : SPR_SPRING0, x, y, false);
                break;
            case OBJ_SPIKES:
                blit(SPR_SPIKES, x, y, false);
                break;
            case OBJ_PLATFORM:
                for (int t = 0; t < d->param; t++) {
                    int id = t == 0 ? SPR_PLAT_L : t == d->param - 1 ? SPR_PLAT_R : SPR_PLAT_M;
                    blit(id, x + t * TILE, y, false);
                }
                break;
            case OBJ_CHECKPOINT:
                blit((st & OS_DONE) != 0 ? SPR_MIC1 : SPR_MIC0, x, y, false);
                break;
            case OBJ_GOAL:
                draw_goal(x, y, (st & OS_DONE) != 0);
                break;
            default:
                break;
            }
        }
    }
}

static void draw_boss(const Entity *e, int cx, int cy)
{
    bool white = e->flash > 0 && (e->flash & 2) != 0;
    int flap = (dash_world.frames & 4) != 0 ? 2 : 0;
    GsColor wing = white ? GS_RGB(255, 255, 255) : GS_RGB(180, 160, 220);
    box_fill(cx - 25, cy - 10 - flap, 8, 3, wing);
    box_fill(cx + 18, cy - 10 - flap, 8, 3, wing);
    box_fill(cx - 25, cy + 6 + flap, 6, 2, wing);
    box_fill(cx + 20, cy + 6 + flap, 6, 2, wing);
    box_disc(cx, cy, 19, white ? GS_RGB(255, 255, 255) : GS_RGB(36, 28, 52));
    box_ring(cx, cy, 14, 16, white ? GS_RGB(255, 255, 255) : GS_RGB(150, 140, 170));
    box_disc(cx, cy, 12, white ? GS_RGB(255, 255, 255) : GS_RGB(80, 76, 96));
    box_ring(cx, cy, 8, 9, GS_RGB(50, 46, 62));
    int eye = 4 + ((dash_world.frames >> 2) & 1);
    bool open = e->state == 2 || e->state == 3;
    box_disc(cx, cy, eye, open ? GS_RGB(255, 230, 80) : GS_RGB(255, 40, 60));
    box_disc(cx, cy, 1, GS_RGB(255, 255, 255));
}

static void draw_entities(void)
{
    const DashWorld *w = &dash_world;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *e = &w->entities[i];
        if (e->kind == ENT_NONE) {
            continue;
        }
        int ew = 0;
        int eh = 0;
        entity_size(e->kind, &ew, &eh);
        int cx = (e->x >> 8) - w->cam_x;
        int cy = (e->y >> 8) - w->cam_y;
        int x = cx - ew / 2;
        int y = cy - eh / 2;
        if (!overlaps(x, y, ew, eh)) {
            continue;
        }
        int anim = (int)((w->frames >> 2) & 1);
        switch (e->kind) {
        case ENT_BUG:
            blit(SPR_BUG0 + anim, x, y, e->dir > 0);
            break;
        case ENT_DRONE:
            blit(SPR_DRONE0 + anim, x, y, false);
            break;
        case ENT_BOSS:
            draw_boss(e, cx, cy);
            break;
        case ENT_SHOT:
            box_disc(cx, cy, 4, anim != 0 ? GS_RGB(255, 60, 200) : GS_RGB(120, 240, 255));
            box_disc(cx, cy, 2, GS_RGB(255, 255, 255));
            break;
        case ENT_SPARK:
            blit(SPR_SPARK0 + (12 - e->timer) / 4, x, y, false);
            break;
        default:
            blit(SPR_POOF0 + (12 - (e->timer > 0 ? e->timer : 1)) / 4, x, y, false);
            break;
        }
    }
}

void draw_hero_box(GsColor *buffer, int bx, int by, int bw, int bh, int hx, int hy)
{
    const Hero *hero = &dash_world.hero;
    int rot = (hero->rot >> 8) & 255;
    int f = hero->facing < 0 ? -1 : 1;
    for (int dy = -HERO_R; dy <= HERO_R; dy++) {
        int sy = hy + dy;
        if (sy < by || sy >= by + bh) {
            continue;
        }
        GsColor *row = buffer + (sy - by) * bw - bx;
        for (int dx = -HERO_R; dx <= HERO_R; dx++) {
            int sx = hx + dx;
            if (sx < bx || sx >= bx + bw) {
                continue;
            }
            int d2 = dx * dx + dy * dy;
            if (d2 > 110) {
                continue;
            }
            int a = (ds.angle[(dy + HERO_R) * HERO_BOX + dx + HERO_R] - rot) & 127;
            GsColor c;
            if (d2 > 90) {
                c = GS_RGB(70, 70, 84);
            } else if (d2 <= 30) {
                int ex = dx * f;
                if (d2 <= 1) {
                    c = GS_RGB(20, 10, 10);
                } else if (dy >= -3 && dy <= -1 && (ex == -3 || ex == -2 || ex == 1 || ex == 2)) {
                    c = (ex == -2 || ex == 2) && dy >= -2 ? GS_RGB(16, 16, 24) : GS_RGB(255, 255, 255);
                } else if (a < 10) {
                    c = GS_RGB(200, 60, 40);
                } else {
                    c = GS_RGB(255, 150, 50);
                }
            } else if (a < 9) {
                c = GS_RGB(150, 150, 170);
            } else if (hero->hp <= 2 && dx + dy == 4 && d2 > 36) {
                c = GS_RGB(230, 230, 240);
            } else if (hero->hp <= 1 && dx - dy == -5 && d2 > 36) {
                c = GS_RGB(230, 230, 240);
            } else {
                c = (d2 / 12) % 2 != 0 ? GS_RGB(34, 34, 42) : GS_RGB(18, 18, 24);
            }
            row[sx] = c;
        }
    }
}

static void compose(int x, int y, int w, int h)
{
    const DashWorld *world = &dash_world;
    box = (Box){gs_buffer(), x, y, w, h};
    compose_background();
    draw_objects();
    draw_entities();
    const Hero *hero = &world->hero;
    bool blink = hero->invuln > 0 && (world->frames & 2) != 0;
    if (!blink) {
        draw_hero_box(box.buf, x, y, w, h, (hero->x >> 8) - world->cam_x, (hero->y >> 8) - world->cam_y);
    }
}

void draw_playfield(void)
{
    DashWorld *w = &dash_world;
    if (!ds.ready) {
        draw_init();
    }
    if (ds.palette != w->level_index) {
        load_palette(w->level_index);
        ds.full = true;
    }
    int par = w->cam_x / 4;
    mark_moving();
    if (ds.full) {
        mark(0, 0, PF_W, PF_H);
        for (int i = w->obj_lo; i < w->obj_hi; i++) {
            w->obj_state[i] = (uint8_t)(w->obj_state[i] & ~OS_CHANGED);
        }
        ds.full = false;
    } else {
        mark_terrain(w->old_cam_x, w->old_cam_y, w->cam_x, w->cam_y);
        mark_objects(w->old_cam_x, w->old_cam_y, w->cam_x, w->cam_y);
        if (par != ds.par_drawn) {
            mark_hills(ds.par_drawn, par);
        }
    }
    ds.par_drawn = par;
    w->old_cam_x = w->cam_x;
    w->old_cam_y = w->cam_y;
    w->pixels = 0;
    for (int r = 0; r < CELL_ROWS; r++) {
        int c = 0;
        while (c < CELL_COLS) {
            if (ds.dtop[r][c] >= ds.dbot[r][c]) {
                c++;
                continue;
            }
            int first = c;
            int top = ds.dtop[r][c];
            int bot = ds.dbot[r][c];
            while (c < CELL_COLS && ds.dtop[r][c] < ds.dbot[r][c]) {
                top = ds.dtop[r][c] < top ? ds.dtop[r][c] : top;
                bot = ds.dbot[r][c] > bot ? ds.dbot[r][c] : bot;
                ds.dtop[r][c] = 0;
                ds.dbot[r][c] = 0;
                c++;
            }
            int bw = (c - first) * TILE;
            int bh = bot - top;
            compose(first * TILE, r * TILE + top, bw, bh);
            gs_blit(first * TILE, PF_Y + r * TILE + top, bw, bh, gs_buffer());
            w->pixels += (uint32_t)(bw * bh);
        }
    }
}

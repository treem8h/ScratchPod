#include <stddef.h>

#include "golf_internal.h"
#include "golf_sprites.h"

#define C_FLOOR GS_RGB(20, 21, 27)
#define C_FLOOR_DOT GS_RGB(30, 32, 42)
#define C_RAIL_HI GS_RGB(250, 252, 255)
#define C_RAIL_MID GS_RGB(176, 184, 198)
#define C_RAIL_LO GS_RGB(46, 50, 62)
#define C_WALL GS_RGB(72, 76, 92)
#define C_WALL_HI GS_RGB(156, 162, 182)
#define C_WALL_LO GS_RGB(28, 30, 38)
#define C_RIVET GS_RGB(120, 126, 140)
#define C_FELT_A GS_RGB(38, 134, 76)
#define C_FELT_B GS_RGB(34, 124, 70)
#define C_FELT_SHADOW GS_RGB(24, 92, 54)
#define C_FELT_DOT GS_RGB(30, 114, 64)
#define C_SAND GS_RGB(222, 192, 128)
#define C_SAND_DK GS_RGB(196, 164, 104)
#define C_SAND_LT GS_RGB(244, 222, 168)
#define C_SAND_EDGE GS_RGB(184, 148, 88)
#define C_WATER GS_RGB(34, 112, 206)
#define C_WATER_LT GS_RGB(120, 190, 255)
#define C_WATER_EDGE GS_RGB(16, 64, 140)
#define C_RAMP GS_RGB(44, 146, 84)
#define C_RAMP_LT GS_RGB(96, 196, 128)
#define C_TEE GS_RGB(30, 30, 36)
#define C_TEE_RING GS_RGB(250, 160, 40)
#define C_CUP GS_RGB(6, 8, 8)
#define C_CUP_RIM GS_RGB(70, 76, 80)
#define C_FLAG GS_RGB(255, 60, 140)
#define C_POLE GS_RGB(240, 240, 240)
#define C_BALL GS_RGB(255, 255, 255)
#define C_BALL_SHADE GS_RGB(196, 204, 214)
#define C_SHADOW GS_RGB(16, 60, 30)
#define C_BUMP_RIM GS_RGB(210, 214, 224)
#define C_BUMP_FACE GS_RGB(228, 60, 110)
#define C_BUMP_FLASH GS_RGB(255, 220, 240)
#define C_VINYL GS_RGB(20, 20, 24)
#define C_GROOVE GS_RGB(44, 44, 54)
#define C_SHINE GS_RGB(110, 110, 130)
#define C_LABEL GS_RGB(40, 190, 230)
#define C_SLOT GS_RGB(14, 14, 18)
#define C_SLOT_TICK GS_RGB(120, 124, 136)
#define C_CAP GS_RGB(214, 218, 228)
#define C_CAP_DK GS_RGB(70, 74, 86)
#define C_ARM GS_RGB(200, 204, 214)
#define C_ARM_DK GS_RGB(90, 94, 106)
#define C_HEAD GS_RGB(36, 36, 44)
#define C_HUD GS_RGB(22, 23, 30)
#define C_ACCENT GS_RGB(255, 155, 25)
#define C_INK GS_RGB(255, 255, 255)
#define C_DIM GS_RGB(150, 156, 176)
#define C_PANEL GS_RGB(18, 18, 28)

static int imin(int a, int b)
{
    return a < b ? a : b;
}

static int imax(int a, int b)
{
    return a > b ? a : b;
}

static int iabs(int a)
{
    return a < 0 ? -a : a;
}

static int scale(int value)
{
    int s = value * golf.view.sc / 256;
    return value > 0 && s < 1 ? 1 : s;
}

static int sx_of(int32_t wx_fix)
{
    return golf.view.ox +
           (int)((((int64_t)wx_fix * golf.view.sc) >> 8) + (GOLF_FIX / 2)) / GOLF_FIX;
}

static int sy_of(int32_t wy_fix)
{
    return golf.view.oy +
           (int)((((int64_t)wy_fix * golf.view.sc) >> 8) + (GOLF_FIX / 2)) / GOLF_FIX;
}

static int sxp(int px)
{
    return sx_of(px * GOLF_FIX);
}

static int syp(int py)
{
    return sy_of(py * GOLF_FIX);
}

static GolfRect rect_make(int x, int y, int w, int h)
{
    return (GolfRect){(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h};
}

static GolfRect rect_around(int cx, int cy, int r)
{
    return rect_make(cx - r, cy - r, 2 * r + 1, 2 * r + 1);
}

static GolfRect rect_clip(GolfRect r)
{
    int x0 = imax(r.x, 0);
    int y0 = imax(r.y, GOLF_HUD_H);
    int x1 = imin(r.x + r.w, GS_W);
    int y1 = imin(r.y + r.h, GS_H);
    if (x1 <= x0 || y1 <= y0) {
        return rect_make(0, 0, 0, 0);
    }
    return rect_make(x0, y0, x1 - x0, y1 - y0);
}

static GolfRect rect_union(GolfRect a, GolfRect b)
{
    if (a.w <= 0) {
        return b;
    }
    if (b.w <= 0) {
        return a;
    }
    int x0 = imin(a.x, b.x);
    int y0 = imin(a.y, b.y);
    int x1 = imax(a.x + a.w, b.x + b.w);
    int y1 = imax(a.y + a.h, b.y + b.h);
    return rect_make(x0, y0, x1 - x0, y1 - y0);
}

static bool rect_touch(GolfRect a, GolfRect b)
{
    return a.w > 0 && b.w > 0 && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h &&
           b.y < a.y + a.h;
}

static bool rect_near(GolfRect a, GolfRect b)
{
    return a.x - 6 < b.x + b.w && b.x - 6 < a.x + a.w && a.y - 6 < b.y + b.h && b.y - 6 < a.y + a.h;
}

static int area(GolfRect r)
{
    return r.w * r.h;
}

static GsColor tile_pixel(uint16_t cell, int lx, int ly, int wx, int wy)
{
    int kind = cell & 15;
    int f = cell >> 4;
    switch (kind) {
    case KIND_OUT:
        if (f != 0) {
            static const GsColor RAIL[3] = {C_RAIL_MID, C_RAIL_HI, C_RAIL_LO};
            if ((f & 1) && ly < 3) {
                return RAIL[ly];
            }
            if ((f & 4) && ly > 12) {
                return RAIL[15 - ly];
            }
            if ((f & 8) && lx < 3) {
                return RAIL[lx];
            }
            if ((f & 2) && lx > 12) {
                return RAIL[15 - lx];
            }
            if (((f & 16) && lx > 12 && ly < 3) || ((f & 32) && lx > 12 && ly > 12) ||
                ((f & 64) && lx < 3 && ly > 12) || ((f & 128) && lx < 3 && ly < 3)) {
                return C_RAIL_MID;
            }
        }
        return ((wx & 15) == 7 && (wy & 15) == 7) ? C_FLOOR_DOT : C_FLOOR;
    case KIND_WALL:
        if (((f & 1) && ly < 2) || ((f & 8) && lx < 2)) {
            return C_WALL_HI;
        }
        if (((f & 4) && ly > 13) || ((f & 2) && lx > 13)) {
            return C_WALL_LO;
        }
        if ((lx == 4 || lx == 11) && (ly == 4 || ly == 11)) {
            return C_RIVET;
        }
        return C_WALL;
    case KIND_SAND: {
        if (((f & 1) && ly == 0) || ((f & 4) && ly == 15) || ((f & 8) && lx == 0) ||
            ((f & 2) && lx == 15)) {
            return C_SAND_EDGE;
        }
        unsigned hash = ((unsigned)wx * 73u) ^ ((unsigned)wy * 151u) ^ ((unsigned)(wx + wy) * 7u);
        hash &= 31u;
        return hash == 0 ? C_SAND_DK : hash == 1 ? C_SAND_LT : C_SAND;
    }
    case KIND_WATER:
        if (((f & 1) && ly < 2) || ((f & 4) && ly > 13) || ((f & 8) && lx < 2) ||
            ((f & 2) && lx > 13)) {
            return C_WATER_EDGE;
        }
        if ((wy & 7) == 3 && ((wx + (wy >> 3) * 5) & 15) < 4) {
            return C_WATER_LT;
        }
        return C_WATER;
    case KIND_RAMP_N:
    case KIND_RAMP_E:
    case KIND_RAMP_S:
    case KIND_RAMP_W: {
        int along;
        int across;
        if (kind == KIND_RAMP_N) {
            along = ly;
            across = lx;
        } else if (kind == KIND_RAMP_S) {
            along = 15 - ly;
            across = lx;
        } else if (kind == KIND_RAMP_E) {
            along = 15 - lx;
            across = ly;
        } else {
            along = lx;
            across = ly;
        }
        int v = (along + iabs(across * 2 - 15) / 2) & 7;
        return v < 2 ? C_RAMP_LT : C_RAMP;
    }
    default:
        if (((f & 1) && ly < 2) || ((f & 8) && lx < 2) || ((f & 4) && ly > 14) ||
            ((f & 2) && lx > 14)) {
            return C_FELT_SHADOW;
        }
        if ((((unsigned)wx * 7u + (unsigned)wy * 13u + (unsigned)(wx >> 3) * 5u) & 63u) == 0) {
            return C_FELT_DOT;
        }
        return ((wx >> 4) & 1) ? C_FELT_A : C_FELT_B;
    }
}

static uint16_t cell_at(int tx, int ty)
{
    if (tx < 0 || ty < 0 || tx >= golf_course.w || ty >= golf_course.h) {
        return KIND_OUT;
    }
    return golf_course.cell[ty * GOLF_MAX_W + tx];
}

static int world_x(int sx)
{
    return golf.view.sc == 256 ? sx - golf.view.ox : golf.colmap[sx];
}

static int world_y(int sy)
{
    int d = sy - golf.view.oy;
    if (golf.view.sc == 256) {
        return d;
    }
    return d >= 0 ? d * 256 / golf.view.sc : -1 - (-d * 256 / golf.view.sc);
}

static void fill_background(int x, int y, int w, int h)
{
    GsColor *out = gs_buffer();
    bool normal = golf.view.sc == 256;
    for (int r = 0; r < h; r++) {
        int wy = world_y(y + r);
        int ty = wy >> 4;
        int ly = wy & 15;
        int c = 0;
        while (c < w) {
            int wx = world_x(x + c);
            uint16_t cell = cell_at(wx >> 4, ty);
            int run = normal ? imin(16 - (wx & 15), w - c) : 1;
            for (int i = 0; i < run; i++) {
                out[c + i] = tile_pixel(cell, (wx + i) & 15, ly, wx + i, wy);
            }
            c += run;
        }
        out += w;
    }
}

static void thick_line(int x0, int y0, int x1, int y1, int width, GsColor color)
{
    gs_line(x0, y0, x1, y1, color);
    if (width > 1) {
        if (iabs(x1 - x0) > iabs(y1 - y0)) {
            gs_line(x0, y0 + 1, x1, y1 + 1, color);
            if (width > 2) {
                gs_line(x0, y0 - 1, x1, y1 - 1, color);
            }
        } else {
            gs_line(x0 + 1, y0, x1 + 1, y1, color);
            if (width > 2) {
                gs_line(x0 - 1, y0, x1 - 1, y1, color);
            }
        }
    }
}

static GolfRect bumper_rect(const GolfObject *o)
{
    return rect_around(sxp(o->x), syp(o->y), scale(o->a) + 1);
}

static void draw_bumper(const GolfObject *o, bool flash)
{
    int cx = sxp(o->x);
    int cy = syp(o->y);
    int r = scale(o->a);
    if (golf.view.sc == 256 && o->a == 7) {
        gs_sprite(flash ? &BUMPER_HIT : &BUMPER, cx - 7, cy - 7);
        return;
    }
    gs_disc(cx + 1, cy + 1, r, C_SHADOW);
    gs_disc(cx, cy, r, C_BUMP_RIM);
    gs_disc(cx, cy, imax(r - 2, 1), flash ? C_BUMP_FLASH : C_BUMP_FACE);
    gs_disc(cx, cy, imax(r / 3, 1), C_BUMP_RIM);
}

static GolfRect platter_rect(const GolfObject *o)
{
    return rect_around(sxp(o->x), syp(o->y), scale(o->a) + 1);
}

static void draw_platter(const GolfObject *o, uint32_t tick)
{
    int cx = sxp(o->x);
    int cy = syp(o->y);
    int r = scale(o->a);
    uint16_t angle = golf_platter_angle(o, tick);
    gs_disc(cx, cy, r, C_SLOT);
    gs_disc(cx, cy, imax(r - 1, 1), C_VINYL);
    for (int g = r - 4; g > r / 3 + 2; g -= 4) {
        gs_circle(cx, cy, g, C_GROOVE);
    }
    int label = imax(r / 3, 2);
    int32_t s = golf_sin(angle);
    int32_t c = -golf_cos(angle);
    gs_line(cx + (int)((label + 2) * s >> 14), cy + (int)((label + 2) * c >> 14),
            cx + (int)((r - 3) * s >> 14), cy + (int)((r - 3) * c >> 14), C_SHINE);
    gs_line(cx - (int)((label + 2) * s >> 14), cy - (int)((label + 2) * c >> 14),
            cx - (int)((r - 3) * s >> 14), cy - (int)((r - 3) * c >> 14), C_SHINE);
    gs_disc(cx, cy, label, C_LABEL);
    gs_disc(cx + (int)((label - 2) * c >> 14), cy - (int)((label - 2) * s >> 14),
            imax(label / 4, 1), C_INK);
    gs_disc(cx, cy, 1, C_INK);
}

static GolfRect fader_slot_rect(const GolfObject *o)
{
    int len = scale(o->b + 6);
    int across = scale(2);
    int cx = sxp(o->x);
    int cy = syp(o->y);
    return o->a == 0 ? rect_make(cx - len, cy - across, 2 * len + 1, 2 * across + 1)
                     : rect_make(cx - across, cy - len, 2 * across + 1, 2 * len + 1);
}

static void draw_fader_slot(const GolfObject *o)
{
    GolfRect r = fader_slot_rect(o);
    gs_fill(r.x, r.y, r.w, r.h, C_SLOT);
    int step = imax(scale(8), 2);
    for (int i = 0; i * step <= scale(o->b + 6); i++) {
        if (o->a == 0) {
            gs_pixel(sxp(o->x) + i * step, r.y - 2, C_SLOT_TICK);
            gs_pixel(sxp(o->x) - i * step, r.y - 2, C_SLOT_TICK);
        } else {
            gs_pixel(r.x - 2, syp(o->y) + i * step, C_SLOT_TICK);
            gs_pixel(r.x - 2, syp(o->y) - i * step, C_SLOT_TICK);
        }
    }
}

static GolfRect fader_cap_rect(const GolfObject *o, uint32_t tick)
{
    int32_t x;
    int32_t y;
    golf_fader_at(o, tick, &x, &y);
    int hw = scale(o->a == 0 ? 5 : 8);
    int hh = scale(o->a == 0 ? 8 : 5);
    int cx = sx_of(x);
    int cy = sy_of(y);
    return rect_make(cx - hw, cy - hh, 2 * hw + 2, 2 * hh + 2);
}

static void draw_fader_cap(const GolfObject *o, uint32_t tick)
{
    GolfRect r = fader_cap_rect(o, tick);
    if (golf.view.sc == 256) {
        gs_sprite(o->a == 0 ? &CAP_H : &CAP_V, r.x, r.y);
        return;
    }
    gs_fill(r.x + 1, r.y + 1, r.w - 1, r.h - 1, C_SHADOW);
    gs_fill(r.x, r.y, r.w - 1, r.h - 1, C_CAP_DK);
    gs_fill(r.x + 1, r.y + 1, r.w - 3, r.h - 3, C_CAP);
    if (o->a == 0) {
        gs_fill(r.x + 1, r.y + (r.h - 1) / 2, r.w - 3, 1, C_CAP_DK);
        gs_fill(r.x + (r.w - 1) / 2, r.y + 1, 1, r.h - 3, C_INK);
    } else {
        gs_fill(r.x + (r.w - 1) / 2, r.y + 1, 1, r.h - 3, C_CAP_DK);
        gs_fill(r.x + 1, r.y + (r.h - 1) / 2, r.w - 3, 1, C_INK);
    }
}

static GolfRect arm_rect(const GolfObject *o, uint32_t tick)
{
    GolfArm arm;
    golf_arm_at(o, tick, &arm);
    int x0 = sx_of(arm.x0);
    int y0 = sy_of(arm.y0);
    int x1 = sx_of(arm.x1);
    int y1 = sy_of(arm.y1);
    int bx = x0 - (x1 - x0) * 10 / imax(o->a, 1);
    int by = y0 - (y1 - y0) * 10 / imax(o->a, 1);
    int pad = scale(7) + 1;
    int left = imin(imin(x0, x1), bx) - pad;
    int top = imin(imin(y0, y1), by) - pad;
    int right = imax(imax(x0, x1), bx) + pad;
    int bottom = imax(imax(y0, y1), by) + pad;
    return rect_make(left, top, right - left + 1, bottom - top + 1);
}

static void draw_arm(const GolfObject *o, uint32_t tick)
{
    GolfArm arm;
    golf_arm_at(o, tick, &arm);
    int x0 = sx_of(arm.x0);
    int y0 = sy_of(arm.y0);
    int x1 = sx_of(arm.x1);
    int y1 = sy_of(arm.y1);
    int bx = x0 - (x1 - x0) * 10 / imax(o->a, 1);
    int by = y0 - (y1 - y0) * 10 / imax(o->a, 1);
    int width = golf.view.sc == 256 ? 3 : 2;
    thick_line(x0 + 1, y0 + 2, x1 + 1, y1 + 2, width, C_SHADOW);
    gs_disc(x0, y0, scale(6), C_ARM_DK);
    gs_disc(x0, y0, scale(4), C_ARM);
    thick_line(bx, by, x1, y1, width, C_ARM);
    gs_line(bx, by, x1, y1, C_ARM_DK);
    gs_disc(bx, by, scale(5), C_ARM_DK);
    gs_disc(bx, by, imax(scale(3), 1), C_HEAD);
    gs_disc(x1, y1, scale(4), C_HEAD);
    gs_disc(x1, y1, imax(scale(2), 1), C_ACCENT);
    gs_disc(x0, y0, imax(scale(1), 1), C_HEAD);
}

static GolfRect object_rect(int i, uint32_t tick)
{
    const GolfObject *o = &golf_course.hole->object[i];
    switch (o->type) {
    case OBJ_BUMPER:
        return bumper_rect(o);
    case OBJ_PLATTER:
        return platter_rect(o);
    case OBJ_FADER:
        return fader_cap_rect(o, tick);
    default:
        return arm_rect(o, tick);
    }
}

static uint32_t object_key(int i, uint32_t tick)
{
    const GolfObject *o = &golf_course.hole->object[i];
    switch (o->type) {
    case OBJ_BUMPER:
        return golf.flash[i] > 0;
    case OBJ_PLATTER:
        return (uint32_t)golf_platter_angle(o, tick) >> 9;
    case OBJ_FADER: {
        int32_t x;
        int32_t y;
        golf_fader_at(o, tick, &x, &y);
        return (uint32_t)(x >> 10) * 4096u + (uint32_t)(y >> 10);
    }
    default: {
        GolfArm arm;
        golf_arm_at(o, tick, &arm);
        return arm.angle >> 6;
    }
    }
}

static int ball_px_r(void)
{
    return golf.view.sc == 256 ? GOLF_BALL_R : imax(2, scale(GOLF_BALL_R));
}

static bool ball_visible(void)
{
    return golf.mode != MODE_TITLE && golf.mode != MODE_CARD && golf.mode != MODE_FINAL &&
           golf.mode != MODE_PEEK && !(golf.mode == MODE_SINK && golf.sink >= 8) &&
           !(golf.mode == MODE_SPLASH && golf.timer > 6);
}

static GolfRect ball_rect(void)
{
    if (!ball_visible()) {
        return rect_make(0, 0, 0, 0);
    }
    return rect_around(sx_of(golf.ball.x), sy_of(golf.ball.y), ball_px_r() + 2);
}

static void draw_ball(void)
{
    int cx = sx_of(golf.ball.x);
    int cy = sy_of(golf.ball.y);
    int r = ball_px_r();
    if (golf.mode == MODE_SINK) {
        r = imax(r - golf.sink / 2, 0);
        gs_disc(cx, cy, r, C_BALL_SHADE);
        return;
    }
    if (golf.mode == MODE_SPLASH) {
        gs_circle(cx, cy, r + golf.timer / 2, C_WATER_LT);
        return;
    }
    if (golf.view.sc == 256) {
        gs_sprite(&BALL, cx - 4, cy - 4);
        return;
    }
    gs_disc(cx + 1, cy + 1, r, C_SHADOW);
    gs_disc(cx, cy, r, C_BALL_SHADE);
    gs_disc(cx - 1, cy - 1, imax(r - 1, 1), C_BALL);
    if (golf.overview) {
        gs_circle(cx, cy, r + 2, C_ACCENT);
    }
}

static bool aim_visible(void)
{
    return golf.mode == MODE_AIM || golf.mode == MODE_CHARGE;
}

static int aim_length(void)
{
    return golf.mode == MODE_CHARGE ? 18 + golf.power * 54 / GOLF_POWER_MAX : 44;
}

static void aim_tip(int len, int *x, int *y)
{
    *x = sx_of(golf.ball.x + ((len * GOLF_FIX * golf_sin(golf.aim)) >> 14));
    *y = sy_of(golf.ball.y - ((len * GOLF_FIX * golf_cos(golf.aim)) >> 14));
}

static GolfRect aim_rect(void)
{
    if (!aim_visible()) {
        return rect_make(0, 0, 0, 0);
    }
    int bx = sx_of(golf.ball.x);
    int by = sy_of(golf.ball.y);
    int tx;
    int ty;
    aim_tip(aim_length() + 2, &tx, &ty);
    int left = imin(bx, tx) - 7;
    int top = imin(by, ty) - 7;
    return rect_make(left, top, iabs(tx - bx) + 15, iabs(ty - by) + 15);
}

static GsColor aim_color(void)
{
    if (golf.mode != MODE_CHARGE) {
        return GS_RGB(255, 206, 30);
    }
    if (golf.power < 500) {
        return GS_RGB(255, 236, 90);
    }
    return golf.power < 820 ? C_ACCENT : GS_RGB(255, 70, 60);
}

static void draw_aim(void)
{
    int len = aim_length();
    GsColor color = aim_color();
    for (int d = 7; d <= len - 4; d += 6) {
        int x;
        int y;
        aim_tip(d, &x, &y);
        gs_fill(x - 1, y - 1, 2, 2, color);
    }
    int tx;
    int ty;
    aim_tip(len + 2, &tx, &ty);
    for (int side = -1; side <= 1; side += 2) {
        uint16_t back = (uint16_t)(golf.aim + 32768u + (uint16_t)(side * 5000));
        int x = tx + (int)((7 * golf_sin(back)) >> 14);
        int y = ty - (int)((7 * golf_cos(back)) >> 14);
        thick_line(tx, ty, x, y, 2, color);
    }
}

enum {
    METER_X = 224,
    METER_Y = 150,
    METER_W = 12,
    METER_H = 104,
    METER_SEGMENTS = 20
};

static GolfRect meter_rect(void)
{
    return golf.mode == MODE_CHARGE ? rect_make(METER_X, METER_Y, METER_W, METER_H)
                                    : rect_make(0, 0, 0, 0);
}

static void draw_meter(void)
{
    gs_fill(METER_X, METER_Y, METER_W, METER_H, C_RAIL_LO);
    gs_fill(METER_X + 1, METER_Y + 1, METER_W - 2, METER_H - 2, C_PANEL);
    int lit = golf.power * METER_SEGMENTS / GOLF_POWER_MAX;
    for (int i = 0; i < METER_SEGMENTS; i++) {
        GsColor on = i < 12   ? GS_RGB(60, 230, 90)
                     : i < 16 ? GS_RGB(250, 220, 50)
                              : GS_RGB(255, 60, 50);
        GsColor off = i < 12   ? GS_RGB(20, 60, 30)
                      : i < 16 ? GS_RGB(66, 58, 16)
                               : GS_RGB(70, 20, 18);
        gs_fill(METER_X + 2, METER_Y + METER_H - 2 - (i + 1) * 5 + 1, METER_W - 4, 4,
                i < lit ? on : off);
    }
}

static GolfRect popup_rect(void)
{
    if (golf.popup == NULL) {
        return rect_make(0, 0, 0, 0);
    }
    return rect_make(20, 120, 200, golf.popup2 != NULL ? 64 : 44);
}

static void draw_popup(void)
{
    GolfRect r = popup_rect();
    gs_fill(r.x, r.y, r.w, r.h, golf.popup_color);
    gs_fill(r.x + 2, r.y + 2, r.w - 4, r.h - 4, C_PANEL);
    int font = gs_text_width(golf.popup, GS_FONT_BIG_2X) > r.w - 8 ? GS_FONT_BIG : GS_FONT_BIG_2X;
    int ty = font == GS_FONT_BIG ? r.y + 12 : r.y + 6;
    gs_text(r.x + (r.w - gs_text_width(golf.popup, font)) / 2, ty, golf.popup, font,
            golf.popup_color, GS_NONE);
    if (golf.popup2 != NULL) {
        gs_text(r.x + (r.w - gs_text_width(golf.popup2, GS_FONT_SMALL)) / 2, r.y + 42, golf.popup2,
                GS_FONT_SMALL, C_INK, GS_NONE);
    }
}

static void draw_tee_cup(void)
{
    int tx = sxp(golf_course.tee_x);
    int ty = syp(golf_course.tee_y);
    if (golf.view.sc == 256) {
        gs_sprite(&TEE, tx - 8, ty - 8);
        gs_sprite(&CUP, sxp(golf_course.cup_x) - 8, syp(golf_course.cup_y) - 8);
        return;
    }
    gs_disc(tx, ty, scale(7), C_TEE);
    gs_circle(tx, ty, scale(7), C_TEE_RING);
    gs_circle(tx, ty, scale(4), C_GROOVE);
    int cx = sxp(golf_course.cup_x);
    int cy = syp(golf_course.cup_y);
    gs_disc(cx, cy, scale(GOLF_CUP_R + 1), C_CUP_RIM);
    gs_disc(cx, cy, scale(GOLF_CUP_R), C_CUP);
}

static GolfRect flag_rect(void)
{
    int cx = sxp(golf_course.cup_x);
    int cy = syp(golf_course.cup_y);
    return rect_make(cx - 1, cy - scale(24), scale(12) + 2, scale(24) + 1);
}

static void draw_flag(void)
{
    if (golf.mode == MODE_SINK && golf.sink >= 8) {
        return;
    }
    int cx = sxp(golf_course.cup_x);
    int cy = syp(golf_course.cup_y);
    if (golf.view.sc == 256) {
        gs_sprite(&FLAG, cx - 1, cy - 23);
        return;
    }
    int top = cy - scale(22);
    gs_line(cx + 1, cy, cx + 1, top + 1, C_SHADOW);
    gs_line(cx, cy - 1, cx, top, C_POLE);
    int h = scale(8);
    for (int i = 0; i <= h; i++) {
        int w = (h - iabs(2 * i - h)) * scale(10) / imax(h, 1);
        gs_fill(cx + 1, top + i, w, 1, C_FLAG);
    }
}

static void draw_overlays(GolfRect box)
{
    const GolfHole *hole = golf_course.hole;
    uint32_t tick = golf.ball.tick;
    draw_tee_cup();
    for (int i = 0; i < hole->objects; i++) {
        const GolfObject *o = &hole->object[i];
        if (o->type == OBJ_PLATTER && rect_touch(box, platter_rect(o))) {
            draw_platter(o, tick);
        } else if (o->type == OBJ_FADER && rect_touch(box, fader_slot_rect(o))) {
            draw_fader_slot(o);
        }
    }
    for (int i = 0; i < hole->objects; i++) {
        const GolfObject *o = &hole->object[i];
        if (o->type == OBJ_BUMPER && rect_touch(box, bumper_rect(o))) {
            draw_bumper(o, golf.flash[i] > 0);
        } else if (o->type == OBJ_FADER && rect_touch(box, fader_cap_rect(o, tick))) {
            draw_fader_cap(o, tick);
        }
    }
    if (rect_touch(box, ball_rect())) {
        draw_ball();
    }
    for (int i = 0; i < hole->objects; i++) {
        const GolfObject *o = &hole->object[i];
        if (o->type == OBJ_TONEARM && rect_touch(box, arm_rect(o, tick))) {
            draw_arm(o, tick);
        }
    }
    if (rect_touch(box, flag_rect())) {
        draw_flag();
    }
    if (aim_visible() && rect_touch(box, aim_rect())) {
        draw_aim();
    }
    if (rect_touch(box, meter_rect())) {
        draw_meter();
    }
    if (rect_touch(box, popup_rect())) {
        draw_popup();
    }
}

static void render_region(GolfRect region)
{
    region = rect_clip(region);
    if (region.w <= 0) {
        return;
    }
    GolfRect popup = popup_rect();
    if (rect_touch(region, popup)) {
        int x0 = imin(region.x, popup.x);
        int x1 = imax(region.x + region.w, popup.x + popup.w);
        region.x = (int16_t)x0;
        region.w = (int16_t)(x1 - x0);
    }
    int rows = GS_BOX_PIXELS / region.w;
    for (int top = region.y; top < region.y + region.h; top += rows) {
        int h = imin(rows, region.y + region.h - top);
        GolfRect box = rect_make(region.x, top, region.w, h);
        fill_background(box.x, box.y, box.w, box.h);
        if (gs_begin(box.x, box.y, box.w, box.h, GS_NONE)) {
            draw_overlays(box);
            gs_end();
        }
        golf.pixels_drawn += (uint32_t)(box.w * box.h);
    }
}

static GolfRect item_rect(int item, uint32_t *key)
{
    *key = 0;
    switch (item) {
    case ITEM_BALL:
        *key = (uint32_t)golf.mode * 7919u + (uint32_t)golf.sink * 31u + (uint32_t)golf.timer;
        if (golf.mode != MODE_SINK && golf.mode != MODE_SPLASH) {
            *key = 0;
        }
        return ball_rect();
    case ITEM_AIM:
        *key =
            (uint32_t)golf.aim + (uint32_t)golf.power * 65536u + (uint32_t)golf.mode * 0x10000000u;
        return aim_rect();
    case ITEM_METER:
        *key = (uint32_t)golf.power * METER_SEGMENTS / GOLF_POWER_MAX;
        return meter_rect();
    case ITEM_POPUP:
        *key = (uint32_t)(uintptr_t)golf.popup ^ (uint32_t)(uintptr_t)golf.popup2;
        return popup_rect();
    default: {
        int i = item - ITEM_OBJECT;
        if (i >= golf_course.hole->objects) {
            return rect_make(0, 0, 0, 0);
        }
        *key = object_key(i, golf.ball.tick);
        return object_rect(i, golf.ball.tick);
    }
    }
}

static void dirty_add(GolfRect r)
{
    r = rect_clip(r);
    if (r.w <= 0) {
        return;
    }
    for (int i = 0; i < golf.dirty_count; i++) {
        if (rect_near(golf.dirty[i], r) &&
            area(rect_union(golf.dirty[i], r)) <= area(golf.dirty[i]) + area(r) + 256) {
            GolfRect joined = rect_union(golf.dirty[i], r);
            golf.dirty[i] = golf.dirty[--golf.dirty_count];
            dirty_add(joined);
            return;
        }
    }
    if (golf.dirty_count == GOLF_DIRTY_MAX) {
        int best = 0;
        int cost = 0x7FFFFFFF;
        for (int i = 0; i < golf.dirty_count; i++) {
            int grow = area(rect_union(golf.dirty[i], r)) - area(golf.dirty[i]);
            if (grow < cost) {
                cost = grow;
                best = i;
            }
        }
        GolfRect joined = rect_union(golf.dirty[best], r);
        golf.dirty[best] = golf.dirty[--golf.dirty_count];
        dirty_add(joined);
        return;
    }
    golf.dirty[golf.dirty_count++] = r;
}

static bool same_rect(GolfRect a, GolfRect b)
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

static bool same_view(GolfView a, GolfView b)
{
    return a.ox == b.ox && a.oy == b.oy && a.sc == b.sc;
}

void golf_view_update(void)
{
    int ww = golf_course.w * GOLF_TILE;
    int wh = golf_course.h * GOLF_TILE;
    if (golf.overview) {
        int sc = imin((GOLF_VIEW_W - 8) * 256 / ww, (GOLF_VIEW_H - 8) * 256 / wh);
        sc = imin(sc, 256);
        golf.view.sc = sc;
        golf.view.ox = (GOLF_VIEW_W - ww * sc / 256) / 2;
        golf.view.oy = GOLF_HUD_H + (GOLF_VIEW_H - wh * sc / 256) / 2;
    } else {
        golf.view.sc = 256;
        golf.view.ox = -golf.cam_x;
        golf.view.oy = GOLF_HUD_H - golf.cam_y;
    }
    if (golf.view.sc != 256) {
        for (int x = 0; x < GS_W; x++) {
            int d = x - golf.view.ox;
            golf.colmap[x] =
                (int16_t)(d >= 0 ? d * 256 / golf.view.sc : -1 - (-d * 256 / golf.view.sc));
        }
    }
}

void golf_render_full(void)
{
    golf_view_update();
    golf.dirty_count = 0;
    for (int item = 0; item < ITEM_COUNT; item++) {
        golf.drawn[item] = item_rect(item, &golf.key[item]);
    }
    render_region(rect_make(0, GOLF_HUD_H, GOLF_VIEW_W, GOLF_VIEW_H));
    golf.drawn_view = golf.view;
    golf.view_valid = true;
    golf.full = false;
}

void golf_render_dirty(void)
{
    golf_view_update();
    if (golf.full || !golf.view_valid || !same_view(golf.view, golf.drawn_view)) {
        golf_render_full();
        return;
    }
    golf.dirty_count = 0;
    for (int item = 0; item < ITEM_COUNT; item++) {
        uint32_t key;
        GolfRect now = item_rect(item, &key);
        if (!same_rect(now, golf.drawn[item]) || key != golf.key[item]) {
            dirty_add(golf.drawn[item]);
            dirty_add(now);
            golf.drawn[item] = now;
            golf.key[item] = key;
        }
    }
    for (int i = 0; i < golf.dirty_count; i++) {
        render_region(golf.dirty[i]);
    }
}

static void number(char *out, int value)
{
    char digits[8];
    int count = 0;
    if (value < 0) {
        *out++ = '-';
        value = -value;
    }
    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0 && count < 7);
    while (count > 0) {
        *out++ = digits[--count];
    }
    *out = '\0';
}

static char *append(char *out, const char *text)
{
    while (*text != '\0') {
        *out++ = *text++;
    }
    *out = '\0';
    return out;
}

static char *append_number(char *out, int value)
{
    number(out, value);
    while (*out != '\0') {
        out++;
    }
    return out;
}

static char *append_relative(char *out, int value)
{
    if (value == 0) {
        return append(out, "E");
    }
    if (value > 0) {
        out = append(out, "+");
    }
    return append_number(out, value);
}

void golf_draw_hud(void)
{
    char text[32];
    if (!gs_begin(0, 0, GS_W, GOLF_HUD_H, C_HUD)) {
        return;
    }
    gs_fill(0, GOLF_HUD_H - 1, GS_W, 1, C_ACCENT);
    char *p = append_number(text, golf.hole + 1);
    p = append(p, " ");
    append(p, golf_hole_name(golf.hole));
    gs_text(4, 1, text, GS_FONT_SMALL, C_INK, GS_NONE);
    p = append(text, "Par ");
    append_number(p, golf_holes[golf.hole].par);
    gs_text(126, 1, text, GS_FONT_SMALL, C_DIM, GS_NONE);
    p = append(text, gs_tr("Shot ", "Colpo "));
    append_number(p, golf.shots);
    gs_text(GS_W - 4 - gs_text_width(text, GS_FONT_SMALL), 1, text, GS_FONT_SMALL, C_ACCENT,
            GS_NONE);
    gs_end();
    golf.hud = false;
}

int golf_total(int holes)
{
    int total = 0;
    for (int i = 0; i < holes; i++) {
        total += golf.strokes[i];
    }
    return total;
}

int golf_par_total(int holes)
{
    int total = 0;
    for (int i = 0; i < holes; i++) {
        total += golf_holes[i].par;
    }
    return total;
}

static GsColor score_color(int strokes, int par)
{
    if (strokes < par) {
        return GS_RGB(90, 230, 120);
    }
    return strokes == par ? C_INK : strokes == par + 1 ? C_ACCENT : GS_RGB(255, 90, 80);
}

void golf_draw_card(void)
{
    char text[40];
    gs_clear(C_PANEL);
    int played = golf.mode == MODE_PEEK ? golf.hole : golf.hole + 1;
    if (golf.mode == MODE_CARD || golf.mode == MODE_FINAL) {
        int strokes = golf.strokes[golf.hole];
        int par = golf_holes[golf.hole].par;
        const char *word = strokes >= GOLF_MAX_STROKES ? gs_tr("Picked up", "Raccolta")
                                                       : golf_score_word(strokes, par);
        GsColor color = score_color(strokes, par);
        if (golf.mode == MODE_FINAL) {
            word = golf.new_best ? gs_tr("New best!", "Nuovo record!")
                                 : gs_tr("Round over", "Giro finito");
            color = C_ACCENT;
        }
        int font = gs_text_width(word, GS_FONT_BIG_2X) > GS_W - 8 ? GS_FONT_BIG : GS_FONT_BIG_2X;
        gs_text_center(font == GS_FONT_BIG ? 16 : 8, word, font, color, C_PANEL);
    } else {
        gs_text_center(8, gs_tr("Scorecard", "Segnapunti"), GS_FONT_BIG_2X, C_ACCENT, C_PANEL);
    }
    gs_fill(12, 48, GS_W - 24, 1, C_ACCENT);
    gs_text(14, 52, gs_tr("Hole", "Buca"), GS_FONT_SMALL, C_DIM, C_PANEL);
    gs_text(150, 52, "Par", GS_FONT_SMALL, C_DIM, C_PANEL);
    gs_text(188, 52, gs_tr("Shots", "Colpi"), GS_FONT_SMALL, C_DIM, C_PANEL);
    for (int i = 0; i < GOLF_HOLES; i++) {
        int y = 72 + i * 20;
        GsColor bg = i == golf.hole ? GS_RGB(40, 34, 20) : C_PANEL;
        gs_fill(10, y - 2, GS_W - 20, 19, bg);
        char *p = append_number(text, i + 1);
        p = append(p, "  ");
        append(p, golf_hole_name(i));
        gs_text(14, y, text, GS_FONT_SMALL, i < played ? C_INK : C_DIM, bg);
        number(text, golf_holes[i].par);
        gs_text(156, y, text, GS_FONT_SMALL, C_DIM, bg);
        if (i < played) {
            number(text, golf.strokes[i]);
            gs_text(200, y, text, GS_FONT_SMALL, score_color(golf.strokes[i], golf_holes[i].par),
                    bg);
        } else {
            gs_text(200, y, "-", GS_FONT_SMALL, C_DIM, bg);
        }
    }
    gs_fill(12, 252, GS_W - 24, 1, C_ACCENT);
    int total = golf_total(played);
    char *p = append(text, gs_tr("Total ", "Totale "));
    p = append_number(p, total);
    p = append(p, "  (");
    p = append_relative(p, total - golf_par_total(played));
    append(p, ")");
    gs_text_center(258, text, GS_FONT_BIG, C_INK, C_PANEL);
    if (golf.save.best_total != 0) {
        p = append(text, golf.new_best ? gs_tr("New best! ", "Nuovo record! ")
                                       : gs_tr("Best round ", "Miglior giro "));
        p = append_number(p, golf.save.best_total);
        p = append(p, " (");
        p = append_relative(p, golf.save.best_total - golf_par_total(GOLF_HOLES));
        append(p, ")");
        gs_text_center(280, text, GS_FONT_SMALL, golf.new_best ? C_ACCENT : C_DIM, C_PANEL);
    }
    const char *hint = golf.mode == MODE_FINAL ? gs_tr("OK: new round", "OK: nuovo giro")
                       : golf.mode == MODE_PEEK
                           ? gs_tr("Any key: back to the hole", "Un tasto: torna alla buca")
                           : gs_tr("OK: next hole", "OK: prossima buca");
    gs_text_center(300, hint, GS_FONT_SMALL, C_DIM, C_PANEL);
}

enum {
    TITLE_CX = 120,
    TITLE_CY = 150,
    TITLE_R = 52
};

static const GolfObject TITLE_PLATTER = {OBJ_PLATTER, 0, 0, TITLE_R, 0, 0, 180};

void golf_draw_title_spin(void)
{
    GolfView saved = golf.view;
    golf.view = (GolfView){TITLE_CX, TITLE_CY, 256};
    int left = TITLE_CX - TITLE_R - 1;
    int size = 2 * TITLE_R + 3;
    for (int y = TITLE_CY - TITLE_R - 1; y < TITLE_CY + TITLE_R + 2; y += 32) {
        if (gs_begin(left, y, size, imin(32, TITLE_CY + TITLE_R + 2 - y), C_PANEL)) {
            draw_platter(&TITLE_PLATTER, gs_frame() * 4u);
            gs_end();
        }
    }
    golf.view = saved;
}

void golf_draw_title(void)
{
    char text[40];
    gs_clear(C_PANEL);
    gs_sprite(&LOGO_MINIGOLF, (GS_W - LOGO_MINIGOLF.w) / 2, 26);
    gs_sprite(&LOGO_DJ, (GS_W - LOGO_DJ.w) / 2, 56);
    golf_draw_title_spin();
    bool resume = golf.save.round_hole != 0;
    const char *items[2] = {gs_tr("New round", "Nuovo giro"), NULL};
    if (resume) {
        char *p = append(text, gs_tr("Continue: hole ", "Continua: buca "));
        append_number(p, golf.save.round_hole);
        items[1] = text;
    }
    for (int i = 0; i < (resume ? 2 : 1); i++) {
        int y = 214 + i * 24;
        bool on = golf.menu == i;
        gs_fill(40, y - 3, GS_W - 80, 21, on ? C_ACCENT : C_PANEL);
        gs_text_center(y, items[i], GS_FONT_SMALL, on ? C_PANEL : C_DIM, on ? C_ACCENT : C_PANEL);
    }
    if (golf.save.best_total != 0) {
        char *p = append(text, gs_tr("Best round ", "Miglior giro "));
        p = append_number(p, golf.save.best_total);
        p = append(p, " (");
        p = append_relative(p, golf.save.best_total - golf_par_total(GOLF_HOLES));
        append(p, ")");
        gs_text_center(266, text, GS_FONT_SMALL, C_DIM, C_PANEL);
    }
    gs_text_center(286, gs_tr("Wheel aim, hold OK putt", "Rotella mira, tieni OK e tira"),
                   GS_FONT_SMALL, C_DIM, C_PANEL);
    gs_text_center(302, gs_tr("VOL+ map, VOL- scores", "VOL+ mappa, VOL- punti"), GS_FONT_SMALL,
                   C_DIM, C_PANEL);
}

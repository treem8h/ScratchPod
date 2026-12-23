#include <stddef.h>

#include "golf_internal.h"

enum {
    FELT_DAMP = 180,
    FELT_DECEL = 3,
    SAND_DAMP = 1800,
    SAND_DECEL = 10,
    RAMP_ACCEL = 9,
    CUP_PULL = 7,
    CUP_PULL_R = 9,
    CUP_CAPTURE = 1100,
    SLOW_SPEED = 24,
    SLOW_STEPS = 90,
    MAX_STEPS = 3600,
    WALL_E = 184,
    BUMPER_E = 282,
    BUMPER_KICK = 900,
    ARM_E = 200,
    FADER_E = 200,
    ARM_R = 3,
    HEAD_R = 4,
    WEIGHT_R = 5,
    WEIGHT_BACK = 10,
    PIVOT_R = 6,
    FADER_ALONG = 5,
    FADER_ACROSS = 8,
    SPEED_LIMIT = 3200
};

static const int16_t SIN_Q14[257] = {
    0,     101,   201,   302,   402,   503,   603,   704,   804,   904,   1005,  1105,  1205,
    1306,  1406,  1506,  1606,  1706,  1806,  1906,  2006,  2105,  2205,  2305,  2404,  2503,
    2603,  2702,  2801,  2900,  2999,  3098,  3196,  3295,  3393,  3492,  3590,  3688,  3786,
    3883,  3981,  4078,  4176,  4273,  4370,  4467,  4563,  4660,  4756,  4852,  4948,  5044,
    5139,  5235,  5330,  5425,  5520,  5614,  5708,  5803,  5897,  5990,  6084,  6177,  6270,
    6363,  6455,  6547,  6639,  6731,  6823,  6914,  7005,  7096,  7186,  7276,  7366,  7456,
    7545,  7635,  7723,  7812,  7900,  7988,  8076,  8163,  8250,  8337,  8423,  8509,  8595,
    8680,  8765,  8850,  8935,  9019,  9102,  9186,  9269,  9352,  9434,  9516,  9598,  9679,
    9760,  9841,  9921,  10001, 10080, 10159, 10238, 10316, 10394, 10471, 10549, 10625, 10702,
    10778, 10853, 10928, 11003, 11077, 11151, 11224, 11297, 11370, 11442, 11514, 11585, 11656,
    11727, 11797, 11866, 11935, 12004, 12072, 12140, 12207, 12274, 12340, 12406, 12472, 12537,
    12601, 12665, 12729, 12792, 12854, 12916, 12978, 13039, 13100, 13160, 13219, 13279, 13337,
    13395, 13453, 13510, 13567, 13623, 13678, 13733, 13788, 13842, 13896, 13949, 14001, 14053,
    14104, 14155, 14206, 14256, 14305, 14354, 14402, 14449, 14497, 14543, 14589, 14635, 14680,
    14724, 14768, 14811, 14854, 14896, 14937, 14978, 15019, 15059, 15098, 15137, 15175, 15213,
    15250, 15286, 15322, 15357, 15392, 15426, 15460, 15493, 15525, 15557, 15588, 15619, 15649,
    15679, 15707, 15736, 15763, 15791, 15817, 15843, 15868, 15893, 15917, 15941, 15964, 15986,
    16008, 16029, 16049, 16069, 16088, 16107, 16125, 16143, 16160, 16176, 16192, 16207, 16221,
    16235, 16248, 16261, 16273, 16284, 16295, 16305, 16315, 16324, 16332, 16340, 16347, 16353,
    16359, 16364, 16369, 16373, 16376, 16379, 16381, 16383, 16384, 16384,
};

GolfCourse golf_course;

static int32_t abs32(int32_t value)
{
    return value < 0 ? -value : value;
}

static int32_t clamp32(int32_t value, int32_t low, int32_t high)
{
    return value < low ? low : value > high ? high : value;
}

static int32_t quarter(uint32_t index, uint32_t frac)
{
    int32_t a = SIN_Q14[index];
    int32_t b = SIN_Q14[index + 1u];
    return a + (((b - a) * (int32_t)frac) >> 6);
}

int32_t golf_sin(uint32_t angle)
{
    uint32_t a = angle & 0xFFFFu;
    uint32_t index = (a >> 6) & 255u;
    uint32_t frac = a & 63u;
    switch (a >> 14) {
    case 0:
        return quarter(index, frac);
    case 1:
        return quarter(255u - index, 63u - frac);
    case 2:
        return -quarter(index, frac);
    default:
        return -quarter(255u - index, 63u - frac);
    }
}

int32_t golf_cos(uint32_t angle)
{
    return golf_sin(angle + 16384u);
}

uint32_t golf_isqrt(uint32_t value)
{
    uint32_t root = 0;
    uint32_t bit = 1u << 30;
    while (bit > value) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (value >= root + bit) {
            value -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

static GolfKind kind_of(char c)
{
    switch (c) {
    case '#':
        return KIND_WALL;
    case 's':
        return KIND_SAND;
    case 'w':
        return KIND_WATER;
    case '^':
        return KIND_RAMP_N;
    case '>':
        return KIND_RAMP_E;
    case 'v':
        return KIND_RAMP_S;
    case '<':
        return KIND_RAMP_W;
    case '.':
    case 'T':
    case 'H':
        return KIND_FELT;
    default:
        return KIND_OUT;
    }
}

GolfKind golf_kind_at(const GolfCourse *course, int tx, int ty)
{
    if (tx < 0 || ty < 0 || tx >= course->w || ty >= course->h) {
        return KIND_OUT;
    }
    return (GolfKind)(course->cell[ty * GOLF_MAX_W + tx] & 15u);
}

bool golf_solid(const GolfCourse *course, int tx, int ty)
{
    GolfKind kind = golf_kind_at(course, tx, ty);
    return kind == KIND_OUT || kind == KIND_WALL;
}

static int kind_class(GolfKind kind)
{
    if (kind == KIND_OUT || kind == KIND_WALL) {
        return 0;
    }
    if (kind == KIND_SAND || kind == KIND_WATER) {
        return (int)kind;
    }
    return 1;
}

void golf_load_course(GolfCourse *course, const GolfHole *hole)
{
    static const int8_t DX[8] = {0, 1, 0, -1, 1, 1, -1, -1};
    static const int8_t DY[8] = {-1, 0, 1, 0, -1, 1, 1, -1};
    course->hole = hole;
    course->w = hole->w;
    course->h = hole->h;
    for (int i = 0; i < GOLF_MAX_W * GOLF_MAX_H; i++) {
        course->cell[i] = KIND_OUT;
    }
    for (int y = 0; y < hole->h; y++) {
        for (int x = 0; x < hole->w; x++) {
            char c = hole->grid[y * hole->w + x];
            int px = x * GOLF_TILE + GOLF_TILE / 2;
            int py = y * GOLF_TILE + GOLF_TILE / 2;
            if (c == 'T') {
                course->tee_x = px;
                course->tee_y = py;
            } else if (c == 'H') {
                course->cup_x = px;
                course->cup_y = py;
            }
            course->cell[y * GOLF_MAX_W + x] = (uint16_t)kind_of(c);
        }
    }
    for (int y = 0; y < hole->h; y++) {
        for (int x = 0; x < hole->w; x++) {
            GolfKind kind = golf_kind_at(course, x, y);
            int mine = kind_class(kind);
            uint16_t flags = 0;
            for (int d = 0; d < 8; d++) {
                GolfKind other = golf_kind_at(course, x + DX[d], y + DY[d]);
                bool differs = mine == 0 ? kind_class(other) != 0 : kind_class(other) != mine;
                if (kind == KIND_FELT || kind >= KIND_RAMP_N) {
                    differs = kind_class(other) == 0;
                }
                if (differs) {
                    flags = (uint16_t)(flags | (1u << d));
                }
            }
            course->cell[y * GOLF_MAX_W + x] = (uint16_t)((unsigned)kind | ((unsigned)flags << 4));
        }
    }
}

void golf_ball_place(GolfBall *ball, int px, int py, uint32_t tick)
{
    *ball = (GolfBall){.x = px * GOLF_FIX, .y = py * GOLF_FIX, .tick = tick};
}

void golf_ball_putt(GolfBall *ball, uint16_t angle, int power)
{
    power = power < 0 ? 0 : power > GOLF_POWER_MAX ? GOLF_POWER_MAX : power;
    int32_t speed = GOLF_SPEED_MIN + (GOLF_SPEED_MAX - GOLF_SPEED_MIN) * power / GOLF_POWER_MAX;
    ball->vx = (speed * golf_sin(angle)) >> 14;
    ball->vy = -((speed * golf_cos(angle)) >> 14);
    ball->moving = true;
    ball->slow = 0;
    ball->steps = 0;
}

int32_t golf_speed(const GolfBall *ball)
{
    return (int32_t)golf_isqrt((uint32_t)(ball->vx * ball->vx + ball->vy * ball->vy));
}

int golf_power_at(int frames)
{
    int phase = frames % 54;
    return phase <= 27 ? phase * GOLF_POWER_MAX / 27 : (54 - phase) * GOLF_POWER_MAX / 27;
}

const char *golf_score_word(int strokes, int par)
{
    static const char *const WORDS[] = {"Condor!", "Albatross!", "Eagle!",       "Birdie!",
                                        "Par",     "Bogey",      "Double bogey", "Triple bogey"};
    if (strokes == 1) {
        return gs_tr("Hole in one!", "Buca in uno!");
    }
    int diff = strokes - par + 4;
    if (diff < 0) {
        diff = 0;
    }
    return diff < 8 ? WORDS[diff] : gs_tr("Keep spinning", "Continua a girare");
}

static uint32_t phase_of(const GolfObject *object, uint32_t tick)
{
    return (uint32_t)((int32_t)tick * object->speed) + (uint32_t)(uint16_t)object->c;
}

void golf_fader_at(const GolfObject *object, uint32_t tick, int32_t *x, int32_t *y)
{
    int32_t offset = (object->b * GOLF_FIX * golf_sin(phase_of(object, tick))) >> 14;
    *x = object->x * GOLF_FIX + (object->a == 0 ? offset : 0);
    *y = object->y * GOLF_FIX + (object->a == 0 ? 0 : offset);
}

void golf_arm_at(const GolfObject *object, uint32_t tick, GolfArm *arm)
{
    uint32_t angle;
    if (object->c == 0) {
        angle = (uint32_t)(uint16_t)object->b + (uint32_t)((int32_t)tick * object->speed);
    } else {
        int32_t swing = (object->c * golf_sin((uint32_t)((int32_t)tick * object->speed))) >> 14;
        angle = (uint32_t)((int32_t)(uint16_t)object->b + swing);
    }
    arm->angle = (uint16_t)angle;
    int32_t sx = golf_sin(angle);
    int32_t cy = -golf_cos(angle);
    arm->x0 = object->x * GOLF_FIX;
    arm->y0 = object->y * GOLF_FIX;
    arm->x1 = arm->x0 + ((object->a * GOLF_FIX * sx) >> 14);
    arm->y1 = arm->y0 + ((object->a * GOLF_FIX * cy) >> 14);
}

uint16_t golf_platter_angle(const GolfObject *object, uint32_t tick)
{
    return (uint16_t)((int32_t)tick * object->speed);
}

static int32_t push_out(GolfBall *ball, int32_t px, int32_t py, int32_t nx, int32_t ny,
                        int32_t reach, int32_t svx, int32_t svy, int e, int32_t kick)
{
    ball->x = px + ((nx * reach) >> 14);
    ball->y = py + ((ny * reach) >> 14);
    int32_t rvx = ball->vx - svx;
    int32_t rvy = ball->vy - svy;
    int32_t vn = (rvx * nx + rvy * ny) >> 14;
    int32_t impact = 0;
    if (vn < 0) {
        int32_t impulse = (vn * (256 + e)) >> 8;
        ball->vx -= (impulse * nx) >> 14;
        ball->vy -= (impulse * ny) >> 14;
        impact = -vn;
    }
    if (kick > 0) {
        int32_t out = ((ball->vx - svx) * nx + (ball->vy - svy) * ny) >> 14;
        if (out < kick) {
            ball->vx += ((kick - out) * nx) >> 14;
            ball->vy += ((kick - out) * ny) >> 14;
        }
    }
    ball->touched = 1;
    return impact;
}

static int32_t hit_point(GolfBall *ball, int32_t px, int32_t py, int32_t reach, int32_t svx,
                         int32_t svy, int e, int32_t kick)
{
    int32_t dx = ball->x - px;
    int32_t dy = ball->y - py;
    if (abs32(dx) >= reach || abs32(dy) >= reach) {
        return -1;
    }
    uint32_t d2 = (uint32_t)(dx * dx) + (uint32_t)(dy * dy);
    if (d2 >= (uint32_t)reach * (uint32_t)reach) {
        return -1;
    }
    int32_t dist = (int32_t)golf_isqrt(d2);
    int32_t nx = 0;
    int32_t ny = -16384;
    if (dist > 0) {
        nx = dx * 16384 / dist;
        ny = dy * 16384 / dist;
    } else if (ball->vx != 0 || ball->vy != 0) {
        int32_t speed = golf_speed(ball);
        nx = speed > 0 ? -ball->vx * 16384 / speed : 0;
        ny = speed > 0 ? -ball->vy * 16384 / speed : -16384;
    }
    return push_out(ball, px, py, nx, ny, reach, svx, svy, e, kick);
}

static int32_t hit_rect(GolfBall *ball, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t svx,
                        int32_t svy, int e)
{
    int32_t r = GOLF_BALL_R * GOLF_FIX;
    if (ball->x <= x0 - r || ball->x >= x1 + r || ball->y <= y0 - r || ball->y >= y1 + r) {
        return -1;
    }
    if (ball->x > x0 && ball->x < x1 && ball->y > y0 && ball->y < y1) {
        int32_t left = ball->x - x0;
        int32_t right = x1 - ball->x;
        int32_t top = ball->y - y0;
        int32_t bottom = y1 - ball->y;
        int32_t best = left;
        int32_t px = x0;
        int32_t py = ball->y;
        int32_t nx = -16384;
        int32_t ny = 0;
        if (right < best) {
            best = right;
            px = x1;
            nx = 16384;
        }
        if (top < best) {
            best = top;
            px = ball->x;
            py = y0;
            nx = 0;
            ny = -16384;
        }
        if (bottom < best) {
            px = ball->x;
            py = y1;
            nx = 0;
            ny = 16384;
        }
        return push_out(ball, px, py, nx, ny, r, svx, svy, e, 0);
    }
    return hit_point(ball, clamp32(ball->x, x0, x1), clamp32(ball->y, y0, y1), r, svx, svy, e, 0);
}

static int32_t wall_depth(const GolfBall *ball, int tx, int ty)
{
    int32_t x0 = tx * GOLF_TILE * GOLF_FIX;
    int32_t y0 = ty * GOLF_TILE * GOLF_FIX;
    int32_t x1 = x0 + GOLF_TILE * GOLF_FIX;
    int32_t y1 = y0 + GOLF_TILE * GOLF_FIX;
    int32_t r = GOLF_BALL_R * GOLF_FIX;
    if (ball->x > x0 && ball->x < x1 && ball->y > y0 && ball->y < y1) {
        return r * 4;
    }
    int32_t dx = ball->x - clamp32(ball->x, x0, x1);
    int32_t dy = ball->y - clamp32(ball->y, y0, y1);
    if (abs32(dx) >= r || abs32(dy) >= r) {
        return 0;
    }
    uint32_t d2 = (uint32_t)(dx * dx + dy * dy);
    if (d2 >= (uint32_t)(r * r)) {
        return 0;
    }
    return r - (int32_t)golf_isqrt(d2);
}

static int32_t collide_walls(const GolfCourse *course, GolfBall *ball)
{
    int32_t impact = -1;
    for (int pass = 0; pass < 3; pass++) {
        int32_t r = GOLF_BALL_R * GOLF_FIX;
        int tx0 = (ball->x - r) / (GOLF_TILE * GOLF_FIX);
        int ty0 = (ball->y - r) / (GOLF_TILE * GOLF_FIX);
        int best_x = 0;
        int best_y = 0;
        int32_t best = 0;
        for (int ty = ty0; ty <= ty0 + 1; ty++) {
            for (int tx = tx0; tx <= tx0 + 1; tx++) {
                if (!golf_solid(course, tx, ty)) {
                    continue;
                }
                int32_t depth = wall_depth(ball, tx, ty);
                if (depth > best) {
                    best = depth;
                    best_x = tx;
                    best_y = ty;
                }
            }
        }
        if (best == 0) {
            break;
        }
        int32_t x0 = best_x * GOLF_TILE * GOLF_FIX;
        int32_t y0 = best_y * GOLF_TILE * GOLF_FIX;
        int32_t hit = hit_rect(ball, x0, y0, x0 + GOLF_TILE * GOLF_FIX, y0 + GOLF_TILE * GOLF_FIX,
                               0, 0, WALL_E);
        if (hit > impact) {
            impact = hit;
        }
    }
    return impact;
}

static int32_t collide_arm(GolfBall *ball, const GolfObject *object)
{
    GolfArm now;
    GolfArm before;
    golf_arm_at(object, ball->tick, &now);
    golf_arm_at(object, ball->tick - 1u, &before);
    int32_t r = GOLF_BALL_R * GOLF_FIX;
    int32_t impact = hit_point(ball, now.x0, now.y0, r + PIVOT_R * GOLF_FIX, 0, 0, ARM_E, 0);
    int32_t len = object->a * GOLF_FIX;
    int32_t sx = golf_sin(now.angle);
    int32_t cy = -golf_cos(now.angle);
    int32_t psx = golf_sin(before.angle);
    int32_t pcy = -golf_cos(before.angle);
    int32_t along =
        (int32_t)(((int64_t)(ball->x - now.x0) * sx + (int64_t)(ball->y - now.y0) * cy) >> 14);
    int32_t t = clamp32(along, -WEIGHT_BACK * GOLF_FIX, len);
    int32_t px = now.x0 + (int32_t)(((int64_t)t * sx) >> 14);
    int32_t py = now.y0 + (int32_t)(((int64_t)t * cy) >> 14);
    int32_t ox = before.x0 + (int32_t)(((int64_t)t * psx) >> 14);
    int32_t oy = before.y0 + (int32_t)(((int64_t)t * pcy) >> 14);
    int32_t radius = ARM_R;
    if (t >= len - 2 * GOLF_FIX) {
        radius = HEAD_R;
    } else if (t <= -WEIGHT_BACK * GOLF_FIX + 2 * GOLF_FIX) {
        radius = WEIGHT_R;
    }
    int32_t hit = hit_point(ball, px, py, r + radius * GOLF_FIX, px - ox, py - oy, ARM_E, 0);
    return hit > impact ? hit : impact;
}

static int32_t collide_fader(GolfBall *ball, const GolfObject *object)
{
    int32_t x;
    int32_t y;
    int32_t px;
    int32_t py;
    golf_fader_at(object, ball->tick, &x, &y);
    golf_fader_at(object, ball->tick - 1u, &px, &py);
    int32_t hw = (object->a == 0 ? FADER_ALONG : FADER_ACROSS) * GOLF_FIX;
    int32_t hh = (object->a == 0 ? FADER_ACROSS : FADER_ALONG) * GOLF_FIX;
    return hit_rect(ball, x - hw, y - hh, x + hw, y + hh, x - px, y - py, FADER_E);
}

static void platter_drag(GolfBall *ball, const GolfObject *object)
{
    int32_t rx = ball->x - object->x * GOLF_FIX;
    int32_t ry = ball->y - object->y * GOLF_FIX;
    int32_t reach = object->a * GOLF_FIX;
    if (abs32(rx) >= reach || abs32(ry) >= reach) {
        return;
    }
    int64_t d2 = (int64_t)rx * rx + (int64_t)ry * ry;
    if (d2 >= (int64_t)reach * reach) {
        return;
    }
    int32_t omega = (object->speed * 402) >> 6;
    int32_t svx = (int32_t)(((int64_t)-omega * ry) >> 16);
    int32_t svy = (int32_t)(((int64_t)omega * rx) >> 16);
    int32_t spin = (int32_t)(((int64_t)omega * omega) >> 16);
    ball->vx += (svx - ball->vx) / 56 + (int32_t)(((int64_t)spin * rx) >> 16);
    ball->vy += (svy - ball->vy) / 56 + (int32_t)(((int64_t)spin * ry) >> 16);
    if (ball->vx != 0 || ball->vy != 0) {
        ball->moving = true;
    }
}

static void friction(GolfBall *ball, int32_t damp, int32_t decel)
{
    int32_t speed = golf_speed(ball);
    if (speed == 0) {
        return;
    }
    int32_t next = speed - ((speed * damp) >> 16) - decel;
    if (next > SPEED_LIMIT) {
        next = SPEED_LIMIT;
    }
    if (next <= 0) {
        ball->vx = 0;
        ball->vy = 0;
        return;
    }
    ball->vx = ball->vx * next / speed;
    ball->vy = ball->vy * next / speed;
}

GolfEvent golf_step(const GolfCourse *course, GolfBall *ball)
{
    const GolfHole *hole = course->hole;
    GolfEvent event = EVENT_NONE;
    ball->tick++;
    ball->touched = 0;
    int tx = ball->x / (GOLF_TILE * GOLF_FIX);
    int ty = ball->y / (GOLF_TILE * GOLF_FIX);
    GolfKind kind = golf_kind_at(course, tx, ty);
    int32_t cdx = course->cup_x * GOLF_FIX - ball->x;
    int32_t cdy = course->cup_y * GOLF_FIX - ball->y;
    bool near_cup = abs32(cdx) < CUP_PULL_R * GOLF_FIX && abs32(cdy) < CUP_PULL_R * GOLF_FIX;
    uint32_t cup_d2 = near_cup ? (uint32_t)(cdx * cdx) + (uint32_t)(cdy * cdy) : 0xFFFFFFFFu;
    if (ball->moving) {
        static const int8_t RAMP_X[4] = {0, 1, 0, -1};
        static const int8_t RAMP_Y[4] = {-1, 0, 1, 0};
        if (kind >= KIND_RAMP_N) {
            ball->vx += RAMP_X[kind - KIND_RAMP_N] * RAMP_ACCEL;
            ball->vy += RAMP_Y[kind - KIND_RAMP_N] * RAMP_ACCEL;
        }
        if (cup_d2 < (uint32_t)(CUP_PULL_R * GOLF_FIX) * (uint32_t)(CUP_PULL_R * GOLF_FIX) &&
            cup_d2 > 0) {
            int32_t dist = (int32_t)golf_isqrt(cup_d2);
            ball->vx += cdx * CUP_PULL / dist;
            ball->vy += cdy * CUP_PULL / dist;
        }
        friction(ball, kind == KIND_SAND ? SAND_DAMP : FELT_DAMP,
                 kind == KIND_SAND ? SAND_DECEL : FELT_DECEL);
    }
    for (int i = 0; i < hole->objects; i++) {
        if (hole->object[i].type == OBJ_PLATTER) {
            platter_drag(ball, &hole->object[i]);
        }
    }
    ball->x += ball->vx;
    ball->y += ball->vy;
    int32_t impact = collide_walls(course, ball);
    if (impact > 0) {
        event = EVENT_WALL;
    }
    for (int i = 0; i < hole->objects; i++) {
        const GolfObject *object = &hole->object[i];
        int32_t hit = -1;
        if (object->type == OBJ_BUMPER) {
            hit = hit_point(ball, object->x * GOLF_FIX, object->y * GOLF_FIX,
                            (GOLF_BALL_R + object->a) * GOLF_FIX, 0, 0, BUMPER_E, BUMPER_KICK);
            if (hit >= 0) {
                event = EVENT_BUMPER;
            }
        } else if (object->type == OBJ_TONEARM) {
            hit = collide_arm(ball, object);
        } else if (object->type == OBJ_FADER) {
            hit = collide_fader(ball, object);
        }
        if (hit >= 0 && event == EVENT_NONE) {
            event = EVENT_HIT;
        }
        if (hit >= 0) {
            ball->moving = true;
        }
    }
    collide_walls(course, ball);
    if (ball->vx != 0 || ball->vy != 0) {
        ball->moving = true;
    }
    if (!ball->moving) {
        return event;
    }
    ball->steps++;
    tx = ball->x / (GOLF_TILE * GOLF_FIX);
    ty = ball->y / (GOLF_TILE * GOLF_FIX);
    if (golf_kind_at(course, tx, ty) == KIND_WATER) {
        ball->vx = 0;
        ball->vy = 0;
        ball->moving = false;
        return EVENT_WATER;
    }
    cdx = course->cup_x * GOLF_FIX - ball->x;
    cdy = course->cup_y * GOLF_FIX - ball->y;
    int32_t speed = golf_speed(ball);
    if (abs32(cdx) < GOLF_CUP_R * GOLF_FIX && abs32(cdy) < GOLF_CUP_R * GOLF_FIX &&
        (uint32_t)(cdx * cdx) + (uint32_t)(cdy * cdy) <
            (uint32_t)(GOLF_CUP_R * GOLF_FIX) * (uint32_t)(GOLF_CUP_R * GOLF_FIX) &&
        speed < CUP_CAPTURE) {
        ball->x = course->cup_x * GOLF_FIX;
        ball->y = course->cup_y * GOLF_FIX;
        ball->vx = 0;
        ball->vy = 0;
        ball->moving = false;
        return EVENT_HOLED;
    }
    ball->slow = speed < SLOW_SPEED ? (uint16_t)(ball->slow + 1u) : 0;
    if (speed == 0 || ball->slow > SLOW_STEPS || ball->steps > MAX_STEPS) {
        ball->vx = 0;
        ball->vy = 0;
        ball->moving = false;
        ball->slow = 0;
        return EVENT_STOPPED;
    }
    return event;
}

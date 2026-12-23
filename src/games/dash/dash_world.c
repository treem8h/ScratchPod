#include <stddef.h>

#include "dash_internal.h"

enum {
    GRAVITY = 140,
    FALL_MAX = 12 * FP,
    JUMP = 2100,
    JUMP_CUT = 900,
    ACC = 56,
    BRAKE = 160,
    FRICTION = 14,
    SLOPE_G = 80,
    AIR_ACC = 40,
    MAX_RUN = 2048,
    ACC_PUSH = 160,
    KICK_MIN = 3,
    KICK = 128,
    KICK_TOP = 10 * FP,
    MAX_SPEED = 14 * FP,
    ATTACK_SPEED = 9 * FP,
    LOOP_MIN = 6 * FP,
    LOOP_KEEP = 4 * FP,
    LOOP_CIRC = 214,
    SPRING_V = 3200,
    SPRING_BIG = 4100,
    SUBSTEP = 4 * FP,
    CHARGE_MAX = 45,
    INVULN = 60,
    NO_PLATFORMS = 0x3FFFFFFF,
    SLOPE_LIMIT = 320,
    VIEW_MARGIN = 96,
    ACTIVE_AHEAD = 400
};

DashWorld dash_world;

static const int16_t QUARTER[65] = {
    0,     402,   804,   1205,  1606,  2006,  2404,  2801,  3196,  3590,  3981,  4370,  4756,
    5139,  5520,  5897,  6270,  6639,  7005,  7366,  7723,  8076,  8423,  8765,  9102,  9434,
    9760,  10080, 10394, 10702, 11003, 11297, 11585, 11866, 12140, 12406, 12665, 12916, 13160,
    13395, 13623, 13842, 14053, 14256, 14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557,
    15679, 15791, 15893, 15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384};

static const int8_t CIRCLE[HERO_R + 1] = {10, 10, 10, 10, 9, 9, 8, 7, 6, 4, 0};

int32_t dash_sin(int32_t angle)
{
    int32_t a = angle & 255;
    int32_t value = a < 64 ? QUARTER[a] : a < 128 ? QUARTER[128 - a] : a < 192 ? -QUARTER[a - 128] : -QUARTER[256 - a];
    return value >> 6;
}

int32_t dash_cos(int32_t angle)
{
    return dash_sin(angle + 64);
}

int32_t dash_isqrt(int32_t value)
{
    if (value <= 0) {
        return 0;
    }
    uint32_t v = (uint32_t)value;
    uint32_t result = 0;
    uint32_t bit = 1u << 30;
    while (bit > v) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (v >= result + bit) {
            v -= result + bit;
            result = (result >> 1) + bit;
        } else {
            result >>= 1;
        }
        bit >>= 2;
    }
    return (int32_t)result;
}

static int32_t clamp(int32_t value, int32_t low, int32_t high)
{
    return value < low ? low : value > high ? high : value;
}

static int32_t abs32(int32_t value)
{
    return value < 0 ? -value : value;
}

int32_t world_floor(int32_t wx)
{
    const DashLevel *level = dash_world.level;
    int32_t col = wx >> 4;
    col = clamp(col, 0, level->columns - 1);
    int32_t h0 = level->heights[col * 2];
    if (h0 == PIT_H) {
        return NONE_Y;
    }
    int32_t h1 = level->heights[col * 2 + 1];
    int32_t inside = clamp(wx - col * TILE, 0, TILE - 1);
    return h0 + (h1 - h0) * inside / TILE;
}

int world_style(int32_t wx)
{
    const DashLevel *level = dash_world.level;
    return level->styles[clamp(wx >> 4, 0, level->columns - 1)];
}

static int32_t floor_with_platforms(int32_t wx, int32_t y_now)
{
    int32_t floor = world_floor(wx);
    for (int i = 0; i < dash_world.platform_count; i++) {
        const Platform *p = &dash_world.platforms[i];
        if (wx >= p->x0 && wx < p->x1 && p->top < floor && p->top >= y_now + HERO_R - 6) {
            floor = p->top;
        }
    }
    return floor;
}

int32_t world_rest(int32_t wx, int32_t y_now)
{
    int32_t best = NONE_Y;
    for (int dx = -HERO_R; dx <= HERO_R; dx += 2) {
        int32_t floor = floor_with_platforms(wx + dx, y_now);
        if (floor >= NONE_Y) {
            continue;
        }
        int32_t rest = floor - CIRCLE[dx < 0 ? -dx : dx];
        if (rest < best) {
            best = rest;
        }
    }
    return best;
}

static void update_slope(Hero *hero)
{
    int32_t x = hero->x >> 8;
    int32_t y = hero->y >> 8;
    int32_t ahead = world_rest(x + 4, y);
    int32_t behind = world_rest(x - 4, y);
    int32_t centre = world_rest(x, y);
    int32_t slope = 0;
    if (ahead < NONE_Y && behind < NONE_Y) {
        slope = (ahead - behind) * FP / 8;
    } else if (ahead < NONE_Y && centre < NONE_Y) {
        slope = (ahead - centre) * FP / 4;
    } else if (behind < NONE_Y && centre < NONE_Y) {
        slope = (centre - behind) * FP / 4;
    }
    slope = clamp(slope, -SLOPE_LIMIT, SLOPE_LIMIT);
    int32_t length = dash_isqrt(FP * FP + slope * slope);
    hero->slope = slope;
    hero->cosv = FP * FP / length;
    hero->sinv = slope * FP / length;
}

static void go_airborne(Hero *hero)
{
    hero->vx = hero->gsp * hero->cosv / FP;
    hero->vy = hero->gsp * hero->sinv / FP;
    hero->ground = false;
    hero->charging = false;
}

static void land(Hero *hero, int32_t rest)
{
    hero->y = rest * FP;
    hero->ground = true;
    hero->jumping = false;
    update_slope(hero);
    if (abs32(hero->slope) > FP) {
        hero->gsp = hero->vx;
    } else {
        hero->gsp = (hero->vx * hero->cosv + hero->vy * hero->sinv) / FP;
    }
}

int32_t dash_spin_gain;

int32_t dash_run_target(int32_t spin)
{
    int32_t gain = dash_spin_gain != 0 ? dash_spin_gain : SPIN_GAIN_STRONG;
    return clamp(spin * gain / FP, -MAX_RUN, MAX_RUN);
}

static int32_t run_target(const Hero *hero)
{
    return dash_run_target(hero->spin);
}

static int32_t push(int32_t gap)
{
    int32_t extra = gap / 8;
    return ACC + (extra > ACC_PUSH - ACC ? ACC_PUSH - ACC : extra);
}

static void apply_drive(Hero *hero, int32_t target)
{
    int32_t gsp = hero->gsp;
    if (hero->charging) {
        gsp = gsp > 0 ? (gsp > BRAKE ? gsp - BRAKE : 0) : (gsp < -BRAKE ? gsp + BRAKE : 0);
    } else if (gsp >= 0 && target > gsp) {
        int32_t step = push(target - gsp);
        gsp = gsp + step > target ? target : gsp + step;
    } else if (gsp <= 0 && target < gsp) {
        int32_t step = push(gsp - target);
        gsp = gsp - step < target ? target : gsp - step;
    } else if (gsp > 0) {
        if (target < -FP / 2) {
            if (gsp > 4 * FP && gsp - BRAKE <= 4 * FP) {
                dash_sound(SND_SCRATCH);
            }
            gsp -= BRAKE;
        } else {
            gsp = gsp - FRICTION < target ? (target < gsp ? target : gsp) : gsp - FRICTION;
            gsp = gsp < 0 ? 0 : gsp;
        }
    } else if (gsp < 0) {
        if (target > FP / 2) {
            if (gsp < -4 * FP && gsp + BRAKE >= -4 * FP) {
                dash_sound(SND_SCRATCH);
            }
            gsp += BRAKE;
        } else {
            gsp = gsp + FRICTION > target ? (target > gsp ? target : gsp) : gsp + FRICTION;
            gsp = gsp > 0 ? 0 : gsp;
        }
    }
    hero->gsp = gsp;
}

static bool try_enter_loop(Hero *hero, int32_t dist)
{
    if (hero->gsp < LOOP_MIN || dist <= 0) {
        return false;
    }
    const DashLevel *level = dash_world.level;
    int32_t from = hero->x >> 8;
    int32_t to = (hero->x + dist) >> 8;
    for (int i = dash_world.obj_lo; i < dash_world.obj_hi; i++) {
        const DashObjectDef *def = &level->objects[i];
        if (def->kind != OBJ_LOOP || def->x <= from || def->x > to) {
            continue;
        }
        if (abs32((hero->y >> 8) - (def->y - HERO_R)) > 6) {
            continue;
        }
        hero->loop = (int16_t)i;
        hero->theta = 0;
        hero->x = def->x * FP;
        hero->y = (def->y - HERO_R) * FP;
        return true;
    }
    return false;
}

static void loop_physics(Hero *hero)
{
    const DashObjectDef *def = &dash_world.level->objects[hero->loop];
    int32_t angle = hero->theta >> 8;
    hero->gsp -= SLOPE_G * dash_sin(angle) / FP;
    if (hero->gsp < LOOP_KEEP) {
        hero->gsp = LOOP_KEEP;
    }
    hero->theta += hero->gsp * FP / LOOP_CIRC;
    int32_t cx = def->x;
    int32_t cy = def->y - HERO_R - LOOP_PATH_R;
    if (hero->theta >= 65536) {
        int32_t over = (hero->theta - 65536) * LOOP_CIRC / FP;
        hero->loop = -1;
        hero->theta = 0;
        hero->x = cx * FP + over;
        int32_t rest = world_rest(hero->x >> 8, hero->y >> 8);
        hero->y = (rest < NONE_Y ? rest : def->y - HERO_R) * FP;
        update_slope(hero);
        return;
    }
    angle = hero->theta >> 8;
    hero->x = cx * FP + LOOP_PATH_R * dash_sin(angle);
    hero->y = cy * FP + LOOP_PATH_R * dash_cos(angle);
    hero->cosv = dash_cos(angle);
    hero->sinv = -dash_sin(angle);
}

static void ground_physics(Hero *hero, int32_t target)
{
    update_slope(hero);
    apply_drive(hero, target);
    if (abs32(hero->slope) <= FP + FP / 8) {
        int32_t pull = SLOPE_G * hero->sinv / FP;
        hero->gsp += (pull > 0) != (hero->gsp > 0) && hero->gsp != 0 ? pull / 2 : pull;
    }
    hero->gsp = clamp(hero->gsp, -MAX_SPEED, MAX_SPEED);
    int32_t dist = hero->gsp * hero->cosv / FP;
    if (try_enter_loop(hero, dist)) {
        return;
    }
    int32_t steps = abs32(dist) / SUBSTEP + 1;
    int32_t left = HERO_R * FP;
    int32_t right = (dash_world.width - HERO_R) * FP;
    for (int32_t i = 0; i < steps; i++) {
        int32_t step = dist / steps;
        int32_t nx = clamp(hero->x + step, left, right);
        int32_t rest = world_rest(nx >> 8, hero->y >> 8);
        if (rest >= NONE_Y) {
            hero->x = nx;
            go_airborne(hero);
            return;
        }
        int32_t dy = rest * FP - hero->y;
        int32_t moved = abs32(nx - hero->x);
        if (dy < -(moved * 3 / 2 + 2 * FP)) {
            hero->gsp = 0;
            hero->stuck = 3;
            break;
        }
        if (dy > moved * 2 + 3 * FP) {
            hero->x = nx;
            go_airborne(hero);
            return;
        }
        if (nx == hero->x && step != 0) {
            hero->gsp = 0;
        }
        hero->x = nx;
        hero->y = rest * FP;
    }
    update_slope(hero);
}

static void air_physics(Hero *hero, int32_t target, bool jump_down)
{
    hero->vy = hero->vy + GRAVITY > FALL_MAX ? FALL_MAX : hero->vy + GRAVITY;
    if (hero->jumping && !jump_down && hero->vy < -JUMP_CUT) {
        hero->vy = -JUMP_CUT;
    }
    if (abs32(target) > FP / 2) {
        if (target > hero->vx) {
            hero->vx = hero->vx + AIR_ACC > target ? target : hero->vx + AIR_ACC;
        } else if (target < hero->vx) {
            hero->vx = hero->vx - AIR_ACC < target ? target : hero->vx - AIR_ACC;
        }
    }
    int32_t big = abs32(hero->vx) > abs32(hero->vy) ? abs32(hero->vx) : abs32(hero->vy);
    int32_t steps = big / SUBSTEP + 1;
    int32_t left = HERO_R * FP;
    int32_t right = (dash_world.width - HERO_R) * FP;
    for (int32_t i = 0; i < steps; i++) {
        int32_t y_now = hero->vy >= 0 ? hero->y >> 8 : NO_PLATFORMS;
        int32_t nx = clamp(hero->x + hero->vx / steps, left, right);
        int32_t rest = world_rest(nx >> 8, y_now);
        if (rest < NONE_Y && (hero->y >> 8) - rest > 6) {
            hero->vx = 0;
        } else {
            hero->x = nx;
        }
        int32_t ny = hero->y + hero->vy / steps;
        rest = world_rest(hero->x >> 8, y_now);
        if (hero->vy >= 0 && rest < NONE_Y && ny >= rest * FP) {
            land(hero, rest);
            return;
        }
        hero->y = ny;
    }
}

static void kill_hero(void)
{
    Hero *hero = &dash_world.hero;
    if (hero->dead) {
        return;
    }
    hero->dead = true;
    hero->hp = 0;
    hero->ground = false;
    hero->loop = -1;
    hero->charging = false;
    hero->vx = 0;
    hero->vy = -8 * FP;
    dash_world.died = true;
    dash_sound(SND_DIE);
}

void hero_hurt(void)
{
    Hero *hero = &dash_world.hero;
    if (hero->invuln > 0 || hero->dead) {
        return;
    }
    hero->hp--;
    if (hero->hp <= 0) {
        kill_hero();
        return;
    }
    dash_sound(SND_HURT);
    hero->invuln = INVULN;
    hero->loop = -1;
    hero->ground = false;
    hero->charging = false;
    hero->jumping = false;
    hero->vx = -hero->facing * 3 * FP;
    hero->vy = -5 * FP;
}

static bool hero_attacking(const Hero *hero)
{
    return hero->attack > 0 || hero->loop >= 0 || (hero->ground && abs32(hero->gsp) >= ATTACK_SPEED);
}

static bool hero_stomps(const Hero *hero, int32_t ey)
{
    return !hero->ground && hero->loop < 0 && hero->vy > 0 && (hero->y >> 8) < ey - 2;
}

static void bounce(Hero *hero, bool jump_down)
{
    hero->vy = jump_down ? -2000 : -1400;
    hero->jumping = jump_down;
}

static Entity *new_entity(int kind)
{
    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &dash_world.entities[i];
        if (e->kind == ENT_NONE && !e->drawn) {
            *e = (Entity){.kind = (uint8_t)kind};
            return e;
        }
    }
    return NULL;
}

static void spawn(int kind, int32_t x, int32_t y)
{
    Entity *e = new_entity(kind);
    if (e != NULL) {
        e->x = x;
        e->y = y;
        e->timer = 12;
    }
}

static void become(Entity *e, int kind)
{
    e->kind = (uint8_t)kind;
    e->timer = 12;
    e->vx = 0;
    e->vy = 0;
}

void world_load(int level, bool keep_progress)
{
    world_load_custom(&DASH_LEVELS[level], level, keep_progress);
}

void world_load_custom(const DashLevel *source, int level, bool keep_progress)
{
    DashWorld *w = &dash_world;
    uint32_t notes = w->notes;
    int lives = w->lives;
    *w = (DashWorld){0};
    if (keep_progress) {
        w->notes = notes;
        w->lives = lives;
    }
    w->level_index = level;
    w->level = source;
    w->width = w->level->columns * TILE;
    int32_t deepest = 0;
    for (int c = 0; c < w->level->columns; c++) {
        int32_t h0 = w->level->heights[c * 2];
        int32_t h1 = w->level->heights[c * 2 + 1];
        if (h0 != PIT_H) {
            deepest = h0 > deepest ? h0 : deepest;
            deepest = h1 > deepest ? h1 : deepest;
        }
    }
    w->ground_max = deepest;
    w->bottom = deepest + 120;
    for (int i = 0; i < w->level->object_count && i < MAX_OBJECTS; i++) {
        const DashObjectDef *def = &w->level->objects[i];
        if (def->kind == OBJ_PLATFORM && w->platform_count < MAX_PLATFORMS) {
            w->platforms[w->platform_count++] =
                (Platform){def->x, def->x + def->param * TILE, def->y};
        } else if (def->kind == OBJ_BUG || def->kind == OBJ_DRONE || def->kind == OBJ_BOSS) {
            Entity *e = new_entity(def->kind == OBJ_BUG ? ENT_BUG : def->kind == OBJ_DRONE ? ENT_DRONE : ENT_BOSS);
            if (e != NULL) {
                e->x = e->x0 = def->x * FP;
                e->y = e->y0 = (def->kind == OBJ_BUG ? def->y - 8 : def->y) * FP;
                e->param = def->param;
                e->dir = -1;
                if (def->kind == OBJ_BOSS) {
                    e->y = 180 * FP;
                    e->hp = 6;
                    w->boss_hp = 6;
                }
            }
        }
    }
    w->respawn_x = w->level->start_x;
    w->respawn_y = w->level->start_y;
    world_respawn();
}

void world_respawn(void)
{
    DashWorld *w = &dash_world;
    Hero *hero = &w->hero;
    *hero = (Hero){.facing = 1, .hp = 3, .loop = -1, .ground = true};
    hero->x = w->respawn_x * FP;
    int32_t rest = world_rest(w->respawn_x, NO_PLATFORMS);
    hero->y = (rest < NONE_Y ? rest : w->respawn_y - HERO_R) * FP;
    update_slope(hero);
    w->died = false;
    world_camera(true);
    w->old_cam_x = w->cam_x;
    w->old_cam_y = w->cam_y;
}

static void update_window(void)
{
    DashWorld *w = &dash_world;
    const DashLevel *level = w->level;
    int32_t low = w->cam_x - VIEW_MARGIN;
    int32_t high = w->cam_x + PF_W + VIEW_MARGIN;
    while (w->obj_lo > 0 && level->objects[w->obj_lo - 1].x >= low) {
        w->obj_lo--;
    }
    while (w->obj_lo < level->object_count && level->objects[w->obj_lo].x < low) {
        w->obj_lo++;
    }
    if (w->obj_hi < w->obj_lo) {
        w->obj_hi = w->obj_lo;
    }
    while (w->obj_hi < level->object_count && level->objects[w->obj_hi].x < high) {
        w->obj_hi++;
    }
    while (w->obj_hi > w->obj_lo && level->objects[w->obj_hi - 1].x >= high) {
        w->obj_hi--;
    }
}

void world_camera(bool snap)
{
    DashWorld *w = &dash_world;
    const Hero *hero = &w->hero;
    int32_t speed = hero->loop >= 0 ? 0 : hero->ground ? hero->gsp * hero->cosv / FP : hero->vx;
    int32_t look_target = clamp(speed * 10, -72 * FP, 72 * FP);
    if (hero->dead) {
        look_target = w->look;
    }
    w->look = snap ? look_target : w->look + (look_target - w->look) / 12;
    int32_t hx = hero->x >> 8;
    int32_t hy = hero->y >> 8;
    w->cam_x = clamp(hx - PF_W / 2 + (w->look >> 8), 0, w->width - PF_W);
    int32_t max_y = w->ground_max + 40 - PF_H;
    int32_t target = hy - 120;
    if (snap) {
        w->cam_y = clamp(target, 0, max_y);
    } else if (!hero->dead) {
        int32_t cy = w->cam_y;
        if (hero->ground || hero->loop >= 0) {
            int32_t d = target - cy;
            int32_t step = abs32(d) <= 2 ? d : clamp(d / 3, -8, 8);
            cy += step;
        } else {
            if (hy - cy < 56) {
                cy = hy - 56;
            }
            if (hy - cy > 150) {
                cy = hy - 150;
            }
        }
        w->cam_y = clamp(cy, 0, max_y);
    }
    update_window();
}

static void collect_note(int index, const DashObjectDef *def)
{
    DashWorld *w = &dash_world;
    w->obj_state[index] |= OS_DONE | OS_CHANGED;
    w->notes++;
    w->level_notes++;
    spawn(ENT_SPARK, def->x * FP, def->y * FP);
    if (w->notes % 100 == 0) {
        w->lives++;
        dash_sound(SND_LIFE);
    } else {
        dash_sound(SND_NOTE);
    }
}

static void touch_objects(Hero *hero, bool jump_down)
{
    DashWorld *w = &dash_world;
    int32_t hx = hero->x >> 8;
    int32_t hy = hero->y >> 8;
    for (int i = w->obj_lo; i < w->obj_hi; i++) {
        const DashObjectDef *def = &w->level->objects[i];
        uint8_t *state = &w->obj_state[i];
        int32_t dx = hx - def->x;
        int32_t dy = hy - def->y;
        switch (def->kind) {
        case OBJ_NOTE:
            if ((*state & OS_DONE) == 0 && abs32(dx) < 13 && abs32(dy) < 15) {
                collect_note(i, def);
            }
            break;
        case OBJ_SPRING:
            if (abs32(dx) < 12 && hy + HERO_R >= def->y - 12 && hy < def->y &&
                (hero->ground || hero->vy >= 0) && hero->loop < 0) {
                if (hero->ground) {
                    hero->vx = hero->gsp * hero->cosv / FP;
                }
                hero->ground = false;
                hero->jumping = false;
                hero->charging = false;
                hero->vy = -(def->param != 0 ? SPRING_BIG : SPRING_V);
                hero->y = (def->y - 14 - HERO_R) * FP;
                *state = (uint8_t)((*state & 0x0F) | 0x80 | OS_CHANGED);
                dash_sound(SND_SPRING);
            }
            break;
        case OBJ_SPIKES:
            if (abs32(dx) < 11 && hy + HERO_R > def->y - 8 && hy < def->y + 4) {
                hero_hurt();
            }
            break;
        case OBJ_CHECKPOINT:
            if ((*state & OS_DONE) == 0 && dx >= 0) {
                *state |= OS_DONE | OS_CHANGED;
                w->respawn_x = def->x;
                w->respawn_y = def->y;
                dash_sound(SND_CHECK);
            }
            break;
        case OBJ_GOAL:
            if ((*state & OS_DONE) == 0 && dx >= -8) {
                *state |= OS_DONE | OS_CHANGED;
                w->cleared = true;
                dash_sound(SND_CLEAR);
            }
            break;
        default:
            break;
        }
    }
    (void)jump_down;
}

static void update_bug(Entity *e)
{
    int32_t x = e->x >> 8;
    int32_t here = world_floor(x);
    int32_t ahead = world_floor(x + e->dir * 9);
    bool edge = ahead >= NONE_Y || abs32(ahead - here) > 8;
    bool far = (e->x - e->x0) * e->dir > (e->param + 1) * TILE * FP;
    if (edge || far) {
        e->dir = (int8_t)-e->dir;
    }
    e->x += e->dir * 192;
    int32_t floor = world_floor(e->x >> 8);
    if (floor < NONE_Y) {
        e->y = (floor - 8) * FP;
    }
}

static void update_drone(Entity *e)
{
    e->timer++;
    e->x = e->x0 + dash_sin(e->timer * 2) * e->param * TILE;
    e->y = e->y0 + dash_sin(e->timer * 5) * 10;
    e->dir = (int8_t)(dash_cos(e->timer * 2) >= 0 ? 1 : -1);
}

static void boss_hover(Entity *e, const Hero *hero, int32_t ground)
{
    int32_t hover = (ground - 120) * FP;
    int32_t chase = 256 + (6 - e->hp) * 32;
    int32_t dx = hero->x - e->x;
    e->x += clamp(dx, -chase, chase);
    e->x = clamp(e->x, 40 * FP, (dash_world.width - 40) * FP);
    e->y = hover + dash_sin(e->timer * 8) * 6;
    e->timer--;
    if (e->timer % 36 == 0 && e->timer > 20) {
        Entity *shot = new_entity(ENT_SHOT);
        if (shot != NULL) {
            shot->x = e->x;
            shot->y = e->y + 16 * FP;
        }
    }
    if (e->timer <= 0) {
        e->state = 2;
    }
}

static void update_boss(Entity *e, const Hero *hero)
{
    int32_t ground = world_floor(dash_world.width / 2);
    int32_t low = (ground - 18) * FP;
    int32_t hover = (ground - 120) * FP;
    if (e->flash > 0) {
        e->flash--;
    }
    switch (e->state) {
    case 0:
        e->y += 2 * FP;
        if (e->y >= hover) {
            e->state = 1;
            e->timer = 100;
        }
        break;
    case 1:
        boss_hover(e, hero, ground);
        break;
    case 2:
        e->y += 4 * FP;
        if (e->y >= low) {
            e->y = low;
            e->state = 3;
            e->timer = 80;
            e->dir = (int8_t)(hero->x < e->x ? -1 : 1);
            dash_sound(SND_SPRING);
        }
        break;
    case 3:
        e->x += e->dir * (2 * FP + (6 - e->hp) * 64);
        if (e->x < 36 * FP || e->x > (dash_world.width - 36) * FP) {
            e->dir = (int8_t)-e->dir;
            e->x = clamp(e->x, 36 * FP, (dash_world.width - 36) * FP);
        }
        if (--e->timer <= 0) {
            e->state = 4;
        }
        break;
    case 4:
        e->y -= 3 * FP;
        if (e->y <= hover) {
            e->y = hover;
            e->state = 1;
            e->timer = (int16_t)(100 - (6 - e->hp) * 10);
        }
        break;
    default:
        if (e->timer % 8 == 0) {
            spawn(ENT_POOF, e->x + (int32_t)(gs_rand_below(40) * FP) - 20 * FP,
                  e->y + (int32_t)(gs_rand_below(30) * FP) - 15 * FP);
            dash_sound(SND_POP);
        }
        if (--e->timer <= 0) {
            become(e, ENT_POOF);
            dash_world.boss_beaten = true;
            dash_world.cleared = true;
            dash_sound(SND_CLEAR);
        }
        break;
    }
}

static void hit_boss(Entity *e, Hero *hero, bool jump_down)
{
    bool open = e->state == 2 || e->state == 3;
    if (e->state >= 5 || e->flash > 0) {
        return;
    }
    if (open && (hero_stomps(hero, e->y >> 8) || hero_attacking(hero))) {
        e->hp--;
        dash_world.boss_hp = e->hp;
        e->flash = 30;
        dash_sound(SND_BOSS_HIT);
        if (hero->ground) {
            hero->gsp = -hero->gsp / 2;
            hero->attack = 0;
        } else {
            bounce(hero, jump_down);
            hero->vx = hero->x < e->x ? -3 * FP : 3 * FP;
        }
        if (e->hp == 0) {
            e->state = 5;
            e->timer = 60;
        } else {
            e->state = 4;
        }
        return;
    }
    hero_hurt();
}

static void update_entities(Hero *hero, bool jump_down)
{
    DashWorld *w = &dash_world;
    int32_t hx = hero->x >> 8;
    int32_t hy = hero->y >> 8;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &w->entities[i];
        if (e->kind == ENT_NONE) {
            continue;
        }
        int32_t ex = e->x >> 8;
        if (ex < w->cam_x - 160 || ex > w->cam_x + ACTIVE_AHEAD) {
            if (e->kind == ENT_SPARK || e->kind == ENT_POOF || e->kind == ENT_SHOT) {
                e->kind = ENT_NONE;
            }
            continue;
        }
        int32_t reach = 7;
        switch (e->kind) {
        case ENT_BUG:
            update_bug(e);
            break;
        case ENT_DRONE:
            update_drone(e);
            break;
        case ENT_BOSS:
            update_boss(e, hero);
            reach = 17;
            break;
        case ENT_SHOT:
            e->vy += 64;
            e->y += e->vy;
            reach = 4;
            {
                int32_t floor = world_floor(e->x >> 8);
                if (floor < NONE_Y && (e->y >> 8) >= floor - 4) {
                    become(e, ENT_POOF);
                }
            }
            break;
        default:
            if (--e->timer <= 0) {
                e->kind = ENT_NONE;
            }
            continue;
        }
        if (hero->dead || e->kind == ENT_POOF) {
            continue;
        }
        int32_t dx = (e->x >> 8) - hx;
        int32_t dy = (e->y >> 8) - hy;
        int32_t r = HERO_R + reach;
        if (dx * dx + dy * dy >= r * r) {
            continue;
        }
        if (e->kind == ENT_BOSS) {
            hit_boss(e, hero, jump_down);
        } else if (e->kind == ENT_SHOT) {
            hero_hurt();
        } else if (hero_stomps(hero, e->y >> 8) || hero_attacking(hero)) {
            become(e, ENT_POOF);
            dash_sound(SND_POP);
            if (!hero->ground && hero->loop < 0) {
                bounce(hero, jump_down);
            }
        } else {
            hero_hurt();
        }
    }
}

static void update_objects_anim(void)
{
    DashWorld *w = &dash_world;
    w->notes_anim = (w->frames & 3) == 0;
    for (int i = w->obj_lo; i < w->obj_hi; i++) {
        uint8_t state = w->obj_state[i];
        if ((state & OS_ANIM_MASK) != 0) {
            state = (uint8_t)(state - 0x10);
            if ((state & OS_ANIM_MASK) == 0) {
                state |= OS_CHANGED;
            }
            w->obj_state[i] = state;
        }
        if (w->level->objects[i].kind == OBJ_GOAL && (w->frames & 7) == 0) {
            w->obj_state[i] |= OS_CHANGED;
        }
    }
}

static void hero_input(Hero *hero, const DashControls *in)
{
    int32_t before = hero->spin;
    for (int i = SPIN_WINDOW - 1; i > 0; i--) {
        hero->recent[i] = hero->recent[i - 1];
    }
    hero->recent[0] = (int8_t)clamp(in->wheel, -127, 127);
    int32_t sum = 0;
    for (int i = 0; i < SPIN_WINDOW; i++) {
        sum += hero->recent[i];
    }
    int32_t fresh = (hero->recent[0] + hero->recent[1]) * FP / 2;
    hero->spin = sum * FP / SPIN_WINDOW;
    if (abs32(fresh) >= FP && abs32(fresh) * 2 > abs32(hero->spin) * 3 && (fresh > 0) == (sum > 0)) {
        hero->spin = fresh;
    }
    if (in->wheel != 0) {
        int32_t surprise = in->wheel * FP - before;
        if (abs32(in->wheel) >= KICK_MIN && abs32(surprise) >= 2 * FP && hero->ground && hero->loop < 0 &&
            !hero->charging && (hero->gsp == 0 || (hero->gsp > 0) == (in->wheel > 0)) &&
            abs32(hero->gsp) < KICK_TOP) {
            hero->gsp = clamp(hero->gsp + surprise * KICK / FP, -KICK_TOP, KICK_TOP);
        }
    }
    if (in->wheel > 0) {
        hero->facing = 1;
    } else if (in->wheel < 0) {
        hero->facing = -1;
    }
    if (hero->ground && hero->loop < 0) {
        if (in->rev_down && abs32(hero->gsp) < 3 * FP) {
            if (!hero->charging) {
                hero->charge = 0;
            }
            hero->charging = true;
            if (hero->charge < CHARGE_MAX) {
                hero->charge++;
            }
            if (hero->charge % 6 == 1) {
                dash_sound(SND_REV);
            }
        } else if (hero->charging && !in->rev_down) {
            hero->charging = false;
            hero->gsp = hero->facing * (6 * FP + hero->charge * 6 * FP / CHARGE_MAX);
            hero->attack = 45;
            hero->charge = 0;
            dash_sound(SND_DASH);
        }
        if (in->jump_pressed && !hero->charging) {
            update_slope(hero);
            hero->vx = hero->gsp * hero->cosv / FP;
            hero->vy = hero->gsp * hero->sinv / FP - JUMP;
            hero->vy = hero->vy < -JUMP - 2 * FP ? -JUMP - 2 * FP : hero->vy;
            hero->ground = false;
            hero->jumping = true;
            dash_sound(SND_JUMP);
        }
    } else {
        hero->charging = false;
    }
}

void world_step(const DashControls *in)
{
    DashWorld *w = &dash_world;
    Hero *hero = &w->hero;
    w->old_cam_x = w->cam_x;
    w->old_cam_y = w->cam_y;
    w->frames++;
    if (hero->dead) {
        hero->vy = hero->vy + GRAVITY > FALL_MAX ? FALL_MAX : hero->vy + GRAVITY;
        hero->y += hero->vy;
        hero->rot += 900;
        update_objects_anim();
        update_entities(hero, false);
        return;
    }
    hero_input(hero, in);
    int32_t target = run_target(hero);
    if (hero->loop >= 0) {
        loop_physics(hero);
    } else if (hero->ground) {
        ground_physics(hero, target);
    } else {
        air_physics(hero, target, in->jump_down);
    }
    if (hero->ground || hero->loop >= 0) {
        if (abs32(hero->gsp) > FP / 2) {
            hero->facing = (int8_t)(hero->gsp > 0 ? 1 : -1);
        }
        hero->rot += hero->charging ? 2400 : hero->gsp * 4;
    } else {
        hero->rot += hero->vx * 4;
    }
    if (hero->invuln > 0) {
        hero->invuln--;
    }
    if (hero->attack > 0) {
        hero->attack--;
    }
    if (hero->stuck > 0) {
        hero->stuck--;
    }
    world_camera(false);
    update_objects_anim();
    touch_objects(hero, in->jump_down);
    update_entities(hero, in->jump_down);
    if ((hero->y >> 8) > w->bottom) {
        kill_hero();
    }
}

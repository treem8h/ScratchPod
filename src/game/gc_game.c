#include <string.h>

#include "gc_internal.h"

GcGame gc;

enum {
    SHOT_SPEED = 8 << GC_Q,
    FAST_SHOT = 11 << GC_Q,
    SHOT_SUBSTEP = 4 << GC_Q,
    MUZZLE = 14,
    HIT_Q4 = 14 * 16,
    GAP_Q4 = 9 * 16,
    COOLDOWN = 8,
    SLOW_STEPS = 420,
    REVERSE_STEPS = 150,
    AIM_STEPS = 900,
    BLAST_Q4 = 36 * 16,
    INTRO_STEPS = 110,
    CLEAR_STEPS = 180,
    LOSE_GRACE = 50,
    MENU_ITEMS = 6,
    GAIN_ONE = 256,
    GAIN_SLOW = 128,
    GAIN_QUICK = 320,
    GAIN_FAST = 512,
    QUIET_MS = 400,
    QUICK_PER_SECOND = 30,
    TURN = 1024,
    RUSH_PERCENT = 30,
    DANGER_START = 204,
    SAVE_MAGIC = 0x31534347u,
    LOSE_MOTOR = 6 << GC_Q,
    STEPS_PER_SECOND = 60,
    MAX_CATCH_UP = 4
};

uint8_t gc_level_total(void)
{
    return gc.asset_levels != 0 ? gc.asset_levels : GC_BUILTIN_LEVELS;
}

static uint32_t pick(uint32_t mask)
{
    uint32_t count = 0;
    for (uint32_t bits = mask; bits != 0; bits &= bits - 1) {
        count++;
    }
    uint32_t chosen = random_below(&gc.random, count);
    for (uint8_t color = 0; color < GC_COLORS; color++) {
        if ((mask & (1u << color)) != 0 && chosen-- == 0) {
            return color;
        }
    }
    return 0;
}

uint32_t gc_present_colors(void)
{
    uint32_t mask = 0;
    for (int t = 0; t < gc.track_count; t++) {
        for (int i = 0; i < gc.tracks[t].n; i++) {
            mask |= 1u << gc.tracks[t].d[i].color;
        }
    }
    return mask;
}

static uint8_t pick_color(void)
{
    uint32_t mask = gc_present_colors();
    return (uint8_t)pick(mask != 0 ? mask : (1u << gc.colors) - 1);
}

static void refresh_colors(void)
{
    uint32_t mask = gc_present_colors();
    if (mask == 0) {
        return;
    }
    if ((mask & (1u << gc.current)) == 0) {
        gc.current = (uint8_t)pick(mask);
    }
    if ((mask & (1u << gc.next)) == 0) {
        gc.next = (uint8_t)pick(mask);
    }
}

void gc_invalidate(void)
{
    gc.full_dirty = true;
}

static uint8_t prepare_level(uint8_t level)
{
    uint8_t count = gc_level_total();
    uint8_t base = (uint8_t)(level % count);
    GcLevel *def = &gc.def;
    if (!gc_asset_level(base, def)) {
        gc_builtin_level(base, def);
    }
    gc.shooter_x = def->shooter_x;
    gc.shooter_y = def->shooter_y;
    uint16_t first = 0;
    gc.track_count = 0;
    for (int p = 0; p < def->paths; p++) {
        GcTrack *track = &gc.tracks[gc.track_count];
        uint16_t samples = 0;
        int32_t length = 0;
        if (!gc_sample_path((const int16_t(*)[2])def->points[p], def->counts[p], first, &samples,
                            &length)) {
            continue;
        }
        *track = (GcTrack){.first = first,
                           .count = samples,
                           .length = length,
                           .last_color = GC_COLORS,
                           .rushing = true};
        first = (uint16_t)(first + samples);
        gc.track_count++;
    }
    return base;
}

static void show_title(void)
{
    gc.mode = GC_TITLE;
    gc.dot_count = 0;
    for (int i = 0; i < GC_MAX_SHOTS; i++) {
        gc.shots[i].live = false;
    }
    uint8_t base = prepare_level(gc.start_level);
    if (!gc_load_background(GC_BUILTIN_LEVELS) && !gc_load_background(base)) {
        gc_make_background();
    }
    gc_invalidate();
}

void gc_boot(const Font *small, const Font *big, uint32_t seed)
{
    memset(&gc, 0, sizeof gc);
    gc.small = small;
    gc.big = big;
    gc.random = random_seeded(seed | 1u);
    gc.sound_on = true;
    gc.unlocked = 1;
    gc.angle = TURN * 3 / 4;
    gc.aim_q8 = gc.angle << 8;
    gc.guide = GC_GUIDE_SHORT;
    gc_make_sprites();
}

void gc_title(void)
{
    show_title();
}

void gc_load_save(const uint8_t *bytes, uint32_t length)
{
    if (length < GC_SAVE_BYTES) {
        return;
    }
    uint32_t magic = (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
                     (uint32_t)bytes[3] << 24;
    uint32_t sum = 0;
    for (int i = 0; i < GC_SAVE_BYTES - 1; i++) {
        sum += bytes[i];
    }
    if (magic != SAVE_MAGIC || (uint8_t)sum != bytes[GC_SAVE_BYTES - 1]) {
        return;
    }
    gc.best = (uint32_t)bytes[4] | (uint32_t)bytes[5] << 8 | (uint32_t)bytes[6] << 16 |
              (uint32_t)bytes[7] << 24;
    gc.unlocked = bytes[8] == 0 ? 1 : bytes[8] > gc_level_total() ? gc_level_total() : bytes[8];
    gc.sound_on = bytes[9] != 0;
    gc.start_level = (uint8_t)(bytes[10] < gc.unlocked ? bytes[10] : 0);
    gc.best_combo = bytes[11];
    if (bytes[12] >= GC_SAVE_VERSION) {
        gc.guide = bytes[13] <= GC_GUIDE_FULL ? bytes[13] : GC_GUIDE_SHORT;
        gc.aim_fast = bytes[14] != 0;
    }
}

void gc_save(uint8_t bytes[GC_SAVE_BYTES])
{
    memset(bytes, 0, GC_SAVE_BYTES);
    uint32_t words[2] = {SAVE_MAGIC, gc.best};
    for (int i = 0; i < 8; i++) {
        bytes[i] = (uint8_t)(words[i / 4] >> (8 * (i % 4)));
    }
    bytes[8] = gc.unlocked;
    bytes[9] = gc.sound_on ? 1 : 0;
    bytes[10] = gc.start_level;
    bytes[11] = gc.best_combo;
    bytes[12] = GC_SAVE_VERSION;
    bytes[13] = gc.guide;
    bytes[14] = gc.aim_fast ? 1 : 0;
    uint32_t sum = 0;
    for (int i = 0; i < GC_SAVE_BYTES - 1; i++) {
        sum += bytes[i];
    }
    bytes[GC_SAVE_BYTES - 1] = (uint8_t)sum;
    gc.save_dirty = false;
}

static int32_t per_step(int32_t pixels_per_second)
{
    return (pixels_per_second << GC_Q) / STEPS_PER_SECOND;
}

void gc_start_level(uint8_t level)
{
    uint8_t base = prepare_level(level);
    int32_t loop = level / gc_level_total();
    const GcLevel *def = &gc.def;
    gc.level = level;
    gc.colors = (uint8_t)(def->colors + loop > GC_COLORS ? GC_COLORS : def->colors + loop);
    gc.speed = per_step(def->speed) * (100 + 15 * loop) / 100;
    gc.rush = per_step(def->rush);
    for (int t = 0; t < gc.track_count; t++) {
        gc.tracks[t].to_spawn = def->discs;
    }
    gc.total_discs = (uint32_t)def->discs * gc.track_count;
    gc.popped = 0;
    gc.level_score = 0;
    gc.slow = gc.reverse = gc.aim = 0;
    gc.combo = gc.streak = 0;
    gc.danger = 0;
    gc.cooldown = 0;
    gc.shots_live = 0;
    for (int i = 0; i < GC_MAX_SHOTS; i++) {
        gc.shots[i].live = false;
    }
    for (int i = 0; i < GC_MAX_FX; i++) {
        gc.fx[i].life = 0;
    }
    gc.dot_count = 0;
    gc.current = (uint8_t)random_below(&gc.random, gc.colors);
    gc.next = (uint8_t)random_below(&gc.random, gc.colors);
    if (!gc_load_background(base)) {
        gc_make_background();
    }
    gc.mode = GC_INTRO;
    gc.timer = INTRO_STEPS;
    gc_invalidate();
}

static void new_game(void)
{
    gc.score = 0;
    gc.lives = GC_LIVES;
    gc.new_best = false;
    gc_start_level(gc.start_level);
}

int32_t gc_aim_gain(int32_t counts, uint32_t dt_ms, uint32_t quiet_ms)
{
    int32_t magnitude = counts < 0 ? -counts : counts;
    uint32_t window = dt_ms < 8 ? 8 : dt_ms;
    int32_t gain = gc.aim_fast ? GAIN_FAST : GAIN_ONE;
    if (magnitude == 1 && quiet_ms >= QUIET_MS) {
        return gain / 2;
    }
    if ((uint32_t)magnitude * 1000u >= QUICK_PER_SECOND * (window + quiet_ms)) {
        return gain * GAIN_QUICK / GAIN_ONE;
    }
    return gain;
}

void gc_wheel(int32_t counts, uint32_t dt_ms)
{
    if (counts == 0) {
        uint32_t quiet = gc.wheel_quiet_ms + dt_ms;
        gc.wheel_quiet_ms = (uint16_t)(quiet > 60000u ? 60000u : quiet);
        return;
    }
    uint32_t quiet = gc.wheel_quiet_ms;
    gc.wheel_quiet_ms = 0;
    if (gc.mode == GC_TITLE) {
        int32_t level = gc.start_level + counts;
        int32_t top = gc.unlocked > 0 ? gc.unlocked - 1 : 0;
        level = level < 0 ? 0 : level > top ? top : level;
        if (level != gc.start_level) {
            gc.start_level = (uint8_t)level;
            show_title();
        }
        return;
    }
    if (gc.mode == GC_PAUSE) {
        gc.menu = (uint8_t)((gc.menu + MENU_ITEMS + (counts > 0 ? 1 : -1)) % MENU_ITEMS);
        return;
    }
    int32_t gain = gc_aim_gain(counts, dt_ms, quiet);
    gc.aim_q8 = (gc.aim_q8 + counts * gain * (TURN / 8) / (GC_WHEEL_COUNTS_PER_TURN * GAIN_ONE / 2048)) &
                ((TURN << 8) - 1);
}

int32_t gc_aim(void)
{
    return (gc.aim_q8 + 128) >> 8 & (TURN - 1);
}

static void follow_aim(void)
{
    int32_t delta = ((gc_aim() - gc.angle + TURN / 2) & (TURN - 1)) - TURN / 2;
    gc.angle = (gc.angle + delta - delta / 4) & (TURN - 1);
}

static void fire(void)
{
    if (gc.cooldown > 0) {
        return;
    }
    for (int i = 0; i < GC_MAX_SHOTS; i++) {
        GcShot *shot = &gc.shots[i];
        if (shot->live) {
            continue;
        }
        int32_t c = gc_cos(gc_aim());
        int32_t s = gc_sin(gc_aim());
        int32_t speed = gc.aim > 0 ? FAST_SHOT : SHOT_SPEED;
        *shot = (GcShot){.x = (gc.shooter_x << GC_Q) + ((c * MUZZLE) >> 6),
                         .y = (gc.shooter_y << GC_Q) + ((s * MUZZLE) >> 6),
                         .vx = (c * speed) >> 14,
                         .vy = (s * speed) >> 14,
                         .color = gc.current,
                         .live = true,
                         .drawn = shot->drawn};
        gc.current = gc.next;
        gc.next = pick_color();
        gc.cooldown = COOLDOWN;
        gc_sfx(GC_SFX_SHOOT, 0);
        return;
    }
}

void gc_pause(void)
{
    if (gc.mode == GC_PLAY || gc.mode == GC_INTRO) {
        gc.paused_from = gc.mode;
        gc.mode = GC_PAUSE;
        gc.menu = 0;
    }
}

static void menu_select(void)
{
    switch (gc.menu) {
    case 0:
        gc.mode = gc.paused_from;
        break;
    case 1:
        gc.score -= gc.score >= gc.level_score ? gc.level_score : gc.score;
        gc_start_level(gc.level);
        break;
    case 2:
        gc.sound_on = !gc.sound_on;
        gc.save_dirty = true;
        break;
    case 3:
        gc.aim_fast = !gc.aim_fast;
        gc.save_dirty = true;
        break;
    case 4:
        gc.guide = (uint8_t)((gc.guide + 1) % (GC_GUIDE_FULL + 1));
        gc.save_dirty = true;
        break;
    default:
        gc.exit_requested = true;
        gc.save_dirty = true;
        break;
    }
}

void gc_key(GcKey key)
{
    switch (gc.mode) {
    case GC_TITLE:
        if (key == GC_KEY_FIRE) {
            new_game();
        } else if (key == GC_KEY_BACK) {
            gc.exit_requested = true;
        }
        break;
    case GC_INTRO:
    case GC_PLAY:
        if (key == GC_KEY_FIRE && gc.mode == GC_PLAY) {
            fire();
        } else if (key == GC_KEY_SWAP) {
            uint8_t held = gc.current;
            gc.current = gc.next;
            gc.next = held;
            gc_sfx(GC_SFX_SWAP, 0);
        } else if (key == GC_KEY_BACK) {
            gc_pause();
        }
        break;
    case GC_PAUSE:
        if (key == GC_KEY_FIRE) {
            menu_select();
        } else if (key == GC_KEY_SWAP) {
            gc.menu = (uint8_t)((gc.menu + 1) % MENU_ITEMS);
        } else {
            gc.exit_requested = true;
            gc.save_dirty = true;
        }
        break;
    case GC_CLEAR:
        if (key == GC_KEY_FIRE && gc.timer > 20) {
            gc.timer = 20;
        }
        break;
    case GC_OVER:
        if (key == GC_KEY_FIRE) {
            show_title();
        } else if (key == GC_KEY_BACK) {
            gc.exit_requested = true;
        }
        break;
    case GC_LOSE:
        break;
    }
}

static void activate(uint8_t power, int x, int y)
{
    switch (power) {
    case GC_POWER_SLOW:
        gc.slow = SLOW_STEPS;
        gc.reverse = 0;
        break;
    case GC_POWER_REVERSE:
        gc.reverse = REVERSE_STEPS;
        break;
    case GC_POWER_AIM:
        gc.aim = AIM_STEPS;
        break;
    default:
        break;
    }
    gc_fx_add(GC_FX_WORD, x, y - 12, 7, power);
    gc_sfx(GC_SFX_POWER, power);
}

static void blast(int x, int y)
{
    gc_fx_add(GC_FX_BLAST, x, y, 7, 0);
    for (int t = 0; t < gc.track_count; t++) {
        GcTrack *track = &gc.tracks[t];
        for (int i = track->n - 1; i >= 0; i--) {
            GcDisc *disc = &track->d[i];
            int32_t dx = disc->x - x * 16;
            int32_t dy = disc->y - y * 16;
            if (disc->s >= 0 && dx * dx + dy * dy < BLAST_Q4 * BLAST_Q4) {
                gc_fx_add(GC_FX_POP, disc->x >> 4, disc->y >> 4, disc->color, 0);
                gc_track_remove(track, i, 1);
                gc.score += 10;
                gc.level_score += 10;
                gc.popped++;
            }
        }
    }
}

static void pop(GcTrack *track, int low, int count, bool combo, uint8_t gaps)
{
    gc.combo = combo ? (uint8_t)(gc.combo < 99 ? gc.combo + 1 : 99) : 1;
    gc.best_combo = gc.combo > gc.best_combo ? gc.combo : gc.best_combo;
    if (!combo) {
        gc.streak = (uint8_t)(gc.streak < 99 ? gc.streak + 1 : 99);
    }
    uint32_t points = (uint32_t)count * 10u * gc.combo;
    points += count > 3 ? (uint32_t)(count - 3) * 20u : 0;
    points += (uint32_t)gaps * 100u;
    points += gc.streak >= 3 ? (uint32_t)gc.streak * 10u : 0;
    gc.score += points;
    gc.level_score += points;
    gc.popped += (uint32_t)count;
    GcDisc *middle = &track->d[low + count / 2];
    gc_fx_add(GC_FX_SCORE, middle->x >> 4, middle->y >> 4, middle->color, (int32_t)points);
    if (gc.combo >= 2) {
        gc_fx_add(GC_FX_WORD, middle->x >> 4, (middle->y >> 4) - 14, 7, GC_WORD_COMBO + gc.combo);
    } else if (gaps > 0) {
        gc_fx_add(GC_FX_WORD, middle->x >> 4, (middle->y >> 4) - 14, 7, GC_WORD_GAP);
    }
    uint8_t powers[4];
    int16_t where[4][2];
    int power_count = 0;
    for (int i = low; i < low + count; i++) {
        GcDisc *disc = &track->d[i];
        gc_fx_add(GC_FX_POP, disc->x >> 4, disc->y >> 4, disc->color, 0);
        if (disc->power != GC_POWER_NONE && power_count < 4) {
            powers[power_count] = disc->power;
            where[power_count][0] = (int16_t)(disc->x >> 4);
            where[power_count][1] = (int16_t)(disc->y >> 4);
            power_count++;
        }
    }
    gc_track_remove(track, low, count);
    gc_sfx(GC_SFX_POP, gc.combo);
    for (int i = 0; i < power_count; i++) {
        if (powers[i] == GC_POWER_BOMB) {
            blast(where[i][0], where[i][1]);
        }
        activate(powers[i], where[i][0], where[i][1]);
    }
    refresh_colors();
}

static void checks(void)
{
    for (int t = 0; t < gc.track_count; t++) {
        GcTrack *track = &gc.tracks[t];
        for (int i = 0; i < track->n; i++) {
            GcDisc *disc = &track->d[i];
            if ((disc->flags & GC_FLAG_CHECK) == 0) {
                continue;
            }
            bool combo = (disc->flags & GC_FLAG_COMBO) != 0;
            uint8_t gaps = disc->gaps;
            disc->flags = (uint8_t)(disc->flags & ~(GC_FLAG_CHECK | GC_FLAG_COMBO));
            disc->gaps = 0;
            int low = 0;
            int count = gc_track_run(track, i, &low);
            if (count >= 3 && track->d[low].s >= 0) {
                pop(track, low, count, combo, gaps);
                i = -1;
            } else if (!combo) {
                gc.streak = 0;
            }
        }
    }
}

static bool hit_disc(const GcShot *shot, int *track_index, int *disc_index)
{
    int32_t best = HIT_Q4 * HIT_Q4;
    bool found = false;
    int32_t x = shot->x >> 4;
    int32_t y = shot->y >> 4;
    for (int t = 0; t < gc.track_count; t++) {
        const GcTrack *track = &gc.tracks[t];
        for (int i = 0; i < track->n; i++) {
            const GcDisc *disc = &track->d[i];
            int32_t dx = disc->x - x;
            int32_t dy = disc->y - y;
            if (disc->s < 0 || dx >= HIT_Q4 || dx <= -HIT_Q4 || dy >= HIT_Q4 || dy <= -HIT_Q4) {
                continue;
            }
            int32_t distance = dx * dx + dy * dy;
            if (distance < best) {
                best = distance;
                *track_index = t;
                *disc_index = i;
                found = true;
            }
        }
    }
    return found;
}

static int8_t clamp8(int32_t value)
{
    return (int8_t)(value > 100 ? 100 : value < -100 ? -100 : value);
}

static void land(const GcShot *shot, int t, int j)
{
    GcTrack *track = &gc.tracks[t];
    GcDisc *hit = &track->d[j];
    int32_t ax;
    int32_t ay;
    int32_t bx;
    int32_t by;
    gc_path_point(track, hit->s - (2 << GC_Q), &ax, &ay);
    gc_path_point(track, hit->s + (2 << GC_Q), &bx, &by);
    int32_t rx = (shot->x >> 4) - hit->x;
    int32_t ry = (shot->y >> 4) - hit->y;
    bool after = rx * (bx - ax) + ry * (by - ay) > 0;
    int at = after ? j + 1 : j;
    int32_t s = hit->s + GC_D;
    if (!after) {
        bool room = j > 0 && hit->s - track->d[j - 1].s >= 2 * GC_D;
        s = (j == 0 || room) ? hit->s - GC_D : hit->s;
    }
    int index = gc_track_insert(track, at, s, shot->color);
    if (index < 0) {
        return;
    }
    GcDisc *disc = &track->d[index];
    int32_t x;
    int32_t y;
    gc_path_point(track, s, &x, &y);
    disc->x = (int16_t)x;
    disc->y = (int16_t)y;
    disc->land_x = clamp8(((shot->x >> 4) - x) >> 4);
    disc->land_y = clamp8(((shot->y >> 4) - y) >> 4);
    disc->gaps = shot->gaps;
    disc->flags = (disc->land_x == 0 && disc->land_y == 0) ? GC_FLAG_CHECK : GC_FLAG_LAND;
    gc_sfx(GC_SFX_LAND, 0);
}

static bool near_gap(const GcShot *shot)
{
    int32_t x = shot->x >> 4;
    int32_t y = shot->y >> 4;
    for (int t = 0; t < gc.track_count; t++) {
        const GcTrack *track = &gc.tracks[t];
        for (int i = 1; i < track->n; i++) {
            if (gc_touching(track, i) || track->d[i - 1].s < 0) {
                continue;
            }
            for (int32_t s = track->d[i - 1].s + GC_D / 2; s < track->d[i].s - GC_D / 2;
                 s += 6 << GC_Q) {
                int32_t px;
                int32_t py;
                gc_path_point(track, s, &px, &py);
                int32_t dx = px - x;
                int32_t dy = py - y;
                if (dx * dx + dy * dy < GAP_Q4 * GAP_Q4) {
                    return true;
                }
            }
        }
    }
    return false;
}

static void move_shots(void)
{
    gc.shots_live = 0;
    for (int i = 0; i < GC_MAX_SHOTS; i++) {
        GcShot *shot = &gc.shots[i];
        if (!shot->live) {
            continue;
        }
        int32_t speed = gc.aim > 0 ? FAST_SHOT : SHOT_SPEED;
        int substeps = (int)((speed + SHOT_SUBSTEP - 1) / SHOT_SUBSTEP);
        for (int k = 0; k < substeps && shot->live; k++) {
            shot->x += shot->vx / substeps;
            shot->y += shot->vy / substeps;
            int32_t x = shot->x >> GC_Q;
            int32_t y = shot->y >> GC_Q;
            if (x < -8 || x > GC_W + 8 || y < GC_HUD - 4 || y > GC_H + 8) {
                shot->live = false;
                gc.streak = 0;
                break;
            }
            int t = 0;
            int j = 0;
            if (hit_disc(shot, &t, &j)) {
                land(shot, t, j);
                shot->live = false;
            }
        }
        if (shot->live) {
            bool in = near_gap(shot);
            if (in && !shot->in_gap && shot->gaps < 3) {
                shot->gaps++;
            }
            shot->in_gap = in;
            gc.shots_live++;
        }
    }
}

static int32_t front_of(const GcTrack *track)
{
    return track->n > 0 ? track->d[track->n - 1].s : -1;
}

static int32_t motor_for(const GcTrack *track)
{
    if (gc.mode == GC_LOSE) {
        return LOSE_MOTOR;
    }
    int32_t motor = track->rushing ? gc.rush : gc.speed;
    if (gc.slow > 0 && !track->rushing) {
        motor = motor * 2 / 5;
    }
    int32_t progress = front_of(track) * 256 / track->length;
    if (progress > DANGER_START && !track->rushing) {
        motor += motor * (progress - DANGER_START) / 170;
    }
    if (gc.reverse > 0) {
        motor = -(gc.speed * 3 / 2);
    }
    return motor;
}

static void update_danger(void)
{
    int32_t worst = 0;
    for (int t = 0; t < gc.track_count; t++) {
        const GcTrack *track = &gc.tracks[t];
        int32_t progress = front_of(track) * 256 / track->length;
        worst = progress > worst ? progress : worst;
    }
    gc.danger = (uint8_t)(worst > DANGER_START ? (worst - DANGER_START) * 255 / (256 - DANGER_START)
                                                : 0);
    if (gc.danger > 0 && gc.mode == GC_PLAY) {
        uint32_t period = 48u - gc.danger / 8u;
        if (++gc.danger_beat >= period) {
            gc.danger_beat = 0;
            gc_sfx(GC_SFX_DANGER, gc.danger);
        }
    }
}

static void step_tracks(void)
{
    for (int t = 0; t < gc.track_count; t++) {
        GcTrack *track = &gc.tracks[t];
        gc_track_step(track, motor_for(track));
        if (track->rushing &&
            (front_of(track) >= track->length / 100 * RUSH_PERCENT || track->to_spawn == 0)) {
            track->rushing = false;
        }
    }
}

static void lose(void)
{
    gc.mode = GC_LOSE;
    gc.timer = LOSE_GRACE;
    for (int t = 0; t < gc.track_count; t++) {
        gc.tracks[t].to_spawn = 0;
        gc.tracks[t].rushing = false;
    }
    for (int i = 0; i < GC_MAX_SHOTS; i++) {
        gc.shots[i].live = false;
    }
    gc.slow = gc.reverse = gc.aim = 0;
    gc_sfx(GC_SFX_LOSE, 0);
}

static void finish_game(void)
{
    if (gc.score > gc.best) {
        gc.best = gc.score;
        gc.new_best = true;
    }
    gc.mode = GC_OVER;
    gc.save_dirty = true;
}

static void play_step(void)
{
    step_tracks();
    checks();
    move_shots();
    update_danger();
    bool empty = true;
    for (int t = 0; t < gc.track_count; t++) {
        const GcTrack *track = &gc.tracks[t];
        if (track->n > 0 && front_of(track) >= track->length) {
            lose();
            return;
        }
        empty = empty && track->n == 0 && track->to_spawn == 0;
    }
    if (empty && gc.shots_live == 0) {
        uint32_t bonus = 500u + 100u * gc.level;
        gc.score += bonus;
        gc.level_score += bonus;
        gc.mode = GC_CLEAR;
        gc.timer = CLEAR_STEPS;
        gc.danger = 0;
        gc_sfx(GC_SFX_CLEAR, 0);
    }
}

static void lose_step(void)
{
    step_tracks();
    bool empty = true;
    for (int t = 0; t < gc.track_count; t++) {
        GcTrack *track = &gc.tracks[t];
        while (track->n > 0 && front_of(track) >= track->length) {
            gc_track_remove(track, track->n - 1, 1);
        }
        empty = empty && track->n == 0;
    }
    if (!empty || --gc.timer > 0) {
        return;
    }
    gc.lives--;
    if (gc.lives == 0) {
        finish_game();
    } else {
        gc.score -= gc.score >= gc.level_score ? gc.level_score : gc.score;
        gc_start_level(gc.level);
    }
}

static void age_fx(void)
{
    for (int i = 0; i < GC_MAX_FX; i++) {
        GcFx *fx = &gc.fx[i];
        if (fx->life == 0) {
            continue;
        }
        if (++fx->age >= fx->life) {
            fx->life = 0;
            gc_dirty_add(fx->box);
            fx->box = (GcBox){0, 0, 0, 0};
            fx->sig = 0;
        }
    }
}

void gc_step(void)
{
    follow_aim();
    gc.clock++;
    gc.stats.steps++;
    switch (gc.mode) {
    case GC_INTRO:
        step_tracks();
        if (--gc.timer == 0) {
            gc.mode = GC_PLAY;
        }
        break;
    case GC_PLAY:
        play_step();
        break;
    case GC_CLEAR:
        if (--gc.timer == 0) {
            uint8_t next = (uint8_t)(gc.level + 1);
            uint8_t want = (uint8_t)(next + 1 > gc_level_total() ? gc_level_total() : next + 1);
            if (want > gc.unlocked) {
                gc.unlocked = want;
                gc.save_dirty = true;
            }
            if (gc.score > gc.best) {
                gc.best = gc.score;
                gc.new_best = true;
                gc.save_dirty = true;
            }
            gc_start_level(next);
        }
        break;
    case GC_LOSE:
        lose_step();
        break;
    default:
        break;
    }
    if (gc.mode != GC_PAUSE) {
        age_fx();
        gc.cooldown = gc.cooldown > 0 ? (uint8_t)(gc.cooldown - 1) : 0;
        if (gc.mode == GC_PLAY) {
            gc.slow = gc.slow > 0 ? (uint16_t)(gc.slow - 1) : 0;
            gc.reverse = gc.reverse > 0 ? (uint16_t)(gc.reverse - 1) : 0;
            gc.aim = gc.aim > 0 ? (uint16_t)(gc.aim - 1) : 0;
        }
    }
}

void gc_tick(uint32_t dt_us)
{
    gc.step_rest += dt_us;
    if (gc.step_rest > MAX_CATCH_UP * GC_STEP_US) {
        gc.step_rest = MAX_CATCH_UP * GC_STEP_US;
    }
    while (gc.step_rest >= GC_STEP_US) {
        gc.step_rest -= GC_STEP_US;
        gc_step();
    }
}

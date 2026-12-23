#include "gc_internal.h"

enum {
    ATTRACT_ACCEL = 40,
    ATTRACT_MAX = 6 << GC_Q,
    PUSH_MAX = 3 << GC_Q,
    POWER_CHANCE = 24
};

bool gc_touching(const GcTrack *track, int index)
{
    return index > 0 && track->d[index].s - track->d[index - 1].s <= GC_TOUCH;
}

void gc_track_place(GcTrack *track)
{
    for (int i = 0; i < track->n; i++) {
        GcDisc *disc = &track->d[i];
        int32_t x;
        int32_t y;
        gc_path_point(track, disc->s, &x, &y);
        disc->x = (int16_t)x;
        disc->y = (int16_t)y;
    }
}

int gc_track_insert(GcTrack *track, int at, int32_t s, uint8_t color)
{
    if (track->n >= GC_MAX_DISCS) {
        return -1;
    }
    for (int i = track->n; i > at; i--) {
        track->d[i] = track->d[i - 1];
    }
    track->d[at] = (GcDisc){.s = s, .color = color};
    track->n++;
    return at;
}

void gc_track_remove(GcTrack *track, int from, int count)
{
    for (int i = from; i < from + count; i++) {
        gc_dirty_add(gc_disc_box(track->d[i].drawn));
    }
    for (int i = from; i + count < track->n; i++) {
        track->d[i] = track->d[i + count];
    }
    track->n = (uint16_t)(track->n - count);
}

int gc_track_run(const GcTrack *track, int index, int *low)
{
    uint8_t color = track->d[index].color;
    int lo = index;
    int hi = index;
    while (lo > 0 && track->d[lo - 1].color == color && gc_touching(track, lo)) {
        lo--;
    }
    while (hi + 1 < track->n && track->d[hi + 1].color == color && gc_touching(track, hi + 1)) {
        hi++;
    }
    *low = lo;
    return hi - lo + 1;
}

static uint8_t spawn_color(GcTrack *track)
{
    uint32_t roll = random_below(&gc.random, 5);
    if (roll < 2 && track->last_color < gc.colors) {
        return track->last_color;
    }
    track->last_color = (uint8_t)random_below(&gc.random, gc.colors);
    return track->last_color;
}

static void spawn(GcTrack *track)
{
    while (track->to_spawn > 0 && (track->n == 0 || track->d[0].s >= 0)) {
        int32_t s = track->n == 0 ? 0 : track->d[0].s - GC_D;
        if (gc_track_insert(track, 0, s, spawn_color(track)) < 0) {
            return;
        }
        track->to_spawn--;
        if (random_below(&gc.random, POWER_CHANCE) == 0) {
            track->d[0].power = (uint8_t)(1 + random_below(&gc.random, gc.level >= 2 ? 4 : 3));
        }
    }
}

static int segment_end(const GcTrack *track, int start)
{
    int end = start;
    while (end + 1 < track->n && gc_touching(track, end + 1)) {
        end++;
    }
    return end;
}

static void shift(GcTrack *track, int from, int to, int32_t by)
{
    for (int i = from; i <= to; i++) {
        track->d[i].s += by;
    }
}

static void attract(GcTrack *track)
{
    for (int i = 1; i < track->n; i++) {
        GcDisc *head = &track->d[i];
        if (gc_touching(track, i) || head->color != track->d[i - 1].color ||
            track->d[i - 1].s < 0) {
            head->vel = 0;
            continue;
        }
        int32_t vel = head->vel + ATTRACT_ACCEL;
        vel = vel > ATTRACT_MAX ? ATTRACT_MAX : vel;
        int32_t gap = head->s - track->d[i - 1].s - GC_D;
        int end = segment_end(track, i);
        if (vel >= gap - (GC_TOUCH - GC_D)) {
            shift(track, i, end, -gap);
            head->vel = 0;
            head->flags |= GC_FLAG_CHECK | GC_FLAG_COMBO;
        } else {
            shift(track, i, end, -vel);
            head->vel = (int16_t)vel;
        }
        i = end;
    }
}

static void push(GcTrack *track)
{
    for (int i = 1; i < track->n; i++) {
        int32_t need = track->d[i - 1].s + GC_D - track->d[i].s;
        if (need > 0) {
            track->d[i].s += need > PUSH_MAX ? PUSH_MAX : need;
        }
    }
}

static void land(GcTrack *track)
{
    for (int i = 0; i < track->n; i++) {
        GcDisc *disc = &track->d[i];
        if ((disc->flags & GC_FLAG_LAND) == 0) {
            continue;
        }
        disc->land_x = (int8_t)(disc->land_x * 5 / 8);
        disc->land_y = (int8_t)(disc->land_y * 5 / 8);
        if (disc->land_x == 0 && disc->land_y == 0) {
            disc->flags = (uint8_t)((disc->flags & ~GC_FLAG_LAND) | GC_FLAG_CHECK);
        }
    }
}

void gc_track_step(GcTrack *track, int32_t motor)
{
    spawn(track);
    if (track->n > 0) {
        if (motor < 0) {
            int32_t floor = -GC_D - track->d[0].s;
            motor = motor < floor ? (floor < 0 ? floor : 0) : motor;
        }
        shift(track, 0, segment_end(track, 0), motor);
    }
    attract(track);
    push(track);
    land(track);
    gc_track_place(track);
}

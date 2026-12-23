#include "game/gc.h"

enum {
    QUARTER = 256,
    TURN = 1024,
    SUBSTEPS = 32,
    SPACING_Q4 = 64,
    SAMPLE_FRACTION = 1 << GC_SAMPLE_SHIFT
};

int16_t gc_points[GC_POINTS][2];

static int32_t quarter_sin(int32_t q)
{
    int32_t t = q << 6;
    int32_t t2 = (t * t) >> 14;
    int32_t inner = 10584 - ((t2 * 1234) >> 14);
    return (t * (25736 - ((t2 * inner) >> 14))) >> 14;
}

int32_t gc_sin(int32_t angle)
{
    int32_t a = angle & (TURN - 1);
    int32_t q = a & (QUARTER - 1);
    switch (a >> 8) {
    case 0:
        return quarter_sin(q);
    case 1:
        return quarter_sin(QUARTER - q);
    case 2:
        return -quarter_sin(q);
    default:
        return -quarter_sin(QUARTER - q);
    }
}

int32_t gc_cos(int32_t angle)
{
    return gc_sin(angle + QUARTER);
}

uint32_t gc_isqrt(uint32_t value)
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

static int32_t control_at(const int16_t (*control)[2], int count, int index, int axis)
{
    index = index < 0 ? 0 : index >= count ? count - 1 : index;
    return (int32_t)control[index][axis] * 16;
}

static int32_t spline(const int16_t (*control)[2], int count, int segment, int axis, int32_t t)
{
    int32_t p0 = control_at(control, count, segment - 1, axis);
    int32_t p1 = control_at(control, count, segment, axis);
    int32_t p2 = control_at(control, count, segment + 1, axis);
    int32_t p3 = control_at(control, count, segment + 2, axis);
    int32_t a = -p0 + 3 * p1 - 3 * p2 + p3;
    int32_t b = 2 * p0 - 5 * p1 + 4 * p2 - p3;
    int32_t c = p2 - p0;
    int32_t v = ((a * t) >> 8) + b;
    v = ((v * t) >> 8) + c;
    v = ((v * t) >> 8) + 2 * p1;
    return v / 2;
}

bool gc_sample_path(const int16_t (*control)[2], int count, uint16_t first, uint16_t *samples,
                    int32_t *length)
{
    uint32_t at = first;
    if (at >= GC_POINTS) {
        return false;
    }
    int32_t px = control_at(control, count, 0, 0);
    int32_t py = control_at(control, count, 0, 1);
    int32_t acc = 0;
    gc_points[at][0] = (int16_t)px;
    gc_points[at][1] = (int16_t)py;
    at++;
    for (int segment = 0; segment + 1 < count; segment++) {
        for (int step = 1; step <= SUBSTEPS; step++) {
            int32_t t = step * (256 / SUBSTEPS);
            int32_t x = spline(control, count, segment, 0, t);
            int32_t y = spline(control, count, segment, 1, t);
            int32_t dx = x - px;
            int32_t dy = y - py;
            int32_t chord = (int32_t)gc_isqrt((uint32_t)(dx * dx + dy * dy));
            int32_t used = 0;
            while (chord > 0 && acc + (chord - used) >= SPACING_Q4) {
                used += SPACING_Q4 - acc;
                acc = 0;
                if (at >= GC_POINTS) {
                    return false;
                }
                gc_points[at][0] = (int16_t)(px + dx * used / chord);
                gc_points[at][1] = (int16_t)(py + dy * used / chord);
                at++;
            }
            acc += chord - used;
            px = x;
            py = y;
        }
    }
    *samples = (uint16_t)(at - first);
    *length = (int32_t)(at - first - 1) << GC_SAMPLE_SHIFT;
    return at - first >= 2;
}

void gc_path_point(const GcTrack *track, int32_t s, int32_t *x, int32_t *y)
{
    if (s < 0) {
        s = 0;
    }
    int32_t index = s >> GC_SAMPLE_SHIFT;
    int32_t fraction = s & (SAMPLE_FRACTION - 1);
    if (index >= track->count - 1) {
        index = track->count - 2;
        fraction = SAMPLE_FRACTION;
    }
    const int16_t *a = gc_points[track->first + index];
    const int16_t *b = gc_points[track->first + index + 1];
    *x = a[0] + (((b[0] - a[0]) * fraction) >> GC_SAMPLE_SHIFT);
    *y = a[1] + (((b[1] - a[1]) * fraction) >> GC_SAMPLE_SHIFT);
}

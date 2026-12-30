#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct WheelHold {
    uint32_t last;
    uint32_t frozen;
} WheelHold;

static inline uint32_t wheel_hold_read(WheelHold *hold, uint32_t count, bool still)
{
    if (still) hold->frozen += count - hold->last;
    hold->last = count;
    return count - hold->frozen;
}

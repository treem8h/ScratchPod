#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct IdleTimer {
    bool counting;
    uint32_t since_ms;
} IdleTimer;

bool idle_timer_due(IdleTimer *timer, bool idle, uint32_t activity_ms, uint32_t now_ms,
                    uint32_t limit_ms);

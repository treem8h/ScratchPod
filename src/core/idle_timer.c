#include "core/idle_timer.h"

bool idle_timer_due(IdleTimer *timer, bool idle, uint32_t activity_ms, uint32_t now_ms,
                    uint32_t limit_ms)
{
    if (!idle || limit_ms == 0) {
        timer->counting = false;
        return false;
    }
    if (!timer->counting) {
        timer->counting = true;
        timer->since_ms = now_ms;
    }
    if ((int32_t)(activity_ms - timer->since_ms) > 0 && (int32_t)(now_ms - activity_ms) >= 0) {
        timer->since_ms = activity_ms;
    }
    if (now_ms - timer->since_ms < limit_ms) {
        return false;
    }
    timer->counting = false;
    return true;
}

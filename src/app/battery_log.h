#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    BATTERY_LOG_LINE_BYTES = 32,
    BATTERY_LOG_LINES = 2048,
    BATTERY_LOG_PERIOD_MS = 60000
};

extern const char BATTERY_LOG_SWITCH_PATH[];
extern const char BATTERY_LOG_PATH[];

typedef struct BatteryLogState {
    bool screen_on;
    uint8_t playback;
    uint8_t bluetooth;
} BatteryLogState;

void battery_log_start(uint32_t now_ms);
void battery_log_update(uint32_t now_ms, BatteryLogState state);
bool battery_log_active(void);

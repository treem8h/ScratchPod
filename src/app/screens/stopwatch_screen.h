#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "ui/screen.h"
#include "ui/theme.h"

enum {
    STOPWATCH_TEXT_CAPACITY = 16,
    STOPWATCH_LAP_CAPACITY = 32
};

typedef struct StopwatchScreen {
    Screen screen;
    const Theme *theme;
    uint32_t started_ms;
    uint32_t total_ms;
    uint32_t lap_ms;
    uint16_t laps;
    bool running;
    uint8_t selected;
    char text[STOPWATCH_TEXT_CAPACITY];
    char lap[STOPWATCH_LAP_CAPACITY];
} StopwatchScreen;

Screen *stopwatch_screen_init(StopwatchScreen *stopwatch, const Theme *theme);
const char *stopwatch_screen_text(const StopwatchScreen *stopwatch);

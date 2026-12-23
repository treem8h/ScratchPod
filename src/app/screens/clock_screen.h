#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "settings_store.h"
#include "ui/screen.h"
#include "ui/theme.h"

typedef struct ClockScreen {
    Screen screen;
    const Theme *theme;
    SettingsStore *settings;
    bool alarm;
    uint8_t field;
    uint16_t edit;
    uint32_t now_ms;
} ClockScreen;

Screen *clock_screen_init(ClockScreen *clock, const Theme *theme, SettingsStore *settings, bool alarm);
void clock_set(uint32_t now_ms, uint32_t minute_of_day);
bool clock_time_of_day(uint32_t now_ms, uint32_t *ms_of_day);
bool clock_alarm_armed(const Settings *settings);
bool clock_alarm_due(const Settings *settings, uint32_t now_ms);

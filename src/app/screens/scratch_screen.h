#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hal/input.h"
#include "hal/scratch.h"
#include "settings_store.h"
#include "ui/screen.h"
#include "ui/theme.h"

enum {
    SCRATCH_TEXT_CAPACITY = 40,
    SCRATCH_EXIT_HOLD_MS = 1000,
    SCRATCH_TAP_MS = 250,
    SCRATCH_DOUBLE_TAP_MS = 300,
    SCRATCH_VOLUME_HINT_MS = 400,
    SCRATCH_VOLUME_STEP = 2,
    SCRATCH_HELP_MS = 3000,
    SCRATCH_VOLUME_SHOW_MS = 1500
};

typedef struct ScratchScreen {
    Screen screen;
    const Theme *theme;
    SettingsStore *settings;
    HalScratchStatus status;
    uint8_t loaded;
    bool exit_requested;
    bool leaving;
    bool ok_held;
    bool volume_changed;
    bool motor;
    bool tap_pending;
    uint32_t tap_ms;
    uint32_t ok_down_ms;
    uint32_t cue_down_ms;
    uint32_t now_ms;
    uint32_t entered_ms;
    uint32_t volume_shown_ms;
    bool volume_showing;
    uint8_t last_cursor;
    uint8_t heat[HAL_SCRATCH_PEAKS];
    char line[SCRATCH_TEXT_CAPACITY];
    char volume[SCRATCH_TEXT_CAPACITY];
} ScratchScreen;

Screen *scratch_screen_init(ScratchScreen *scratch, const Theme *theme, SettingsStore *settings);
void scratch_screen_raw(ScratchScreen *scratch, HalKeyTransition transition);
bool scratch_screen_take_exit(ScratchScreen *scratch);

#pragma once

#include <stdint.h>

#include "screens/custom_eq_screen.h"
#include "settings_store.h"
#include "ui/list_view.h"
#include "ui/screen.h"
#include "ui/theme.h"

enum {
    EQ_ROW_OFF = 0,
    EQ_ROW_CUSTOM = EQ_PRESET_COUNT + 1,
    EQ_ROW_COUNT = EQ_PRESET_COUNT + 2
};

typedef struct EqualizerScreen {
    Screen screen;
    SettingsStore *store;
    const Theme *theme;
    ListModel model;
    ListView list;
    CustomEqScreen custom_eq;
    uint32_t now_ms;
} EqualizerScreen;

int equalizer_current_row(const Settings *settings);
Screen *equalizer_screen_init(EqualizerScreen *eq_screen, SettingsStore *store,
                              const Theme *theme);

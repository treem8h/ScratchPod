#pragma once

#include <stdint.h>

#include "settings_store.h"
#include "ui/screen.h"
#include "ui/theme.h"

enum {
    CUSTOM_EQ_RESET = EQ_BAND_COUNT,
    CUSTOM_EQ_ITEM_COUNT = EQ_BAND_COUNT + 1
};

typedef struct CustomEqScreen {
    Screen screen;
    SettingsStore *store;
    const Theme *theme;
    int selected;
} CustomEqScreen;

Screen *custom_eq_screen_init(CustomEqScreen *custom_screen, SettingsStore *store,
                              const Theme *theme);

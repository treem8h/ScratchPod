#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "ui/screen.h"
#include "ui/theme.h"

typedef enum MessageIcon {
    MESSAGE_ICON_NONE,
    MESSAGE_ICON_BUSY,
    MESSAGE_ICON_DONE,
    MESSAGE_ICON_AUDIO,
    MESSAGE_ICON_BATTERY
} MessageIcon;

typedef struct MessageConfig {
    const char *title;
    const char *message;
    const Theme *theme;
    bool centered;
    MessageIcon icon;
    uint8_t level;
    uint8_t phase;
} MessageConfig;

typedef struct MessageScreen {
    Screen screen;
    MessageConfig config;
} MessageScreen;

Screen *message_screen_init(MessageScreen *message, MessageConfig config);

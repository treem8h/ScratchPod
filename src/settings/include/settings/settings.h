#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/eq.h"
#include "core/replay_gain.h"
#include "playback/play_queue.h"

typedef enum GainLevel {
    GAIN_LOW,
    GAIN_HIGH
} GainLevel;

typedef enum OutputJack {
    OUTPUT_AUTO,
    OUTPUT_SINGLE_ENDED,
    OUTPUT_BALANCED
} OutputJack;

typedef enum StartScreen {
    START_MAIN_MENU,
    START_NOW_PLAYING,
    START_ALBUMS,
    START_ARTISTS,
    START_FAVORITES,
    START_PLAYLISTS,
    START_COVER_FLOW
} StartScreen;

typedef enum UsbMode {
    USB_MODE_STORAGE,
    USB_MODE_DAC
} UsbMode;

typedef enum SideButtons {
    SIDE_BUTTONS_VOLUME,
    SIDE_BUTTONS_TRACKS,
    SIDE_BUTTONS_HYBRID
} SideButtons;

typedef enum WheelLockMode {
    WHEEL_LOCK_OFF,
    WHEEL_LOCK_20,
    WHEEL_LOCK_40
} WheelLockMode;

enum {
    GAIN_LEVEL_COUNT = GAIN_HIGH + 1,
    OUTPUT_JACK_COUNT = OUTPUT_BALANCED + 1,
    START_SCREEN_COUNT = START_COVER_FLOW + 1,
    USB_MODE_COUNT = USB_MODE_DAC + 1,
    SETTINGS_BRIGHTNESS_MIN = 1,
    SETTINGS_BRIGHTNESS_MAX = 10,
    SETTINGS_VOLUME_MAX = 50,
    SETTINGS_DEFAULT_DAC_VOLUME = 30,
    SCREEN_TIMEOUT_OPTION_COUNT = 7,
    SLEEP_TIMER_OPTION_COUNT = 7,
    AUTO_OFF_OPTION_COUNT = 4,
    BLUETOOTH_OFF_OPTION_COUNT = 4,
    DIM_OPTION_COUNT = 3,
    RETURN_OPTION_COUNT = 4,
    EQ_USER_PRESET_CAPACITY = 8,
    SIDE_BUTTONS_COUNT = SIDE_BUTTONS_HYBRID + 1,
    WHEEL_LOCK_MODE_COUNT = WHEEL_LOCK_40 + 1,
    SETTINGS_DEFAULT_SCRATCH_VOLUME = 70,
    SETTINGS_MINUTES_PER_DAY = 1440,
    SETTINGS_DEFAULT_ALARM_MINUTE = 420,
    SETTINGS_FILE_SIZE = 256,
    SETTINGS_LEGACY_FILE_SIZE = 24
};

typedef struct Settings {
    uint8_t brightness;
    uint8_t screen_timeout;
    GainLevel gain;
    OutputJack output;
    StartScreen start_screen;
    ShuffleMode shuffle;
    RepeatMode repeat;
    uint8_t volume;
    uint8_t auto_off;
    UsbMode usb_mode;
    uint8_t dac_volume;
    bool eq_enabled;
    uint8_t eq_preset;
    int8_t eq_gains[EQ_BAND_COUNT];
    bool eq_custom_set;
    ReplayGainMode replay_gain_mode;
    SideButtons side_buttons;
    WheelLockMode wheel_lock;
    bool gapless;
    uint8_t scratch_volume;
    bool clicker;
    uint8_t volume_limit;
    bool alarm_on;
    uint16_t alarm_minute;
    uint8_t bluetooth_off;
    uint8_t dim;
    uint8_t language;
    uint8_t now_playing_return;
} Settings;

Settings settings_defaults(void);
const char *settings_eq_name(const Settings *settings);
const int8_t *settings_eq_gains(const Settings *settings);
uint32_t settings_timeout_option_seconds(int option);
uint32_t settings_sleep_option_minutes(int option);
uint32_t settings_screen_timeout_ms(const Settings *settings);
uint32_t settings_auto_off_option_minutes(int option);
uint32_t settings_auto_off_ms(const Settings *settings);
uint32_t settings_bluetooth_off_option_minutes(int option);
uint32_t settings_bluetooth_off_ms(const Settings *settings);
uint32_t settings_dim_lead_ms(const Settings *settings);
uint32_t settings_now_playing_return_ms(const Settings *settings);
uint8_t settings_wheel_lock_steps(const Settings *settings);
void settings_encode(const Settings *settings, uint8_t *bytes);
bool settings_decode(const uint8_t *bytes, uint32_t length, Settings *settings);

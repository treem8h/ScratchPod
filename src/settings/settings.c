#include "settings/settings.h"

#include <stddef.h>

#include "core/hash.h"

enum {
    VERSION = 10,
    OLD_PRESET_COUNT = 17,
    FIFTH_VERSION = 5,
    FOURTH_VERSION = 4,
    THIRD_VERSION = 3,
    SECOND_VERSION = 2,
    FIRST_VERSION = 1,
    MAGIC_SIZE = 4,
    VERSION_FIELD = 4,
    BRIGHTNESS_FIELD = 6,
    TIMEOUT_FIELD = 7,
    GAIN_FIELD = 8,
    OUTPUT_FIELD = 9,
    START_FIELD = 10,
    SHUFFLE_FIELD = 11,
    REPEAT_FIELD = 12,
    VOLUME_FIELD = 13,
    AUTO_OFF_FIELD = 14,
    USB_MODE_FIELD = 15,
    DAC_VOLUME_FIELD = 16,
    EQ_ENABLED_FIELD = 17,
    EQ_PRESET_FIELD = 18,
    EQ_GAINS_FIELD = 19,
    EQ_USER_COUNT_FIELD = 24,
    REPLAY_GAIN_FIELD = 25,
    SIDE_BUTTONS_FIELD = 27,
    USER_PRESETS_BASE = 28,
    USER_PRESET_RECORD_SIZE = 24,
    THEME_FIELD = 220,
    WHEEL_LOCK_FIELD = 221,
    GAPLESS_FIELD = 222,
    SCRATCH_VOLUME_FIELD = 223,
    EQ_CUSTOM_SET_FIELD = 224,
    CLICKER_FIELD = 225,
    VOLUME_LIMIT_FIELD = 226,
    ALARM_ON_FIELD = 227,
    ALARM_MINUTE_FIELD = 228,
    BLUETOOTH_OFF_FIELD = 230,
    DIM_FIELD = 231,
    LANGUAGE_FIELD = 232,
    RETURN_FIELD = 233,
    LEGACY_CHECKSUM_FIELD = 20,
    CHECKSUM_FIELD = 252,
    DEFAULT_BRIGHTNESS = 5,
    DEFAULT_TIMEOUT_OPTION = 2,
    DEFAULT_VOLUME = 12,
    DEFAULT_AUTO_OFF_OPTION = 2,
    DEFAULT_BLUETOOTH_OFF_OPTION = 2,
    DEFAULT_DIM_OPTION = 2,
    DEFAULT_RETURN_OPTION = 2,
    DIM_STEP_MS = 5000,
    MILLISECONDS_PER_MINUTE = 60000,
    MILLISECONDS_PER_SECOND = 1000,
    BITS_PER_BYTE = 8
};

static const uint8_t MAGIC[MAGIC_SIZE] = {'E', 'M', 'S', 'T'};
static const uint16_t TIMEOUT_SECONDS[SCREEN_TIMEOUT_OPTION_COUNT] = {10, 20, 30, 60, 120, 300, 0};
static const uint8_t SLEEP_MINUTES[SLEEP_TIMER_OPTION_COUNT] = {0, 15, 30, 45, 60, 90, 120};
static const uint8_t OLD_PRESET_TO_APPLE[OLD_PRESET_COUNT] = {7, 0, 1, 1, 15, 17, 17, 17, 17,
                                                             8, 6, 16, 9, 3, 22, 0, 13};
static const uint8_t AUTO_OFF_MINUTES[AUTO_OFF_OPTION_COUNT] = {0, 1, 5, 10};
static const uint8_t BLUETOOTH_OFF_MINUTES[BLUETOOTH_OFF_OPTION_COUNT] = {0, 2, 5, 15};

Settings settings_defaults(void)
{
    return (Settings){
        .brightness = DEFAULT_BRIGHTNESS,
        .screen_timeout = DEFAULT_TIMEOUT_OPTION,
        .gain = GAIN_LOW,
        .output = OUTPUT_AUTO,
        .start_screen = START_MAIN_MENU,
        .shuffle = SHUFFLE_OFF,
        .repeat = REPEAT_OFF,
        .volume = DEFAULT_VOLUME,
        .auto_off = DEFAULT_AUTO_OFF_OPTION,
        .usb_mode = USB_MODE_STORAGE,
        .dac_volume = SETTINGS_DEFAULT_DAC_VOLUME,
        .eq_enabled = false,
        .eq_preset = EQ_PRESET_FLAT,
        .replay_gain_mode = REPLAY_GAIN_OFF,
        .wheel_lock = WHEEL_LOCK_40,
        .gapless = true,
        .scratch_volume = SETTINGS_DEFAULT_SCRATCH_VOLUME,
        .clicker = true,
        .volume_limit = SETTINGS_VOLUME_MAX,
        .alarm_minute = SETTINGS_DEFAULT_ALARM_MINUTE,
        .bluetooth_off = DEFAULT_BLUETOOTH_OFF_OPTION,
        .dim = DEFAULT_DIM_OPTION,
        .now_playing_return = DEFAULT_RETURN_OPTION,
    };
}

uint8_t settings_wheel_lock_steps(const Settings *settings)
{
    return settings->wheel_lock == WHEEL_LOCK_OFF ? 0 : settings->wheel_lock == WHEEL_LOCK_20 ? 20 : 40;
}

const char *settings_eq_name(const Settings *settings)
{
    return settings->eq_enabled ? eq_preset(settings->eq_preset)->name : "Off";
}

const int8_t *settings_eq_gains(const Settings *settings)
{
    return settings->eq_preset < EQ_PRESET_COUNT ? eq_preset(settings->eq_preset)->gains
                                                 : settings->eq_gains;
}

uint32_t settings_timeout_option_seconds(int option)
{
    return option >= 0 && option < SCREEN_TIMEOUT_OPTION_COUNT ? TIMEOUT_SECONDS[option] : 0;
}

uint32_t settings_sleep_option_minutes(int option)
{
    return option >= 0 && option < SLEEP_TIMER_OPTION_COUNT ? SLEEP_MINUTES[option] : 0;
}

uint32_t settings_screen_timeout_ms(const Settings *settings)
{
    return settings_timeout_option_seconds(settings->screen_timeout) * MILLISECONDS_PER_SECOND;
}

uint32_t settings_auto_off_option_minutes(int option)
{
    return option >= 0 && option < AUTO_OFF_OPTION_COUNT ? AUTO_OFF_MINUTES[option] : 0;
}

uint32_t settings_auto_off_ms(const Settings *settings)
{
    return settings_auto_off_option_minutes(settings->auto_off) * MILLISECONDS_PER_MINUTE;
}

uint32_t settings_bluetooth_off_option_minutes(int option)
{
    return option >= 0 && option < BLUETOOTH_OFF_OPTION_COUNT ? BLUETOOTH_OFF_MINUTES[option] : 0;
}

uint32_t settings_bluetooth_off_ms(const Settings *settings)
{
    return settings_bluetooth_off_option_minutes(settings->bluetooth_off) * MILLISECONDS_PER_MINUTE;
}

uint32_t settings_now_playing_return_ms(const Settings *settings)
{
    static const uint8_t SECONDS[RETURN_OPTION_COUNT] = {0, 5, 10, 30};
    return settings->now_playing_return < RETURN_OPTION_COUNT ? SECONDS[settings->now_playing_return] * 1000u : 0;
}

uint32_t settings_dim_lead_ms(const Settings *settings)
{
    return settings->dim < DIM_OPTION_COUNT ? settings->dim * (uint32_t)DIM_STEP_MS : 0;
}

static uint32_t checksum_of(const uint8_t *bytes, int checksum_offset)
{
    return hash_update(HASH_START, bytes, (size_t)checksum_offset);
}

static void put_u32(uint8_t *bytes, int offset, uint32_t value)
{
    for (int index = 0; index < 4; index++) {
        bytes[offset + index] = (uint8_t)(value >> (BITS_PER_BYTE * index));
    }
}

static uint32_t get_u32(const uint8_t *bytes, int offset)
{
    uint32_t value = 0;
    for (int index = 3; index >= 0; index--) {
        value = value << BITS_PER_BYTE | bytes[offset + index];
    }
    return value;
}

void settings_encode(const Settings *settings, uint8_t *bytes)
{
    for (int index = 0; index < SETTINGS_FILE_SIZE; index++) {
        bytes[index] = index < MAGIC_SIZE ? MAGIC[index] : 0;
    }
    bytes[VERSION_FIELD] = VERSION;
    bytes[BRIGHTNESS_FIELD] = settings->brightness;
    bytes[TIMEOUT_FIELD] = settings->screen_timeout;
    bytes[GAIN_FIELD] = (uint8_t)settings->gain;
    bytes[OUTPUT_FIELD] = (uint8_t)settings->output;
    bytes[START_FIELD] = (uint8_t)settings->start_screen;
    bytes[SHUFFLE_FIELD] = (uint8_t)settings->shuffle;
    bytes[REPEAT_FIELD] = (uint8_t)settings->repeat;
    bytes[VOLUME_FIELD] = settings->volume;
    bytes[AUTO_OFF_FIELD] = settings->auto_off;
    bytes[USB_MODE_FIELD] = (uint8_t)settings->usb_mode;
    bytes[DAC_VOLUME_FIELD] = settings->dac_volume;
    bytes[EQ_ENABLED_FIELD] = settings->eq_enabled ? 1 : 0;
    bytes[EQ_PRESET_FIELD] = settings->eq_preset;
    for (int band = 0; band < EQ_BAND_COUNT; band++) {
        bytes[EQ_GAINS_FIELD + band] = (uint8_t)settings->eq_gains[band];
    }
    bytes[EQ_CUSTOM_SET_FIELD] = settings->eq_custom_set ? 1 : 0;
    bytes[REPLAY_GAIN_FIELD] = (uint8_t)settings->replay_gain_mode;
    bytes[SIDE_BUTTONS_FIELD] = (uint8_t)settings->side_buttons;
    bytes[THEME_FIELD] = 1;
    bytes[WHEEL_LOCK_FIELD] = (uint8_t)settings->wheel_lock;
    bytes[GAPLESS_FIELD] = settings->gapless ? 0 : 1;
    bytes[SCRATCH_VOLUME_FIELD] = settings->scratch_volume;
    bytes[CLICKER_FIELD] = settings->clicker ? 0 : 1;
    bytes[ALARM_ON_FIELD] = settings->alarm_on ? 1 : 0;
    bytes[ALARM_MINUTE_FIELD] = (uint8_t)(settings->alarm_minute + 1);
    bytes[ALARM_MINUTE_FIELD + 1] = (uint8_t)((settings->alarm_minute + 1) >> 8);
    bytes[BLUETOOTH_OFF_FIELD] = (uint8_t)(settings->bluetooth_off + 1);
    bytes[DIM_FIELD] = (uint8_t)(settings->dim + 1);
    bytes[LANGUAGE_FIELD] = settings->language;
    bytes[RETURN_FIELD] = (uint8_t)(settings->now_playing_return + 1);
    bytes[VOLUME_LIMIT_FIELD] = settings->volume_limit < SETTINGS_VOLUME_MAX ? settings->volume_limit : 0;
    put_u32(bytes, CHECKSUM_FIELD, checksum_of(bytes, CHECKSUM_FIELD));
}

static bool header_valid(const uint8_t *bytes, uint32_t length)
{
    if (length < SETTINGS_LEGACY_FILE_SIZE) return false;
    for (int index = 0; index < MAGIC_SIZE; index++) {
        if (bytes[index] != MAGIC[index]) {
            return false;
        }
    }
    uint8_t version = bytes[VERSION_FIELD];
    if (bytes[VERSION_FIELD + 1] != 0) {
        return false;
    }
    if (version < FIRST_VERSION || version > VERSION) {
        return false;
    }
    if (version <= 4) {
        return length >= SETTINGS_LEGACY_FILE_SIZE &&
               get_u32(bytes, LEGACY_CHECKSUM_FIELD) == checksum_of(bytes, LEGACY_CHECKSUM_FIELD);
    }
    return length >= SETTINGS_FILE_SIZE &&
           get_u32(bytes, CHECKSUM_FIELD) == checksum_of(bytes, CHECKSUM_FIELD);
}

static bool values_valid(const uint8_t *bytes)
{
    if (bytes[BRIGHTNESS_FIELD] < SETTINGS_BRIGHTNESS_MIN ||
        bytes[BRIGHTNESS_FIELD] > SETTINGS_BRIGHTNESS_MAX ||
        bytes[TIMEOUT_FIELD] >= SCREEN_TIMEOUT_OPTION_COUNT ||
        bytes[GAIN_FIELD] >= GAIN_LEVEL_COUNT || bytes[OUTPUT_FIELD] >= OUTPUT_JACK_COUNT ||
        bytes[START_FIELD] >= START_SCREEN_COUNT || bytes[SHUFFLE_FIELD] >= SHUFFLE_MODE_COUNT ||
        bytes[REPEAT_FIELD] >= REPEAT_MODE_COUNT || bytes[VOLUME_FIELD] > SETTINGS_VOLUME_MAX ||
        bytes[AUTO_OFF_FIELD] >= AUTO_OFF_OPTION_COUNT) {
        return false;
    }
    uint8_t version = bytes[VERSION_FIELD];
    if (version >= 4) {
        if (bytes[USB_MODE_FIELD] >= USB_MODE_COUNT ||
            bytes[DAC_VOLUME_FIELD] > SETTINGS_VOLUME_MAX) {
            return false;
        }
    }
    if (version >= 9 && (bytes[WHEEL_LOCK_FIELD] >= WHEEL_LOCK_MODE_COUNT || bytes[GAPLESS_FIELD] > 1 ||
                         bytes[SCRATCH_VOLUME_FIELD] > 100)) return false;
    if (version >= 10 && ((bytes[EQ_PRESET_FIELD] >= EQ_PRESET_COUNT &&
                           bytes[EQ_PRESET_FIELD] != EQ_PRESET_CUSTOM) ||
                          bytes[EQ_CUSTOM_SET_FIELD] > 1)) return false;
    if (version >= 7 && bytes[SIDE_BUTTONS_FIELD] >= SIDE_BUTTONS_COUNT) return false;
    if (version >= 6) {
        if (bytes[EQ_USER_COUNT_FIELD] > EQ_USER_PRESET_CAPACITY ||
            bytes[REPLAY_GAIN_FIELD] >= REPLAY_GAIN_MODE_COUNT) return false;
        for (int index = 0; index < bytes[EQ_USER_COUNT_FIELD]; index++) {
            int offset = USER_PRESETS_BASE + index * USER_PRESET_RECORD_SIZE;
            if (bytes[offset + 16] != 0) return false;
            for (int band = 0; band < EQ_BAND_COUNT; band++) {
                int8_t gain = (int8_t)bytes[offset + 17 + band];
                if (gain < EQ_GAIN_MIN || gain > EQ_GAIN_MAX) return false;
            }
        }
    }
    if (version >= 5) {
        for (int band = 0; band < EQ_BAND_COUNT; band++) {
            int8_t gain = (int8_t)bytes[EQ_GAINS_FIELD + band];
            if (gain < EQ_GAIN_MIN || gain > EQ_GAIN_MAX) {
                return false;
            }
        }
    }
    return true;
}

bool settings_decode(const uint8_t *bytes, uint32_t length, Settings *settings)
{
    if (!header_valid(bytes, length) || !values_valid(bytes)) {
        return false;
    }
    uint8_t version = bytes[VERSION_FIELD];
    *settings = (Settings){
        .brightness = bytes[BRIGHTNESS_FIELD],
        .screen_timeout = bytes[TIMEOUT_FIELD],
        .gain = (GainLevel)bytes[GAIN_FIELD],
        .output = (OutputJack)bytes[OUTPUT_FIELD],
        .start_screen = (StartScreen)bytes[START_FIELD],
        .shuffle = (ShuffleMode)bytes[SHUFFLE_FIELD],
        .repeat = (RepeatMode)bytes[REPEAT_FIELD],
        .volume = bytes[VOLUME_FIELD],
        .auto_off = version < 2 ? (uint8_t)DEFAULT_AUTO_OFF_OPTION : bytes[AUTO_OFF_FIELD],
        .usb_mode = version < 3 ? USB_MODE_STORAGE : (UsbMode)bytes[USB_MODE_FIELD],
        .dac_volume = version < 4 ? (uint8_t)SETTINGS_DEFAULT_DAC_VOLUME : bytes[DAC_VOLUME_FIELD],
        .eq_enabled = version >= 5 ? (bytes[EQ_ENABLED_FIELD] != 0) : false,
        .eq_preset = version >= 10 ? bytes[EQ_PRESET_FIELD] : (uint8_t)EQ_PRESET_FLAT,
        .eq_custom_set = version >= 10 && bytes[EQ_CUSTOM_SET_FIELD] != 0,
        .replay_gain_mode = version >= 6 ? (ReplayGainMode)bytes[REPLAY_GAIN_FIELD] : REPLAY_GAIN_OFF,
        .side_buttons = version >= 7 ? (SideButtons)bytes[SIDE_BUTTONS_FIELD] : SIDE_BUTTONS_VOLUME,
        .wheel_lock = version >= 9 ? (WheelLockMode)bytes[WHEEL_LOCK_FIELD] : WHEEL_LOCK_40,
        .gapless = version < 9 || bytes[GAPLESS_FIELD] == 0,
        .scratch_volume = version >= 9 ? bytes[SCRATCH_VOLUME_FIELD] : (uint8_t)SETTINGS_DEFAULT_SCRATCH_VOLUME,
        .clicker = version < 9 || bytes[CLICKER_FIELD] == 0,
        .volume_limit = version >= 9 && bytes[VOLUME_LIMIT_FIELD] != 0 && bytes[VOLUME_LIMIT_FIELD] < SETTINGS_VOLUME_MAX
                            ? bytes[VOLUME_LIMIT_FIELD] : (uint8_t)SETTINGS_VOLUME_MAX,
        .alarm_on = version >= 9 && bytes[ALARM_ON_FIELD] == 1,
        .alarm_minute = SETTINGS_DEFAULT_ALARM_MINUTE,
        .bluetooth_off = version >= 10 && bytes[BLUETOOTH_OFF_FIELD] > 0 && bytes[BLUETOOTH_OFF_FIELD] <= BLUETOOTH_OFF_OPTION_COUNT
                             ? (uint8_t)(bytes[BLUETOOTH_OFF_FIELD] - 1) : (uint8_t)DEFAULT_BLUETOOTH_OFF_OPTION,
        .dim = version >= 10 && bytes[DIM_FIELD] > 0 && bytes[DIM_FIELD] <= DIM_OPTION_COUNT
                   ? (uint8_t)(bytes[DIM_FIELD] - 1) : (uint8_t)DEFAULT_DIM_OPTION,
        .language = bytes[LANGUAGE_FIELD] <= 2 ? bytes[LANGUAGE_FIELD] : 0,
        .now_playing_return = bytes[RETURN_FIELD] > 0 && bytes[RETURN_FIELD] <= RETURN_OPTION_COUNT
                                  ? (uint8_t)(bytes[RETURN_FIELD] - 1) : (uint8_t)DEFAULT_RETURN_OPTION,
    };
    if (version >= 5) {
        for (int band = 0; band < EQ_BAND_COUNT; band++) {
            settings->eq_gains[band] = (int8_t)bytes[EQ_GAINS_FIELD + band];
        }
    }
    uint32_t alarm = (uint32_t)bytes[ALARM_MINUTE_FIELD] | (uint32_t)bytes[ALARM_MINUTE_FIELD + 1] << 8;
    if (version >= 9 && alarm > 0 && alarm <= SETTINGS_MINUTES_PER_DAY) {
        settings->alarm_minute = (uint16_t)(alarm - 1);
    }
    if (version >= 5 && version < 10) {
        uint8_t old = bytes[EQ_PRESET_FIELD];
        int user_count = version >= 6 ? bytes[EQ_USER_COUNT_FIELD] : 0;
        settings->eq_custom_set = old >= OLD_PRESET_COUNT || user_count > 0;
        settings->eq_preset = old < OLD_PRESET_COUNT ? OLD_PRESET_TO_APPLE[old] : (uint8_t)EQ_PRESET_CUSTOM;
        if (old < OLD_PRESET_COUNT && user_count > 0) {
            for (int band = 0; band < EQ_BAND_COUNT; band++) {
                settings->eq_gains[band] = (int8_t)bytes[USER_PRESETS_BASE + 17 + band];
            }
        }
    }
    return true;
}

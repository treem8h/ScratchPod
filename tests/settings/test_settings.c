#include <string.h>

#include "check.h"
#include "core/hash.h"
#include "settings/settings.h"

enum {
    VERSION_FIELD = 4,
    BRIGHTNESS_FIELD = 6,
    AUTO_OFF_FIELD = 14,
    USB_MODE_FIELD = 15,
    DAC_VOLUME_FIELD = 16,
    LEGACY_CHECKSUM_FIELD = 20,
    CHECKSUM_FIELD = SETTINGS_FILE_SIZE - 4,
    NEVER_OPTION = 6
};

static Settings custom_settings(void)
{
    Settings settings = settings_defaults();
    settings.brightness = 3;
    settings.screen_timeout = 4;
    settings.gain = GAIN_HIGH;
    settings.output = OUTPUT_BALANCED;
    settings.start_screen = START_FAVORITES;
    settings.shuffle = SHUFFLE_ALBUMS;
    settings.repeat = REPEAT_ONE;
    settings.volume = 42;
    settings.auto_off = 3;
    settings.usb_mode = USB_MODE_DAC;
    settings.dac_volume = 37;
    return settings;
}

static void rewrite_checksum(uint8_t *bytes)
{
    int field = bytes[VERSION_FIELD] <= 4 ? LEGACY_CHECKSUM_FIELD : CHECKSUM_FIELD;
    uint32_t checksum = hash_update(HASH_START, bytes, (size_t)field);
    for (int index = 0; index < 4; index++) {
        bytes[field + index] = (uint8_t)(checksum >> (8 * index));
    }
}

static void defaults_are_comfortable(void)
{
    Settings settings = settings_defaults();
    CHECK_EQUAL(5, settings.brightness);
    CHECK_EQUAL(30000, settings_screen_timeout_ms(&settings));
    CHECK_EQUAL(GAIN_LOW, settings.gain);
    CHECK_EQUAL(OUTPUT_AUTO, settings.output);
    CHECK_EQUAL(START_MAIN_MENU, settings.start_screen);
    CHECK_EQUAL(SHUFFLE_OFF, settings.shuffle);
    CHECK_EQUAL(REPEAT_OFF, settings.repeat);
    CHECK_EQUAL(12, settings.volume);
    CHECK_EQUAL(5u * 60000u, settings_auto_off_ms(&settings));
    CHECK_EQUAL(USB_MODE_STORAGE, settings.usb_mode);
    CHECK_EQUAL(30, settings.dac_volume);
    CHECK_EQUAL(SIDE_BUTTONS_VOLUME, settings.side_buttons);
}

static void auto_off_options_are_stocks(void)
{
    CHECK_EQUAL(0, settings_auto_off_option_minutes(0));
    CHECK_EQUAL(1, settings_auto_off_option_minutes(1));
    CHECK_EQUAL(5, settings_auto_off_option_minutes(2));
    CHECK_EQUAL(10, settings_auto_off_option_minutes(AUTO_OFF_OPTION_COUNT - 1));
}

static void a_version_one_file_keeps_its_values_and_gets_the_default_auto_off(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    bytes[VERSION_FIELD] = 1;
    bytes[AUTO_OFF_FIELD] = 0;
    rewrite_checksum(bytes);
    Settings decoded;
    CHECK(settings_decode(bytes, sizeof bytes, &decoded));
    CHECK_EQUAL(42, decoded.volume);
    CHECK_EQUAL(settings_defaults().auto_off, decoded.auto_off);
    CHECK_EQUAL(USB_MODE_STORAGE, decoded.usb_mode);
}

static void a_version_two_file_keeps_its_auto_off_and_uses_usb_storage(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    bytes[VERSION_FIELD] = 2;
    bytes[USB_MODE_FIELD] = 0;
    rewrite_checksum(bytes);
    Settings decoded;
    CHECK(settings_decode(bytes, sizeof bytes, &decoded));
    CHECK_EQUAL(3, decoded.auto_off);
    CHECK_EQUAL(USB_MODE_STORAGE, decoded.usb_mode);
}

static void the_usb_mode_and_dac_volume_are_saved_at_bytes_fifteen_and_sixteen(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    CHECK_EQUAL(10, bytes[VERSION_FIELD]);
    CHECK_EQUAL(USB_MODE_DAC, bytes[USB_MODE_FIELD]);
    CHECK_EQUAL(37, bytes[DAC_VOLUME_FIELD]);
}

static void a_version_three_file_keeps_its_usb_mode_and_gets_the_default_dac_volume(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    bytes[VERSION_FIELD] = 3;
    bytes[DAC_VOLUME_FIELD] = 0;
    rewrite_checksum(bytes);
    Settings decoded;
    CHECK(settings_decode(bytes, sizeof bytes, &decoded));
    CHECK_EQUAL(USB_MODE_DAC, decoded.usb_mode);
    CHECK_EQUAL(SETTINGS_DEFAULT_DAC_VOLUME, decoded.dac_volume);
}

static void a_dac_volume_above_the_top_is_rejected(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    bytes[DAC_VOLUME_FIELD] = SETTINGS_VOLUME_MAX + 1;
    rewrite_checksum(bytes);
    CHECK(!settings_decode(bytes, sizeof bytes, &settings));
}

static void an_unknown_usb_mode_is_rejected(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    bytes[USB_MODE_FIELD] = USB_MODE_COUNT;
    rewrite_checksum(bytes);
    CHECK(!settings_decode(bytes, sizeof bytes, &settings));
}

static void a_newer_version_is_rejected(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    bytes[VERSION_FIELD] = 11;
    rewrite_checksum(bytes);
    CHECK(!settings_decode(bytes, sizeof bytes, &settings));
}

static void timeout_options_end_with_never(void)
{
    CHECK_EQUAL(10, settings_timeout_option_seconds(0));
    CHECK_EQUAL(300, settings_timeout_option_seconds(5));
    CHECK_EQUAL(0, settings_timeout_option_seconds(NEVER_OPTION));
    Settings settings = settings_defaults();
    settings.screen_timeout = NEVER_OPTION;
    CHECK_EQUAL(0, settings_screen_timeout_ms(&settings));
}

static void sleep_options_start_with_off(void)
{
    CHECK_EQUAL(0, settings_sleep_option_minutes(0));
    CHECK_EQUAL(15, settings_sleep_option_minutes(1));
    CHECK_EQUAL(120, settings_sleep_option_minutes(SLEEP_TIMER_OPTION_COUNT - 1));
}

static void settings_survive_a_round_trip(void)
{
    Settings original = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    Settings decoded;
    settings_encode(&original, bytes);
    CHECK(settings_decode(bytes, sizeof bytes, &decoded));
    CHECK_EQUAL(original.brightness, decoded.brightness);
    CHECK_EQUAL(original.screen_timeout, decoded.screen_timeout);
    CHECK_EQUAL(original.gain, decoded.gain);
    CHECK_EQUAL(original.output, decoded.output);
    CHECK_EQUAL(original.start_screen, decoded.start_screen);
    CHECK_EQUAL(original.shuffle, decoded.shuffle);
    CHECK_EQUAL(original.repeat, decoded.repeat);
    CHECK_EQUAL(original.volume, decoded.volume);
    CHECK_EQUAL(original.auto_off, decoded.auto_off);
    CHECK_EQUAL(original.usb_mode, decoded.usb_mode);
    CHECK_EQUAL(original.dac_volume, decoded.dac_volume);
}

static void a_corrupted_file_is_rejected(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    bytes[BRIGHTNESS_FIELD] ^= 0x02;
    CHECK(!settings_decode(bytes, sizeof bytes, &settings));
    CHECK(!settings_decode(bytes, SETTINGS_FILE_SIZE - 1, &settings));
}

static void out_of_range_values_are_rejected(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    bytes[BRIGHTNESS_FIELD] = SETTINGS_BRIGHTNESS_MAX + 1;
    rewrite_checksum(bytes);
    CHECK(!settings_decode(bytes, sizeof bytes, &settings));
}

static void side_button_mode_is_saved_validated_and_defaults_for_legacy_files(void)
{
    Settings settings = custom_settings();
    settings.side_buttons = SIDE_BUTTONS_HYBRID;
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    Settings restored;
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK_EQUAL(SIDE_BUTTONS_HYBRID, restored.side_buttons);
    bytes[27] = SIDE_BUTTONS_COUNT;
    rewrite_checksum(bytes);
    CHECK(!settings_decode(bytes, sizeof bytes, &restored));
    bytes[VERSION_FIELD] = 6;
    rewrite_checksum(bytes);
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK_EQUAL(SIDE_BUTTONS_VOLUME, restored.side_buttons);
}

static void old_theme_and_colour_bytes_load_and_keep_the_other_settings(void)
{
    Settings settings = custom_settings();
    settings.side_buttons = SIDE_BUTTONS_HYBRID;
    settings.wheel_lock = WHEEL_LOCK_20;
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    CHECK_EQUAL(1, bytes[220]);
    for (int theme = 0; theme < 256; theme += 51) {
        bytes[220] = (uint8_t)theme;
        bytes[26] = (uint8_t)(255 - theme);
        rewrite_checksum(bytes);
        Settings restored;
        CHECK(settings_decode(bytes, sizeof bytes, &restored));
        CHECK_EQUAL(settings.volume, restored.volume);
        CHECK_EQUAL(SIDE_BUTTONS_HYBRID, restored.side_buttons);
        CHECK_EQUAL(WHEEL_LOCK_20, restored.wheel_lock);
        CHECK_EQUAL(settings.brightness, restored.brightness);
    }
}

static void an_old_clicker_byte_is_ignored_and_the_volume_limit_survives(void)
{
    Settings settings = custom_settings();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    CHECK_EQUAL(0, bytes[225]);
    uint8_t plain[SETTINGS_FILE_SIZE];
    settings_encode(&settings, plain);
    for (int value = 0; value < 3; value++) {
        bytes[225] = (uint8_t)value;
        rewrite_checksum(bytes);
        Settings restored;
        CHECK(settings_decode(bytes, sizeof bytes, &restored));
        uint8_t again[SETTINGS_FILE_SIZE];
        settings_encode(&restored, again);
        CHECK(memcmp(plain, again, sizeof plain) == 0);
        CHECK_EQUAL(SETTINGS_VOLUME_MAX, restored.volume_limit);
    }
    settings.volume_limit = 30;
    settings_encode(&settings, bytes);
    Settings restored;
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK_EQUAL(30, restored.volume_limit);
}

static void a_188_file_keeps_every_setting_and_gets_the_new_defaults(void)
{
    Settings old = custom_settings();
    old.eq_enabled = true;
    old.wheel_lock = WHEEL_LOCK_20;
    old.gapless = false;
    old.scratch_volume = 55;
    old.side_buttons = SIDE_BUTTONS_HYBRID;
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&old, bytes);
    for (int field = 225; field < 230; field++) {
        bytes[field] = 0;
    }
    rewrite_checksum(bytes);
    Settings restored;
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK_EQUAL(old.volume, restored.volume);
    CHECK_EQUAL(old.dac_volume, restored.dac_volume);
    CHECK_EQUAL(old.brightness, restored.brightness);
    CHECK_EQUAL(old.repeat, restored.repeat);
    CHECK_EQUAL(old.shuffle, restored.shuffle);
    CHECK_EQUAL(old.wheel_lock, restored.wheel_lock);
    CHECK_EQUAL(old.scratch_volume, restored.scratch_volume);
    CHECK_EQUAL(old.side_buttons, restored.side_buttons);
    CHECK(restored.eq_enabled);
    CHECK(!restored.gapless);
    CHECK_EQUAL(SETTINGS_VOLUME_MAX, restored.volume_limit);
    CHECK(!restored.alarm_on);
    CHECK_EQUAL(SETTINGS_DEFAULT_ALARM_MINUTE, restored.alarm_minute);
    old.alarm_on = true;
    old.alarm_minute = SETTINGS_MINUTES_PER_DAY - 1;
    settings_encode(&old, bytes);
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK(restored.alarm_on);
    CHECK_EQUAL(SETTINGS_MINUTES_PER_DAY - 1, restored.alarm_minute);
}

static void bluetooth_off_defaults_to_five_minutes_and_survives_a_round_trip(void)
{
    Settings settings = settings_defaults();
    CHECK_EQUAL(5u * 60000u, settings_bluetooth_off_ms(&settings));
    CHECK_EQUAL(0, settings_bluetooth_off_option_minutes(0));
    CHECK_EQUAL(15, settings_bluetooth_off_option_minutes(BLUETOOTH_OFF_OPTION_COUNT - 1));
    CHECK_EQUAL(0, settings_bluetooth_off_option_minutes(BLUETOOTH_OFF_OPTION_COUNT));
    uint8_t bytes[SETTINGS_FILE_SIZE];
    Settings restored;
    for (uint8_t option = 0; option < BLUETOOTH_OFF_OPTION_COUNT; option++) {
        settings = custom_settings();
        settings.bluetooth_off = option;
        settings_encode(&settings, bytes);
        CHECK(settings_decode(bytes, sizeof bytes, &restored));
        CHECK_EQUAL(option, restored.bluetooth_off);
        CHECK_EQUAL(settings.alarm_minute, restored.alarm_minute);
    }
    bytes[230] = 0;
    rewrite_checksum(bytes);
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK_EQUAL(2, restored.bluetooth_off);
    bytes[230] = BLUETOOTH_OFF_OPTION_COUNT + 1;
    rewrite_checksum(bytes);
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK_EQUAL(2, restored.bluetooth_off);
}

static void the_language_starts_unchosen_and_survives_a_round_trip(void)
{
    Settings settings = settings_defaults();
    CHECK_EQUAL(0, settings.language);
    uint8_t bytes[SETTINGS_FILE_SIZE];
    Settings restored;
    for (uint8_t language = 0; language <= 2; language++) {
        settings = custom_settings();
        settings.language = language;
        settings_encode(&settings, bytes);
        CHECK(settings_decode(bytes, sizeof bytes, &restored));
        CHECK_EQUAL(language, restored.language);
        CHECK_EQUAL(settings.dim, restored.dim);
    }
}

static void back_to_now_playing_defaults_to_ten_seconds_and_survives_a_round_trip(void)
{
    static const uint32_t MS[RETURN_OPTION_COUNT] = {0, 5000, 10000, 30000};
    Settings settings = settings_defaults();
    CHECK_EQUAL(10000u, settings_now_playing_return_ms(&settings));
    uint8_t bytes[SETTINGS_FILE_SIZE];
    Settings restored;
    for (uint8_t option = 0; option < RETURN_OPTION_COUNT; option++) {
        settings = custom_settings();
        settings.now_playing_return = option;
        settings_encode(&settings, bytes);
        CHECK(settings_decode(bytes, sizeof bytes, &restored));
        CHECK_EQUAL(MS[option], settings_now_playing_return_ms(&restored));
    }
    bytes[233] = 0;
    settings = custom_settings();
    settings_encode(&settings, bytes);
    bytes[233] = 0;
    CHECK(!settings_decode(bytes, sizeof bytes, &restored) || restored.now_playing_return == 2);
}

static void dim_defaults_to_ten_seconds_and_survives_a_round_trip(void)
{
    Settings settings = settings_defaults();
    CHECK_EQUAL(10000u, settings_dim_lead_ms(&settings));
    uint8_t bytes[SETTINGS_FILE_SIZE];
    Settings restored;
    for (uint8_t option = 0; option < DIM_OPTION_COUNT; option++) {
        settings = custom_settings();
        settings.dim = option;
        settings_encode(&settings, bytes);
        CHECK(settings_decode(bytes, sizeof bytes, &restored));
        CHECK_EQUAL(option, restored.dim);
        CHECK_EQUAL(option * 5000u, settings_dim_lead_ms(&restored));
        CHECK_EQUAL(settings.bluetooth_off, restored.bluetooth_off);
    }
    bytes[231] = 0;
    rewrite_checksum(bytes);
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK_EQUAL(2, restored.dim);
    bytes[231] = DIM_OPTION_COUNT + 1;
    rewrite_checksum(bytes);
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK_EQUAL(2, restored.dim);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(old_theme_and_colour_bytes_load_and_keep_the_other_settings),
        TEST_CASE(side_button_mode_is_saved_validated_and_defaults_for_legacy_files),
        TEST_CASE(defaults_are_comfortable),
        TEST_CASE(back_to_now_playing_defaults_to_ten_seconds_and_survives_a_round_trip),
        TEST_CASE(the_language_starts_unchosen_and_survives_a_round_trip),
        TEST_CASE(an_old_clicker_byte_is_ignored_and_the_volume_limit_survives),
        TEST_CASE(a_188_file_keeps_every_setting_and_gets_the_new_defaults),
        TEST_CASE(timeout_options_end_with_never),
        TEST_CASE(sleep_options_start_with_off),
        TEST_CASE(settings_survive_a_round_trip),
        TEST_CASE(a_corrupted_file_is_rejected),
        TEST_CASE(out_of_range_values_are_rejected),
        TEST_CASE(auto_off_options_are_stocks),
        TEST_CASE(a_version_one_file_keeps_its_values_and_gets_the_default_auto_off),
        TEST_CASE(a_version_two_file_keeps_its_auto_off_and_uses_usb_storage),
        TEST_CASE(the_usb_mode_and_dac_volume_are_saved_at_bytes_fifteen_and_sixteen),
        TEST_CASE(a_version_three_file_keeps_its_usb_mode_and_gets_the_default_dac_volume),
        TEST_CASE(a_dac_volume_above_the_top_is_rejected),
        TEST_CASE(an_unknown_usb_mode_is_rejected),
        TEST_CASE(a_newer_version_is_rejected),
        TEST_CASE(bluetooth_off_defaults_to_five_minutes_and_survives_a_round_trip),
        TEST_CASE(dim_defaults_to_ten_seconds_and_survives_a_round_trip),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

#include <string.h>

#include "app/app.h"
#include "app_internal.h"
#include "bluetooth_manager.h"
#include "card_files.h"
#include "check.h"
#include "core/hash.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "music_check.h"
#include "settings_store.h"
#include "screens/scratch_screen.h"

enum { BLUETOOTH_FILE_BYTES = 8 + 38 * BLUETOOTH_SAVED_CAPACITY + 4 };

static uint32_t now;
static FixtureLibrary fixture;

static void advance(uint32_t milliseconds)
{
    now += milliseconds;
    fake_hal_set_milliseconds(now);
    app_step();
}

static void advance_in_steps(uint32_t milliseconds)
{
    for (uint32_t done = 0; done < milliseconds; done += 50) {
        advance(50);
    }
}

static void tap(Key key)
{
    fake_hal_queue_transition(key, true, now);
    fake_hal_queue_transition(key, false, now + 30);
    advance(40);
    advance(400);
}

static void add_saved_headphones(void)
{
    static uint8_t bytes[BLUETOOTH_FILE_BYTES];
    memset(bytes, 0, sizeof bytes);
    memcpy(bytes, "NBT1\1\1", 6);
    memset(bytes + 8, 0xA, 6);
    memcpy(bytes + 14, "Phones", 7);
    uint32_t checksum = hash_update(HASH_START, bytes, BLUETOOTH_FILE_BYTES - 4);
    for (int i = 0; i < 4; i++) bytes[BLUETOOTH_FILE_BYTES - 4 + i] = (uint8_t)(checksum >> (8 * i));
    fake_hal_add_file(BLUETOOTH_STORE_PATH, bytes, sizeof bytes);
}

static void prepare(bool with_track, bool with_bluetooth)
{
    fake_hal_reset();
    now = 1000;
    fake_hal_set_milliseconds(now);
    uint32_t size;
    const uint8_t *bytes = fixture_bytes(&size);
    fake_hal_add_file("/.echo/library.db", bytes, size);
    uint32_t covers_size;
    const uint8_t *covers = fixture_covers_bytes(&covers_size);
    fake_hal_add_file("/.echo/covers.bin", covers, covers_size);
    (void)card_files_prepare();
    music_check_note_firmware();
    if (with_track) {
        Player saved;
        player_init(&saved, fixture_library_open(&fixture));
        CHECK(player_play_list(&saved, browse_root_query(BROWSE_ALL_SONGS), 0, 1));
        player_toggle_pause(&saved);
        CHECK(player_save(&saved));
    }
    if (with_bluetooth) add_saved_headphones();
}

static void start(bool with_track, bool with_bluetooth)
{
    prepare(with_track, with_bluetooth);
    app_start();
    advance(400);
}

static void headphones_plugged_in_at_power_on_turn_bluetooth_off(void)
{
    prepare(false, true);
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_SINGLE_ENDED);
    app_start();
    CHECK(bluetooth_manager_enabled());
    advance_in_steps(6000);
    CHECK(!bluetooth_manager_enabled());
}

static void a_restart_after_usb_keeps_the_bluetooth_link(void)
{
    start(false, true);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    advance_in_steps(1000);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    advance_in_steps(1000);
    CHECK(bluetooth_manager_linked());
    int connects = fake_hal_bluetooth_connect_count();
    app_restart();
    advance_in_steps(1000);
    CHECK(fake_hal_bluetooth_powered());
    CHECK(bluetooth_manager_linked());
    CHECK_EQUAL(connects, fake_hal_bluetooth_connect_count());
}

static void the_volume_bar_stays_closed_after_twenty_five_days(void)
{
    start(false, false);
    tap(KEY_VOLUME_UP);
    CHECK(app_volume_hud_visible());
    advance_in_steps(3000);
    CHECK(!app_volume_hud_visible());
    advance(0x80000000u);
    advance(1000);
    CHECK(!app_volume_hud_visible());
}

static void the_charging_screen_closes_when_the_cable_is_pulled(void)
{
    start(false, false);
    const char *before = app_screen_title();
    fake_hal_set_battery((HalBattery){.known = true, .percent = 50, .charging = true, .usb_power = true});
    advance_in_steps(600);
    CHECK(strcmp("Charging", app_screen_title()) == 0);
    fake_hal_set_battery((HalBattery){.known = true, .percent = 50});
    advance_in_steps(600);
    CHECK(strcmp(before, app_screen_title()) == 0);
}

static void menu_on_the_pair_page_ends_pairing(void)
{
    start(true, true);
    CHECK(bluetooth_manager_last() != NULL);
    bluetooth_manager_pairing(true);
    CHECK(bluetooth_manager_last() == NULL);
    tap(KEY_MENU);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    CHECK(bluetooth_manager_last() != NULL);
}

static void bluetooth_stays_on_while_the_pair_page_is_searching(void)
{
    prepare(false, true);
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    SettingsStore chosen;
    settings_store_load(&chosen);
    chosen.settings.language = 1;
    (void)settings_store_save(&chosen);
    app_start();
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_pairing(true);
    for (int i = 0; i < 40; i++) {
        tap(KEY_WHEEL_DOWN);
        advance(10000);
    }
    CHECK(bluetooth_manager_enabled());
    bluetooth_manager_pairing(false);
    for (int i = 0; i < 40; i++) {
        tap(KEY_WHEEL_DOWN);
        advance(10000);
    }
    CHECK(!bluetooth_manager_enabled());
}

static void bluetooth_goes_off_when_the_pair_page_is_left_dark(void)
{
    prepare(false, true);
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    SettingsStore chosen;
    settings_store_load(&chosen);
    chosen.settings.language = 1;
    chosen.settings.auto_off = 0;
    (void)settings_store_save(&chosen);
    app_start();
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_pairing(true);
    for (int i = 0; i < 40 && fake_hal_display_on(); i++) {
        advance(10000);
    }
    CHECK(!fake_hal_display_on());
    CHECK(bluetooth_manager_pairing_on());
    for (int i = 0; i < 40; i++) {
        advance(10000);
    }
    CHECK(!bluetooth_manager_enabled());
}

static void keys_pressed_during_a_usb_session_are_dropped(void)
{
    start(false, false);
    int depth = app_screen_depth();
    fake_hal_queue_transition(KEY_PLAY, true, now);
    fake_hal_queue_transition(KEY_PLAY, false, now + 30);
    fake_hal_queue_transition(KEY_PLAY, true, now + 60);
    app_drop_key_presses();
    fake_hal_queue_transition(KEY_PLAY, false, now + 90);
    advance(100);
    advance_in_steps(1000);
    CHECK_EQUAL(depth, app_screen_depth());
    CHECK_EQUAL(PLAYER_IDLE, app_player_status().state);
}

static void a_volume_key_let_go_during_a_usb_session_does_not_repeat(void)
{
    start(false, false);
    uint8_t volume = fake_hal_audio_volume();
    fake_hal_queue_transition(KEY_VOLUME_UP, true, now);
    advance(20);
    fake_hal_queue_transition(KEY_VOLUME_UP, false, now + 10);
    app_drop_key_presses();
    advance_in_steps(3000);
    CHECK_EQUAL(volume, fake_hal_audio_volume());
}

static void a_key_let_go_under_a_notice_is_not_left_held(void)
{
    start(false, false);
    fake_hal_queue_transition(KEY_POWER, true, now);
    advance(100);
    app_drop_key_release(KEY_POWER);
    advance_in_steps(4000);
    CHECK_EQUAL(0, fake_hal_power_off_count());
}

static ScratchScreen scratch_screen;
static int scratch_opens;

static void *open_scratch(const void *theme, void *settings)
{
    scratch_opens++;
    return scratch_screen_init(&scratch_screen, theme, settings);
}

static void scratch_raw(HalKeyTransition transition)
{
    scratch_screen_raw(&scratch_screen, transition);
}

static bool scratch_take_exit(void)
{
    return scratch_screen_take_exit(&scratch_screen);
}

static const HalScratchModule SCRATCH_MODULE = {open_scratch, scratch_raw, scratch_take_exit};

static void both_volume_keys(void)
{
    fake_hal_queue_transition(KEY_VOLUME_UP, true, now);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, true, now + 30);
    advance(40);
    fake_hal_queue_transition(KEY_VOLUME_UP, false, now);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, false, now + 10);
    advance(600);
}

static void scratch_is_not_loaded_again_over_a_module_still_on_the_stack(void)
{
    start(false, false);
    fake_hal_set_scratch_module(&SCRATCH_MODULE);
    scratch_opens = 0;
    both_volume_keys();
    CHECK(strcmp("Scratch", app_screen_title()) == 0);
    int depth = app_screen_depth();
    fake_hal_set_battery((HalBattery){.known = true, .percent = 50, .charging = true, .usb_power = true});
    advance_in_steps(600);
    CHECK(strcmp("Scratch", app_screen_title()) == 0);
    both_volume_keys();
    CHECK_EQUAL(1, scratch_opens);
    CHECK_EQUAL(depth, app_screen_depth());
}

static void scratch_ignores_the_wheel_and_cut_while_dark_or_locked(void)
{
    start(false, false);
    fake_hal_set_scratch_module(&SCRATCH_MODULE);
    both_volume_keys();
    CHECK(strcmp("Scratch", app_screen_title()) == 0);
    CHECK(fake_hal_scratch_live());
    fake_hal_queue_transition(KEY_POWER, true, now);
    advance_in_steps(1500);
    fake_hal_queue_transition(KEY_POWER, false, now);
    advance_in_steps(500);
    CHECK(!fake_hal_display_on());
    CHECK(!fake_hal_scratch_live());
    tap(KEY_POWER);
    CHECK(fake_hal_display_on());
    CHECK(strcmp("Locked", app_screen_title()) == 0);
    CHECK(!fake_hal_scratch_live());
}

static void a_volume_key_held_while_a_game_opens_is_let_go(void)
{
    static const uint8_t GAME[128] = {'E', 'G'};
    prepare(false, false);
    fake_hal_add_file("/.echo/games/zz.bin", GAME, sizeof GAME);
    fake_hal_set_game_module(&SCRATCH_MODULE);
    app_start();
    advance(400);
    for (int tries = 0; tries < 12 && strcmp("Extras", app_screen_title()) != 0; tries++) {
        if (app_screen_depth() > 1) tap(KEY_POWER);
        tap(KEY_WHEEL_DOWN);
        tap(KEY_PLAY);
    }
    CHECK(strcmp("Extras", app_screen_title()) == 0);
    tap(KEY_PLAY);
    CHECK(strcmp("Games", app_screen_title()) == 0);
    tap(KEY_WHEEL_DOWN);
    fake_hal_queue_transition(KEY_PLAY, true, now);
    fake_hal_queue_transition(KEY_PLAY, false, now + 30);
    advance(40);
    fake_hal_queue_transition(KEY_VOLUME_UP, true, now);
    advance(150);
    advance_in_steps(400);
    CHECK(strcmp("Scratch", app_screen_title()) == 0);
    fake_hal_queue_transition(KEY_VOLUME_UP, false, now);
    advance(50);
    uint8_t volume = fake_hal_audio_volume();
    tap(KEY_POWER);
    advance_in_steps(3000);
    CHECK_EQUAL(volume, fake_hal_audio_volume());
    fake_hal_set_game_module(NULL);
}

static void the_charging_screen_is_never_stacked_twice(void)
{
    start(false, false);
    fake_hal_set_scratch_module(&SCRATCH_MODULE);
    int depth = app_screen_depth();
    fake_hal_set_battery((HalBattery){.known = true, .percent = 50, .charging = true, .usb_power = true});
    advance_in_steps(600);
    CHECK(strcmp("Charging", app_screen_title()) == 0);
    both_volume_keys();
    CHECK(strcmp("Scratch", app_screen_title()) == 0);
    for (int round = 0; round < 3; round++) {
        fake_hal_set_battery((HalBattery){.known = true, .percent = 50});
        advance_in_steps(600);
        fake_hal_set_battery((HalBattery){.known = true, .percent = 50, .charging = true, .usb_power = true});
        advance_in_steps(600);
    }
    CHECK_EQUAL(depth + 2, app_screen_depth());
    CHECK(strcmp("Scratch", app_screen_title()) == 0);
}

static void plugging_the_jack_after_the_clock_wraps_turns_bluetooth_off(void)
{
    prepare(false, true);
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    SettingsStore chosen;
    settings_store_load(&chosen);
    chosen.settings.language = 1;
    chosen.settings.auto_off = 0;
    (void)settings_store_save(&chosen);
    app_start();
    advance_in_steps(6000);
    advance(0xFFFFFFFFu - now + 1501u);
    bluetooth_manager_set_enabled(true, now);
    advance_in_steps(200);
    CHECK(bluetooth_manager_enabled());
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_SINGLE_ENDED);
    advance_in_steps(1000);
    CHECK(now < 4000);
    CHECK(!bluetooth_manager_enabled());
}

static void now_playing_is_never_stacked_twice(void)
{
    prepare(true, false);
    SettingsStore chosen;
    settings_store_load(&chosen);
    chosen.settings.language = 1;
    (void)settings_store_save(&chosen);
    app_start();
    advance(400);
    tap(KEY_PLAY);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    int depth = app_screen_depth();
    fake_hal_set_battery((HalBattery){.known = true, .percent = 50, .charging = true, .usb_power = true});
    advance_in_steps(600);
    CHECK(strcmp("Charging", app_screen_title()) == 0);
    fake_hal_queue_transition(KEY_PLAY, true, now);
    advance_in_steps(1200);
    fake_hal_queue_transition(KEY_PLAY, false, now);
    advance(50);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    fake_hal_queue_transition(KEY_POWER, true, now);
    advance_in_steps(1500);
    fake_hal_queue_transition(KEY_POWER, false, now);
    advance_in_steps(500);
    CHECK(!fake_hal_display_on());
    tap(KEY_POWER);
    for (int step = 0; step < 60 && strcmp("Locked", app_screen_title()) == 0; step++) {
        fake_hal_queue_transition(KEY_WHEEL_DOWN, true, now);
        fake_hal_queue_transition(KEY_WHEEL_DOWN, false, now + 5);
        advance(20);
    }
    advance_in_steps(500);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    CHECK_EQUAL(depth, app_screen_depth());
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(headphones_plugged_in_at_power_on_turn_bluetooth_off),
        TEST_CASE(a_restart_after_usb_keeps_the_bluetooth_link),
        TEST_CASE(the_volume_bar_stays_closed_after_twenty_five_days),
        TEST_CASE(the_charging_screen_closes_when_the_cable_is_pulled),
        TEST_CASE(menu_on_the_pair_page_ends_pairing),
        TEST_CASE(bluetooth_stays_on_while_the_pair_page_is_searching),
        TEST_CASE(bluetooth_goes_off_when_the_pair_page_is_left_dark),
        TEST_CASE(keys_pressed_during_a_usb_session_are_dropped),
        TEST_CASE(a_volume_key_let_go_during_a_usb_session_does_not_repeat),
        TEST_CASE(a_key_let_go_under_a_notice_is_not_left_held),
        TEST_CASE(scratch_is_not_loaded_again_over_a_module_still_on_the_stack),
        TEST_CASE(scratch_ignores_the_wheel_and_cut_while_dark_or_locked),
        TEST_CASE(a_volume_key_held_while_a_game_opens_is_let_go),
        TEST_CASE(the_charging_screen_is_never_stacked_twice),
        TEST_CASE(plugging_the_jack_after_the_clock_wraps_turns_bluetooth_off),
        TEST_CASE(now_playing_is_never_stacked_twice),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

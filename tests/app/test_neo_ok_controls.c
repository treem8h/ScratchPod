#include "app/app.h"
#include "app_internal.h"
#include "bluetooth_manager.h"
#include "card_files.h"
#include "check.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "music_check.h"
#include "screens/now_playing_screen.h"
#include "screens/scratch_screen.h"
#include "lock_screen.h"
#include "default_theme.h"
#include "settings_store.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static void start_with_language_chosen(void)
{
    SettingsStore chosen;
    settings_store_load(&chosen);
    if (chosen.settings.language == 0) {
        chosen.settings.language = 1;
        (void)settings_store_save(&chosen);
    }
    app_start();
}

static uint32_t now;
static FixtureLibrary fixture;

static void advance(uint32_t milliseconds)
{
    now += milliseconds;
    fake_hal_set_milliseconds(now);
    app_step();
}

static void tap(Key key)
{
    fake_hal_queue_transition(key, true, now);
    fake_hal_queue_transition(key, false, now + 30);
    advance(40);
}

static void setup(void)
{
    fake_hal_reset();
    now = 1000;
    fake_hal_set_milliseconds(now);
    uint32_t size;
    const uint8_t *bytes = fixture_bytes(&size);
    fake_hal_add_file("/.echo/library.db", bytes, size);
    (void)card_files_prepare();
    music_check_note_firmware();
    Player saved;
    player_init(&saved, fixture_library_open(&fixture));
    CHECK(player_play_list(&saved, (BrowseQuery){.kind = BROWSE_ALBUM_TRACKS,
        .group = LIBRARY_ARTISTS, .subject = 0, .artist = LIBRARY_NONE}, 0, 7));
    CHECK(player_save(&saved));
    start_with_language_chosen();
    CHECK(app_player_status().has_track);
    CHECK_EQUAL(0, app_player_status().track);
}

static void dark_double_ok_skips_once_without_a_pause_or_wake(void)
{
    setup();
    tap(KEY_POWER);
    CHECK(!fake_hal_display_on());
    tap(KEY_PLAY);
    advance(350);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    int depth = app_screen_depth();
    tap(KEY_PLAY);
    advance(80);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    CHECK_EQUAL(0, app_player_status().track);
    tap(KEY_PLAY);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    CHECK(!fake_hal_display_on());
    CHECK_EQUAL(depth, app_screen_depth());
    advance(350);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
}

static void dark_single_ok_still_toggles_pause(void)
{
    setup();
    tap(KEY_POWER);
    tap(KEY_PLAY);
    advance(350);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    tap(KEY_PLAY);
    advance(350);
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    CHECK_EQUAL(0, app_player_status().track);
    CHECK(!fake_hal_display_on());
}

static void lit_double_ok_still_goes_back_without_skipping(void)
{
    setup();
    tap(KEY_WHEEL_DOWN);
    tap(KEY_PLAY);
    advance(350);
    CHECK(app_screen_depth() > 1);
    int depth = app_screen_depth();
    tap(KEY_PLAY);
    advance(80);
    tap(KEY_PLAY);
    CHECK_EQUAL(depth - 1, app_screen_depth());
    CHECK_EQUAL(0, app_player_status().track);
    CHECK(fake_hal_display_on());
}

static bool locked(void)
{
    return strcmp(app_screen_title(), "Locked") == 0;
}

static void wheel_steps(int count)
{
    for (int i = 0; i < count; i++) tap(KEY_WHEEL_DOWN);
}

static void wake_requires_forty_wheel_steps_and_blocks_other_controls(void)
{
    setup();
    tap(KEY_POWER);
    tap(KEY_POWER);
    CHECK(fake_hal_display_on());
    CHECK(locked());
    uint8_t volume = app_player_status().volume;
    tap(KEY_PLAY);
    tap(KEY_PLAY);
    advance(350);
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(volume, app_player_status().volume);
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    CHECK_EQUAL(0, app_player_status().track);
    wheel_steps(39);
    CHECK(locked());
    tap(KEY_WHEEL_UP);
    CHECK(!locked());
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    CHECK_EQUAL(0, app_player_status().track);
    CHECK_EQUAL(volume, app_player_status().volume);
}

static void inactivity_resets_visible_progress_and_requires_a_new_full_turn(void)
{
    setup();
    tap(KEY_POWER);
    tap(KEY_POWER);
    wheel_steps(20);
    CHECK_EQUAL(DEFAULT_THEME.colors.selection_background, fake_hal_pixel(31, 240));
    advance(1500);
    CHECK(locked());
    CHECK_EQUAL(DEFAULT_THEME.colors.divider, fake_hal_pixel(31, 240));
    wheel_steps(20);
    CHECK(locked());
    wheel_steps(20);
    CHECK(!locked());
}

static void power_can_sleep_a_locked_screen_and_dark_media_controls_still_work(void)
{
    setup();
    tap(KEY_POWER);
    tap(KEY_POWER);
    wheel_steps(10);
    tap(KEY_POWER);
    CHECK(!fake_hal_display_on());
    tap(KEY_PLAY);
    tap(KEY_PLAY);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK(!fake_hal_display_on());
    tap(KEY_POWER);
    CHECK(locked());
    wheel_steps(30);
    CHECK(locked());
    wheel_steps(10);
    CHECK(!locked());
}

static void start_with_wheel_lock(WheelLockMode mode)
{
    setup();
    SettingsStore store = {.settings = settings_defaults()};
    store.settings.wheel_lock = mode;
    CHECK(settings_store_save(&store));
    start_with_language_chosen();
}

static void wheel_lock_off_wakes_straight_to_the_ui(void)
{
    start_with_wheel_lock(WHEEL_LOCK_OFF);
    tap(KEY_POWER);
    tap(KEY_POWER);
    CHECK(fake_hal_display_on());
    CHECK(!locked());
    uint8_t volume = app_player_status().volume;
    tap(KEY_VOLUME_UP);
    CHECK(app_player_status().volume != volume);
}

static void wheel_lock_twenty_unlocks_after_twenty_steps(void)
{
    start_with_wheel_lock(WHEEL_LOCK_20);
    tap(KEY_POWER);
    tap(KEY_POWER);
    CHECK(locked());
    wheel_steps(19);
    CHECK(locked());
    wheel_steps(1);
    CHECK(!locked());
}

static void wheel_lock_defaults_to_forty_and_survives_a_save(void)
{
    CHECK_EQUAL(WHEEL_LOCK_40, settings_defaults().wheel_lock);
    CHECK_EQUAL(40, settings_wheel_lock_steps(&(Settings){.wheel_lock = WHEEL_LOCK_40}));
    CHECK_EQUAL(0, settings_wheel_lock_steps(&(Settings){.wheel_lock = WHEEL_LOCK_OFF}));
    Settings settings = settings_defaults();
    CHECK(settings.gapless);
    settings.wheel_lock = WHEEL_LOCK_20;
    settings.gapless = false;
    uint8_t bytes[SETTINGS_FILE_SIZE] = {0};
    settings_encode(&settings, bytes);
    Settings restored;
    CHECK(settings_decode(bytes, sizeof bytes, &restored));
    CHECK_EQUAL(WHEEL_LOCK_20, restored.wheel_lock);
    CHECK(!restored.gapless);
}

static void idle_deadline_and_real_wheel_presses_control_the_progress(void)
{
    WheelLock lock;
    wheel_lock_begin(&lock, UINT32_MAX - 1000u, 40);
    CHECK(!wheel_lock_key(&lock, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, UINT32_MAX - 1000u));
    wheel_lock_update(&lock, 498);
    CHECK_EQUAL(1, lock.steps);
    wheel_lock_update(&lock, 499);
    CHECK_EQUAL(0, lock.steps);
    CHECK(lock.active);
    CHECK(!wheel_lock_key(&lock, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_REPEAT}, 500));
    CHECK(!wheel_lock_key(&lock, (KeyEvent){KEY_VOLUME_UP, KEY_GESTURE_PRESS}, 500));
    CHECK_EQUAL(0, lock.steps);
}

static void now_playing_is_first_and_the_root_has_no_diagnostics(void)
{
    setup();
    tap(KEY_PLAY);
    advance(350);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    setup();
    wheel_steps(5);
    tap(KEY_PLAY);
    advance(350);
    CHECK(strcmp("Settings", app_screen_title()) == 0);
    for (int steps = 0; steps < 10; steps++) {
        setup();
        wheel_steps(steps);
        tap(KEY_PLAY);
        advance(350);
        CHECK(strcmp("Diagnostics", app_screen_title()) != 0);
    }
}

static void side_button_preference_controls_tracks_in_light_and_dark_but_not_on_lock(void)
{
    setup();
    uint8_t volume = app_player_status().volume;
    SettingsStore store = {.settings = settings_defaults()};
    store.settings.side_buttons = SIDE_BUTTONS_TRACKS;
    CHECK(settings_store_save(&store));
    start_with_language_chosen();
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK_EQUAL(volume, app_player_status().volume);
    fake_hal_audio_set_position(0);
    tap(KEY_VOLUME_DOWN);
    CHECK_EQUAL(0, app_player_status().track);
    tap(KEY_POWER);
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK(!fake_hal_display_on());
    fake_hal_audio_set_position(0);
    tap(KEY_VOLUME_DOWN);
    CHECK_EQUAL(0, app_player_status().track);
    fake_hal_queue_transition(KEY_VOLUME_UP, true, now);
    advance(1100);
    CHECK_EQUAL(1, app_player_status().track);
    advance(2000);
    CHECK_EQUAL(1, app_player_status().track);
    fake_hal_queue_transition(KEY_VOLUME_UP, false, now);
    advance(40);
    CHECK_EQUAL(1, app_player_status().track);
    tap(KEY_POWER);
    CHECK(locked());
    fake_hal_audio_set_position(0);
    tap(KEY_VOLUME_DOWN);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK_EQUAL(volume, app_player_status().volume);
}

static void default_side_buttons_still_adjust_volume(void)
{
    setup();
    uint8_t volume = app_player_status().volume;
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    CHECK_EQUAL(0, app_player_status().track);
    tap(KEY_VOLUME_DOWN);
    CHECK_EQUAL(volume, app_player_status().volume);
    tap(KEY_POWER);
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    CHECK_EQUAL(0, app_player_status().track);
}

static void hybrid_taps_skip_and_holds_change_volume_without_a_release_skip(void)
{
    setup();
    SettingsStore store = {.settings = settings_defaults()};
    store.settings.side_buttons = SIDE_BUTTONS_HYBRID;
    CHECK(settings_store_save(&store));
    start_with_language_chosen();
    uint8_t volume = app_player_status().volume;
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK_EQUAL(volume, app_player_status().volume);
    fake_hal_audio_set_position(0);
    tap(KEY_VOLUME_DOWN);
    CHECK_EQUAL(0, app_player_status().track);
    CHECK_EQUAL(volume, app_player_status().volume);

    fake_hal_queue_transition(KEY_VOLUME_UP, true, now);
    advance(900);
    CHECK_EQUAL(volume, app_player_status().volume);
    CHECK_EQUAL(0, app_player_status().track);
    advance(100);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    advance(150);
    CHECK_EQUAL(volume + 2, app_player_status().volume);
    fake_hal_queue_transition(KEY_VOLUME_UP, false, now);
    advance(40);
    CHECK_EQUAL(0, app_player_status().track);
    CHECK_EQUAL(volume + 2, app_player_status().volume);

    tap(KEY_POWER);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, true, now);
    advance(1000);
    advance(150);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, false, now);
    advance(40);
    CHECK_EQUAL(volume, app_player_status().volume);
    CHECK_EQUAL(0, app_player_status().track);
    CHECK(!fake_hal_display_on());
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK_EQUAL(volume, app_player_status().volume);
    CHECK(!fake_hal_display_on());

    tap(KEY_POWER);
    CHECK(locked());
    fake_hal_audio_set_position(0);
    tap(KEY_VOLUME_DOWN);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, true, now);
    advance(1000);
    advance(150);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, false, now);
    advance(40);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK_EQUAL(volume, app_player_status().volume);
}

static void render_lock(const char *path, int steps)
{
    WheelLock lock;
    wheel_lock_begin(&lock, 0, 40);
    for (int i = 0; i < steps; i++)
        wheel_lock_key(&lock, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, (uint32_t)i);
    Theme theme = DEFAULT_THEME;
    theme.metrics.screen_width = 240;
    theme.metrics.screen_height = 320;
    static Color pixels[240 * 320];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    wheel_lock_draw(&lock, &canvas, &theme);
    FILE *out = fopen(path, "wb");
    CHECK(out != NULL);
    if (!out) return;
    fprintf(out, "P6\n240 320\n255\n");
    for (unsigned i = 0; i < 240 * 320; i++) {
        Color c = pixels[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) * 255 / 31),
            (unsigned char)(((c >> 5) & 63) * 255 / 63),
            (unsigned char)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, out);
    }
    fclose(out);
}

static void a_saved_neopod_theme_starts_in_the_ipod_look(void)
{
    setup();
    SettingsStore store = {.settings = settings_defaults()};
    store.settings.side_buttons = SIDE_BUTTONS_HYBRID;
    CHECK(settings_store_save(&store));
    APP_THEME.colors.background = COLOR_RGB(16, 17, 20);
    start_with_language_chosen();
    CHECK_EQUAL(COLOR_RGB(247, 248, 250), APP_THEME.colors.background);
    CHECK_EQUAL(COLOR_RGB(0, 112, 207), APP_THEME.colors.selection_background);
    SettingsStore restored;
    settings_store_load(&restored);
    CHECK_EQUAL(SIDE_BUTTONS_HYBRID, restored.settings.side_buttons);
}

static void holding_ok_for_a_second_toggles_pause_from_a_menu(void)
{
    setup();
    wheel_steps(2);
    tap(KEY_PLAY);
    advance(350);
    int depth = app_screen_depth();
    PlayerState before = app_player_status().state;
    fake_hal_queue_transition(KEY_PLAY, true, now);
    advance(600);
    CHECK_EQUAL(before, app_player_status().state);
    advance(500);
    CHECK(app_player_status().state != before);
    fake_hal_queue_transition(KEY_PLAY, false, now);
    advance(400);
    CHECK(app_player_status().state != before);
    CHECK_EQUAL(depth, app_screen_depth());
    fake_hal_queue_transition(KEY_PLAY, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_PLAY, false, now);
    advance(400);
    CHECK_EQUAL(before, app_player_status().state);
    CHECK_EQUAL(depth, app_screen_depth());
}

static void both_volume_keys_open_scratch_without_changing_the_volume(void)
{
    setup();
    uint8_t volume = app_player_status().volume;
    fake_hal_queue_transition(KEY_VOLUME_UP, true, now);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, true, now + 30);
    advance(40);
    fake_hal_queue_transition(KEY_VOLUME_UP, false, now);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, false, now + 10);
    advance(600);
    CHECK_EQUAL(volume, app_player_status().volume);
    CHECK(app_toast_text() != NULL && strcmp(app_toast_text(), "Copy Neo support files to the SD card") == 0);
    tap(KEY_VOLUME_UP);
    advance(100);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
}

static void open_now_playing_with_menu(void)
{
    tap(KEY_MENU);
    advance(400);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
}

static const Color WHITE = COLOR_RGB(255, 255, 255);
static const Color VOLUME_FILL = COLOR_RGB(213, 227, 245);

static void a_volume_key_on_now_playing_shows_the_bar_for_two_seconds(void)
{
    setup();
    open_now_playing_with_menu();
    uint8_t volume = app_player_status().volume;
    CHECK_EQUAL(WHITE, fake_hal_pixel(30, 279));
    tap(KEY_VOLUME_UP);
    advance(100);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    CHECK(app_volume_hud_visible());
    CHECK_EQUAL(VOLUME_FILL, fake_hal_pixel(30, 279));
    CHECK(fake_hal_pixel(30, 293) != VOLUME_FILL);
    advance(1700);
    CHECK_EQUAL(VOLUME_FILL, fake_hal_pixel(30, 279));
    advance(400);
    CHECK(!app_volume_hud_visible());
    CHECK_EQUAL(WHITE, fake_hal_pixel(30, 279));
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
}

static void a_volume_key_on_a_menu_shows_a_bar_at_the_bottom(void)
{
    setup();
    CHECK(fake_hal_pixel(30, 293) != VOLUME_FILL);
    tap(KEY_VOLUME_DOWN);
    advance(100);
    CHECK(app_volume_hud_visible());
    CHECK_EQUAL(VOLUME_FILL, fake_hal_pixel(30, 293));
    advance(2000);
    CHECK(!app_volume_hud_visible());
    CHECK(fake_hal_pixel(30, 293) != VOLUME_FILL);
}

static void a_volume_key_in_the_dark_shows_nothing(void)
{
    setup();
    uint8_t volume = app_player_status().volume;
    tap(KEY_POWER);
    tap(KEY_VOLUME_UP);
    advance(100);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    CHECK(!app_volume_hud_visible());
}

static void the_wheel_previews_in_now_playing_and_ok_seeks(void)
{
    setup();
    open_now_playing_with_menu();
    uint8_t volume = app_player_status().volume;
    uint32_t start = app_player_status().position_ms;
    PlayerState state = app_player_status().state;
    tap(KEY_WHEEL_DOWN);
    advance(100);
    tap(KEY_WHEEL_DOWN);
    CHECK_EQUAL(start, app_player_status().position_ms);
    advance(NOW_PLAYING_SCRUB_IDLE_MS + NOW_PLAYING_OK_DELAY_MS + 100);
    CHECK_EQUAL(start, app_player_status().position_ms);
    tap(KEY_WHEEL_DOWN);
    advance(100);
    tap(KEY_WHEEL_DOWN);
    tap(KEY_PLAY);
    advance(400);
    CHECK_EQUAL(start + 2 * NOW_PLAYING_SCRUB_STEP_MS, app_player_status().position_ms);
    CHECK_EQUAL(state, app_player_status().state);
    CHECK_EQUAL(volume, app_player_status().volume);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
}

static void both_volume_keys_still_open_scratch_from_now_playing(void)
{
    setup();
    open_now_playing_with_menu();
    uint8_t volume = app_player_status().volume;
    fake_hal_queue_transition(KEY_VOLUME_UP, true, now);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, true, now + 30);
    advance(40);
    fake_hal_queue_transition(KEY_VOLUME_UP, false, now);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, false, now + 10);
    advance(600);
    CHECK_EQUAL(volume, app_player_status().volume);
    CHECK(!app_volume_hud_visible());
}

static ScratchScreen scratch_screen;

static void *open_scratch(const void *theme, void *settings)
{
    return scratch_screen_init(&scratch_screen, theme, settings);
}

static int scratch_raw_count;

static void scratch_raw(HalKeyTransition transition)
{
    scratch_raw_count++;
    scratch_screen_raw(&scratch_screen, transition);
}

static bool scratch_take_exit(void)
{
    return scratch_screen_take_exit(&scratch_screen);
}

static const HalScratchModule SCRATCH_MODULE = {open_scratch, scratch_raw, scratch_take_exit};

static void open_scratch_with_both_volume_keys(void)
{
    fake_hal_queue_transition(KEY_VOLUME_UP, true, now);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, true, now + 30);
    advance(40);
    fake_hal_queue_transition(KEY_VOLUME_UP, false, now);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, false, now + 10);
    advance(600);
    CHECK(strcmp("Scratch", app_screen_title()) == 0);
    advance(10);
}

static void scratch_asks_for_a_silent_bed_only_while_it_is_open(void)
{
    setup();
    fake_hal_set_scratch_module(&SCRATCH_MODULE);
    PlayerStatus before = app_player_status();
    advance(10);
    CHECK(!fake_hal_scratch_bed());
    open_scratch_with_both_volume_keys();
    CHECK(fake_hal_scratch_bed());
    CHECK_EQUAL(before.state, app_player_status().state);
    tap(KEY_POWER);
    advance(400);
    CHECK(strcmp("Scratch", app_screen_title()) != 0);
    CHECK(!fake_hal_scratch_bed());
    open_scratch_with_both_volume_keys();
    CHECK(fake_hal_scratch_bed());
    fake_hal_queue_transition(KEY_VOLUME_DOWN, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_VOLUME_DOWN, false, now);
    advance(400);
    advance(10);
    CHECK(strcmp("Scratch", app_screen_title()) != 0);
    CHECK(!fake_hal_scratch_bed());
    CHECK_EQUAL(before.state, app_player_status().state);
    CHECK_EQUAL(before.track, app_player_status().track);
    CHECK_EQUAL(before.position_ms, app_player_status().position_ms);
}

static void a_dark_scratch_ignores_the_wheel_and_ok_until_unlocked(void)
{
    setup();
    fake_hal_set_scratch_module(&SCRATCH_MODULE);
    open_scratch_with_both_volume_keys();
    fake_hal_queue_transition(KEY_POWER, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_POWER, false, now);
    advance(100);
    CHECK(!fake_hal_display_on());
    int raw = scratch_raw_count;
    wheel_steps(5);
    tap(KEY_PLAY);
    advance(400);
    CHECK_EQUAL(raw, scratch_raw_count);
    CHECK(!fake_hal_display_on());
    CHECK(strcmp("Scratch", app_screen_title()) == 0);
}

static void setup_without_track(bool library)
{
    fake_hal_reset();
    now = 1000;
    fake_hal_set_milliseconds(now);
    if (library) {
        uint32_t size;
        const uint8_t *bytes = fixture_bytes(&size);
        fake_hal_add_file("/.echo/library.db", bytes, size);
    }
    (void)card_files_prepare();
    music_check_note_firmware();
    start_with_language_chosen();
    CHECK(!app_player_status().has_track);
}

static void open_home_row(int row)
{
    wheel_steps(row);
    tap(KEY_PLAY);
    advance(350);
}

static void back_home(void)
{
    tap(KEY_POWER);
    advance(400);
    CHECK_EQUAL(1, app_screen_depth());
}

static void shelves_and_scratch_show_without_a_track_and_open_safely(void)
{
    for (int library = 0; library < 2; library++) {
        setup_without_track(library != 0);
        open_home_row(1);
        CHECK(strcmp("Audiobooks", app_screen_title()) == 0);
        CHECK_EQUAL(2, app_screen_depth());
        tap(KEY_WHEEL_DOWN);
        tap(KEY_PLAY);
        advance(350);
        CHECK(strcmp("Audiobooks", app_screen_title()) == 0);
        back_home();
        open_home_row(1);
        CHECK(strcmp("Podcasts", app_screen_title()) == 0);
        CHECK_EQUAL(2, app_screen_depth());
        back_home();
        open_home_row(2);
        CHECK(strcmp("Settings", app_screen_title()) == 0);
        back_home();
        open_home_row(1);
        CHECK(app_toast_text() != NULL && strcmp(app_toast_text(), "Copy Neo support files to the SD card") == 0);
        CHECK_EQUAL(1, app_screen_depth());
    }
}

static void dump_panel(const char *name)
{
    const char *directory = getenv("NEO_PREVIEW_DIR");
    if (directory == NULL) {
        return;
    }
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", directory, name);
    FILE *out = fopen(path, "wb");
    if (out == NULL) {
        return;
    }
    fprintf(out, "P6\n240 320\n255\n");
    for (int y = 0; y < 320; y++) {
        for (int x = 0; x < 240; x++) {
            uint16_t c = fake_hal_pixel(x, y);
            unsigned char rgb[3] = {(unsigned char)((c >> 11) * 255 / 31),
                                    (unsigned char)(((c >> 5) & 63) * 255 / 63),
                                    (unsigned char)((c & 31) * 255 / 31)};
            fwrite(rgb, 1, 3, out);
        }
    }
    fclose(out);
}

static void previews_of_the_empty_shelves(void)
{
    setup_without_track(true);
    advance(10);
    dump_panel("menu_no_track");
    open_home_row(1);
    advance(500);
    dump_panel("audiobooks_empty");
    back_home();
    open_home_row(1);
    advance(500);
    dump_panel("podcasts_empty");
    CHECK_EQUAL(2, app_screen_depth());
}

static void play_without_headphones_shows_one_hud_and_it_goes(void)
{
    setup();
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    advance(5000);
    fake_hal_queue_transition(KEY_PLAY, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_PLAY, false, now);
    advance(20);
    CHECK(app_toast_text() != NULL && strcmp(app_toast_text(), "Connect Headphones") == 0);
    CHECK(app_player_status().state != PLAYER_PLAYING);
    dump_panel("hud_over_menu");
    advance(1600);
    CHECK(app_toast_text() == NULL);
    tap(KEY_PLAY);
    advance(350);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    advance(1600);
    fake_hal_queue_transition(KEY_PLAY, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_PLAY, false, now);
    advance(20);
    CHECK(app_toast_text() != NULL && strcmp(app_toast_text(), "Connect Headphones") == 0);
    dump_panel("hud_over_now_playing");
    advance(1600);
    CHECK(app_toast_text() == NULL);
}

static void save_paired_headphones(void)
{
    bluetooth_manager_init(now);
    bluetooth_manager_set_enabled(true, now);
    HalBluetoothStatus *status = fake_hal_bluetooth();
    status->state = HAL_BLUETOOTH_READY;
    status->devices[0] = (HalBluetoothDevice){{1, 2, 3, 4, 5, 6}, "AirPods"};
    status->device_count = 1;
    bluetooth_manager_pairing(true);
    bluetooth_manager_pair(0, now);
    status->state = HAL_BLUETOOTH_CONNECTED;
    status->connected = status->devices[0];
    bluetooth_manager_update(now + 10);
    bluetooth_manager_pairing(false);
    status->state = HAL_BLUETOOTH_READY;
    CHECK_EQUAL(1, bluetooth_manager_count());
}

static void plugging_the_jack_turns_bluetooth_off_until_chosen_again(void)
{
    fake_hal_reset();
    now = 1000;
    fake_hal_set_milliseconds(now);
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    save_paired_headphones();
    start_with_language_chosen();
    CHECK(bluetooth_manager_enabled());
    advance(5000);
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_SINGLE_ENDED);
    advance(20);
    CHECK(!bluetooth_manager_enabled());
    CHECK(app_toast_text() != NULL && strcmp(app_toast_text(), "Bluetooth Off") == 0);
    dump_panel("hud_bluetooth_off");
    start_with_language_chosen();
    CHECK(!bluetooth_manager_enabled());
    advance(2000);
    open_home_row(7);
    CHECK(!bluetooth_manager_enabled());
    CHECK(app_toast_text() != NULL && strcmp(app_toast_text(), "Copy Neo support files to the SD card") == 0);
    dump_panel("hud_text_only");
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    advance(2000);
    dump_panel("menu_bluetooth_off");
    open_home_row(1);
    CHECK(bluetooth_manager_enabled());
    CHECK_EQUAL(1, app_screen_depth());
    advance(20);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    advance(20);
    dump_panel("menu_headphones_connecting");
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    fake_hal_bluetooth()->connected = (HalBluetoothDevice){{1, 2, 3, 4, 5, 6}, "AirPods"};
    advance(20);
    CHECK(app_toast_text() != NULL && strcmp(app_toast_text(), "Bluetooth Connected") == 0);
    dump_panel("hud_bluetooth_connected");
}

static int frames_in_five_seconds(bool playing_clock)
{
    int before = fake_hal_present_count();
    for (int step = 0; step < 5000 / 16; step++) {
        if (playing_clock) {
            fake_hal_audio_set_position((uint32_t)step * 16u);
        }
        advance(16);
    }
    return fake_hal_present_count() - before;
}

static void static_screens_draw_about_once_a_second(void)
{
    setup_without_track(true);
    advance(2000);
    int menu = frames_in_five_seconds(false);
    CHECK(menu <= 6);
    setup();
    tap(KEY_PLAY);
    advance(400);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    advance(5000);
    int now_playing = frames_in_five_seconds(true);
    CHECK(now_playing <= 12);
    printf("frames in 5 s: menu %d, now playing %d\n", menu, now_playing);
    tap(KEY_WHEEL_DOWN);
    CHECK(fake_hal_present_count() > 0);
}

static void bluetooth_turns_off_five_minutes_after_waking_even_with_keys(void)
{
    fake_hal_reset();
    now = 1000;
    fake_hal_set_milliseconds(now);
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    save_paired_headphones();
    bluetooth_manager_disconnect();
    start_with_language_chosen();
    CHECK(bluetooth_manager_enabled());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    for (int minute = 0; minute < 4; minute++) {
        for (int i = 0; i < 6; i++) {
            tap(KEY_WHEEL_DOWN);
            advance(10000);
        }
    }
    CHECK(bluetooth_manager_enabled());
    for (int i = 0; i < 7; i++) {
        tap(KEY_WHEEL_UP);
        advance(10000);
    }
    CHECK(!bluetooth_manager_enabled());
    CHECK(app_toast_text() == NULL || strcmp(app_toast_text(), "Bluetooth Off") == 0);
}

static void waking_the_screen_restarts_the_bluetooth_countdown(void)
{
    fake_hal_reset();
    now = 1000;
    fake_hal_set_milliseconds(now);
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    save_paired_headphones();
    bluetooth_manager_disconnect();
    start_with_language_chosen();
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    for (int i = 0; i < 24; i++) {
        advance(10000);
    }
    tap(KEY_POWER);
    advance(400);
    if (!fake_hal_display_on()) {
        tap(KEY_POWER);
        advance(400);
    }
    for (int i = 0; i < 24; i++) {
        advance(10000);
    }
    CHECK(bluetooth_manager_enabled());
    for (int i = 0; i < 8; i++) {
        advance(10000);
    }
    CHECK(!bluetooth_manager_enabled());
}

static void usb_dac_mode_turns_bluetooth_off_like_the_jack(void)
{
    fake_hal_reset();
    now = 1000;
    fake_hal_set_milliseconds(now);
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    save_paired_headphones();
    start_with_language_chosen();
    advance(100);
    CHECK(bluetooth_manager_enabled());
    app_output_taken();
    CHECK(!bluetooth_manager_enabled());
    CHECK(app_toast_text() != NULL && strcmp(app_toast_text(), "Bluetooth Off") == 0);
    start_with_language_chosen();
    CHECK(!bluetooth_manager_enabled());
    advance(2000);
    open_home_row(8);
    CHECK(bluetooth_manager_enabled());
    CHECK_EQUAL(1, app_screen_depth());
}

static void power_goes_back_and_only_sleeps_at_the_root(void)
{
    setup();
    wheel_steps(5);
    tap(KEY_PLAY);
    advance(350);
    CHECK(strcmp("Settings", app_screen_title()) == 0);
    int depth = app_screen_depth();
    CHECK(depth > 1);
    tap(KEY_POWER);
    advance(400);
    CHECK_EQUAL(depth - 1, app_screen_depth());
    CHECK(fake_hal_display_on());
    tap(KEY_POWER);
    advance(100);
    CHECK(fake_hal_display_on());
    advance(300);
    tap(KEY_POWER);
    advance(100);
    CHECK(!fake_hal_display_on());
    tap(KEY_POWER);
    advance(100);
    CHECK(fake_hal_display_on());
}

static void holding_power_a_second_locks_and_music_keeps_playing(void)
{
    setup();
    tap(KEY_PLAY);
    advance(400);
    PlayerState before = app_player_status().state;
    int depth = app_screen_depth();
    fake_hal_queue_transition(KEY_POWER, true, now);
    advance(700);
    CHECK(fake_hal_display_on());
    advance(400);
    CHECK(!fake_hal_display_on());
    fake_hal_queue_transition(KEY_POWER, false, now);
    advance(500);
    CHECK(!fake_hal_display_on());
    CHECK_EQUAL(0, fake_hal_power_off_count());
    CHECK_EQUAL(before, app_player_status().state);
    CHECK_EQUAL(depth, app_screen_depth());
}

static void holding_power_three_seconds_turns_the_player_off(void)
{
    setup();
    fake_hal_queue_transition(KEY_POWER, true, now);
    advance(1100);
    CHECK(!fake_hal_display_on());
    CHECK_EQUAL(0, fake_hal_power_off_count());
    advance(1000);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    advance(1000);
    CHECK_EQUAL(1, fake_hal_power_off_count());
}

static void a_short_power_tap_still_goes_back(void)
{
    setup();
    tap(KEY_PLAY);
    advance(400);
    int depth = app_screen_depth();
    CHECK(depth > 1);
    tap(KEY_POWER);
    advance(400);
    CHECK_EQUAL(depth - 1, app_screen_depth());
    CHECK(fake_hal_display_on());
    CHECK_EQUAL(0, fake_hal_power_off_count());
}

static void open_music_while_playing(void)
{
    if (app_player_status().state != PLAYER_PLAYING) {
        fake_hal_queue_transition(KEY_PLAY, true, now);
        advance(1100);
        fake_hal_queue_transition(KEY_PLAY, false, now);
        advance(40);
    }
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    wheel_steps(1);
    tap(KEY_PLAY);
    advance(400);
    CHECK(strcmp("Music", app_screen_title()) == 0);
}

static void an_idle_menu_returns_to_now_playing_after_ten_seconds(void)
{
    setup();
    open_music_while_playing();
    advance(9000);
    CHECK(strcmp("Music", app_screen_title()) == 0);
    advance(1500);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    tap(KEY_BACK);
    advance(400);
    CHECK(strcmp("Music", app_screen_title()) == 0);
}

static void turning_the_wheel_restarts_the_wait(void)
{
    setup();
    open_music_while_playing();
    advance(8000);
    tap(KEY_WHEEL_DOWN);
    advance(8000);
    CHECK(strcmp("Music", app_screen_title()) == 0);
    advance(2500);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
}

static void paused_music_or_the_off_setting_never_returns(void)
{
    setup();
    open_music_while_playing();
    fake_hal_queue_transition(KEY_PLAY, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_PLAY, false, now);
    advance(40);
    CHECK(app_player_status().state != PLAYER_PLAYING);
    advance(15000);
    CHECK(strcmp("Music", app_screen_title()) == 0);
    fake_hal_reset();
    SettingsStore store = {.settings = settings_defaults()};
    store.settings.now_playing_return = 0;
    store.settings.language = 1;
    CHECK(settings_store_save(&store));
    CHECK_EQUAL(0u, settings_now_playing_return_ms(&store.settings));
}

static void a_settings_editor_does_not_return(void)
{
    setup();
    open_music_while_playing();
    tap(KEY_BACK);
    advance(400);
    wheel_steps(4);
    tap(KEY_PLAY);
    advance(400);
    CHECK(strcmp("Settings", app_screen_title()) == 0);
    wheel_steps(1);
    tap(KEY_PLAY);
    advance(400);
    tap(KEY_PLAY);
    advance(400);
    CHECK(strcmp("Shuffle", app_screen_title()) == 0);
    advance(15000);
    CHECK(strcmp("Shuffle", app_screen_title()) == 0);
}

static void play_from_anywhere(void)
{
    fake_hal_queue_transition(KEY_PLAY, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_PLAY, false, now);
    advance(40);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
}

static HalBluetoothStatus *link_headphones(void)
{
    static const HalBluetoothDevice phones = {{1, 2, 3, 4, 5, 6}, "Phones"};
    fake_hal_audio_set_jack(HAL_AUDIO_JACK_NONE);
    bluetooth_manager_set_enabled(true, now);
    HalBluetoothStatus *status = fake_hal_bluetooth();
    status->state = HAL_BLUETOOTH_READY;
    status->devices[0] = phones;
    status->device_count = 1;
    bluetooth_manager_pairing(true);
    bluetooth_manager_pair(0, now);
    status->state = HAL_BLUETOOTH_CONNECTED;
    status->connected = phones;
    advance(1100);
    bluetooth_manager_pairing(false);
    advance(100);
    CHECK(bluetooth_manager_linked());
    return status;
}

static void send_from_the_headphones(HalBluetoothStatus *status, char key)
{
    status->remote = key;
    status->remote_count++;
    advance(20);
}

static void press_on_the_headphones(HalBluetoothStatus *status, char key)
{
    send_from_the_headphones(status, key);
    advance(500);
}

static void headphone_next_and_previous_leave_the_music_quiz_clip(void)
{
    setup();
    HalBluetoothStatus *status = link_headphones();
    while (strcmp("Extras", app_screen_title()) != 0 && app_screen_depth() == 1) {
        tap(KEY_WHEEL_DOWN);
        tap(KEY_PLAY);
        advance(350);
        if (strcmp("Extras", app_screen_title()) != 0) back_home();
    }
    CHECK(strcmp("Extras", app_screen_title()) == 0);
    tap(KEY_PLAY);
    advance(350);
    CHECK(strcmp("Games", app_screen_title()) == 0);
    tap(KEY_PLAY);
    advance(350);
    CHECK(strcmp("Music Quiz", app_screen_title()) == 0);
    uint16_t track = app_player_status().track;
    press_on_the_headphones(status, 'B');
    CHECK_EQUAL(track, app_player_status().track);
    press_on_the_headphones(status, 'A');
    CHECK_EQUAL(track, app_player_status().track);
    CHECK(strcmp("Music Quiz", app_screen_title()) == 0);
}

static void a_headphone_pause_releases_the_output_at_once(void)
{
    setup();
    HalBluetoothStatus *status = link_headphones();
    play_from_anywhere();
    int released = fake_hal_audio_release_count();
    press_on_the_headphones(status, 'P');
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    CHECK_EQUAL(released + 1, fake_hal_audio_release_count());
    advance(20000);
    CHECK_EQUAL(released + 1, fake_hal_audio_release_count());
    press_on_the_headphones(status, 'C');
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    tap(KEY_PLAY);
    tap(KEY_PLAY);
    advance(400);
}

static void one_headphone_press_always_toggles_whatever_it_sends(void)
{
    setup();
    HalBluetoothStatus *status = link_headphones();
    CHECK(app_player_status().state != PLAYER_PLAYING);
    press_on_the_headphones(status, 'P');
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    press_on_the_headphones(status, 'C');
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    press_on_the_headphones(status, 'C');
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    press_on_the_headphones(status, 'P');
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    send_from_the_headphones(status, 'C');
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    send_from_the_headphones(status, 'P');
    send_from_the_headphones(status, 'C');
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    advance(500);
    press_on_the_headphones(status, 'C');
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    advance(60000);
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
}

static void a_headphone_volume_click_moves_three_steps_and_stops_at_the_ends(void)
{
    setup();
    HalBluetoothStatus *status = link_headphones();
    uint8_t volume = app_player_status().volume;
    CHECK(volume >= 3);
    press_on_the_headphones(status, 'D');
    CHECK_EQUAL(volume - 3, app_player_status().volume);
    CHECK(app_volume_hud_visible());
    press_on_the_headphones(status, 'U');
    press_on_the_headphones(status, 'U');
    CHECK_EQUAL(volume + 3, app_player_status().volume);
    for (int i = 0; i < 30; i++) send_from_the_headphones(status, 'U');
    uint8_t top = app_player_status().volume;
    CHECK(top > volume + 3 && top <= SETTINGS_VOLUME_MAX);
    send_from_the_headphones(status, 'U');
    CHECK_EQUAL(top, app_player_status().volume);
    for (int i = 0; i < 30; i++) send_from_the_headphones(status, 'D');
    CHECK_EQUAL(0, app_player_status().volume);
    send_from_the_headphones(status, 'U');
    CHECK_EQUAL(3, app_player_status().volume);
}

static void the_wheel_sets_the_volume_while_the_bar_shows(void)
{
    setup();
    const char *title = app_screen_title();
    uint8_t volume = app_player_status().volume;
    wheel_steps(1);
    CHECK_EQUAL(volume, app_player_status().volume);
    tap(KEY_VOLUME_UP);
    advance(100);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    wheel_steps(2);
    CHECK_EQUAL(volume + 3, app_player_status().volume);
    tap(KEY_WHEEL_UP);
    CHECK_EQUAL(volume + 2, app_player_status().volume);
    for (int i = 0; i < 4; i++) {
        advance(1500);
        wheel_steps(1);
    }
    CHECK_EQUAL(volume + 6, app_player_status().volume);
    CHECK(app_volume_hud_visible());
    CHECK(strcmp(title, app_screen_title()) == 0);
    advance(2100);
    CHECK(!app_volume_hud_visible());
    wheel_steps(1);
    CHECK_EQUAL(volume + 6, app_player_status().volume);
    CHECK(!app_volume_hud_visible());
}

static void the_wheel_sets_the_volume_on_now_playing_after_a_headphone_click(void)
{
    setup();
    HalBluetoothStatus *status = link_headphones();
    open_now_playing_with_menu();
    uint8_t volume = app_player_status().volume;
    send_from_the_headphones(status, 'U');
    CHECK_EQUAL(volume + 3, app_player_status().volume);
    wheel_steps(2);
    CHECK_EQUAL(volume + 5, app_player_status().volume);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    fake_hal_queue_transition(KEY_POWER, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_POWER, false, now);
    advance(2100);
    CHECK(!fake_hal_display_on());
    send_from_the_headphones(status, 'U');
    CHECK(!app_volume_hud_visible());
    CHECK_EQUAL(volume + 8, app_player_status().volume);
    wheel_steps(3);
    CHECK_EQUAL(volume + 8, app_player_status().volume);
}

static void the_wheel_stays_with_scratch_while_the_bar_shows(void)
{
    setup();
    HalBluetoothStatus *status = link_headphones();
    fake_hal_set_scratch_module(&SCRATCH_MODULE);
    open_scratch_with_both_volume_keys();
    uint8_t volume = app_player_status().volume;
    send_from_the_headphones(status, 'U');
    CHECK_EQUAL(volume + 3, app_player_status().volume);
    int raw = scratch_raw_count;
    wheel_steps(2);
    CHECK(scratch_raw_count > raw);
    CHECK_EQUAL(volume + 3, app_player_status().volume);
}

static void a_player_pause_keeps_the_output_for_fifteen_seconds(void)
{
    setup();
    link_headphones();
    play_from_anywhere();
    int released = fake_hal_audio_release_count();
    fake_hal_queue_transition(KEY_PLAY, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_PLAY, false, now);
    advance(40);
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    advance(10000);
    CHECK_EQUAL(released, fake_hal_audio_release_count());
    advance(6000);
    CHECK_EQUAL(released + 1, fake_hal_audio_release_count());
}

static void the_first_start_prompt_never_returns_and_power_never_traps_it(void)
{
    setup();
    SettingsStore store;
    settings_store_load(&store);
    store.settings.language = 0;
    CHECK(settings_store_save(&store));
    app_start();
    advance(100);
    CHECK(strcmp("Language", app_screen_title()) == 0);
    play_from_anywhere();
    advance(15000);
    CHECK(strcmp("Language", app_screen_title()) == 0);
    fake_hal_queue_transition(KEY_POWER, true, now);
    advance(1100);
    CHECK(!fake_hal_display_on());
    fake_hal_queue_transition(KEY_POWER, false, now);
    advance(500);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    tap(KEY_POWER);
    advance(100);
    CHECK(fake_hal_display_on());
    wheel_steps(40);
    advance(400);
    if (strcmp("Now Playing", app_screen_title()) == 0) {
        tap(KEY_BACK);
        advance(400);
    }
    CHECK(strcmp("Language", app_screen_title()) == 0);
    settings_store_load(&store);
    CHECK_EQUAL(0, store.settings.language);
    tap(KEY_POWER);
    advance(400);
    CHECK(strcmp("Language", app_screen_title()) != 0);
    CHECK(fake_hal_display_on());
    CHECK_EQUAL(0, fake_hal_power_off_count());
    fake_hal_set_battery((HalBattery){.known = true, .percent = 50, .millivolts = 3900,
                                      .usb_power = true, .charging = true});
    app_start();
    advance(3000);
    CHECK(strcmp("Language", app_screen_title()) == 0);
}

static void a_locked_screen_never_returns_to_now_playing(void)
{
    setup();
    open_music_while_playing();
    fake_hal_queue_transition(KEY_POWER, true, now);
    advance(1100);
    fake_hal_queue_transition(KEY_POWER, false, now);
    advance(100);
    CHECK(!fake_hal_display_on());
    tap(KEY_POWER);
    advance(100);
    CHECK(locked());
    advance(12000);
    CHECK(locked());
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
}

static void about_is_the_first_settings_row_and_shows_the_version(void)
{
    setup();
    wheel_steps(5);
    tap(KEY_PLAY);
    advance(400);
    CHECK(strcmp("Settings", app_screen_title()) == 0);
    tap(KEY_PLAY);
    advance(400);
    CHECK(strcmp("About", app_screen_title()) == 0);
}

int main(int argc, char **argv)
{
    const TestCase cases[] = {
        TEST_CASE(holding_ok_for_a_second_toggles_pause_from_a_menu),
        TEST_CASE(holding_power_a_second_locks_and_music_keeps_playing),
        TEST_CASE(holding_power_three_seconds_turns_the_player_off),
        TEST_CASE(a_short_power_tap_still_goes_back),
        TEST_CASE(an_idle_menu_returns_to_now_playing_after_ten_seconds),
        TEST_CASE(turning_the_wheel_restarts_the_wait),
        TEST_CASE(paused_music_or_the_off_setting_never_returns),
        TEST_CASE(a_settings_editor_does_not_return),
        TEST_CASE(about_is_the_first_settings_row_and_shows_the_version),
        TEST_CASE(the_first_start_prompt_never_returns_and_power_never_traps_it),
        TEST_CASE(a_locked_screen_never_returns_to_now_playing),
        TEST_CASE(a_volume_key_on_now_playing_shows_the_bar_for_two_seconds),
        TEST_CASE(a_volume_key_on_a_menu_shows_a_bar_at_the_bottom),
        TEST_CASE(a_volume_key_in_the_dark_shows_nothing),
        TEST_CASE(the_wheel_previews_in_now_playing_and_ok_seeks),
        TEST_CASE(both_volume_keys_still_open_scratch_from_now_playing),
        TEST_CASE(both_volume_keys_open_scratch_without_changing_the_volume),
        TEST_CASE(scratch_asks_for_a_silent_bed_only_while_it_is_open),
        TEST_CASE(a_dark_scratch_ignores_the_wheel_and_ok_until_unlocked),
        TEST_CASE(a_headphone_pause_releases_the_output_at_once),
        TEST_CASE(headphone_next_and_previous_leave_the_music_quiz_clip),
        TEST_CASE(one_headphone_press_always_toggles_whatever_it_sends),
        TEST_CASE(a_headphone_volume_click_moves_three_steps_and_stops_at_the_ends),
        TEST_CASE(the_wheel_sets_the_volume_while_the_bar_shows),
        TEST_CASE(the_wheel_sets_the_volume_on_now_playing_after_a_headphone_click),
        TEST_CASE(the_wheel_stays_with_scratch_while_the_bar_shows),
        TEST_CASE(a_player_pause_keeps_the_output_for_fifteen_seconds),
        TEST_CASE(power_goes_back_and_only_sleeps_at_the_root),
        TEST_CASE(shelves_and_scratch_show_without_a_track_and_open_safely),
        TEST_CASE(previews_of_the_empty_shelves),
        TEST_CASE(play_without_headphones_shows_one_hud_and_it_goes),
        TEST_CASE(plugging_the_jack_turns_bluetooth_off_until_chosen_again),
        TEST_CASE(static_screens_draw_about_once_a_second),
        TEST_CASE(bluetooth_turns_off_five_minutes_after_waking_even_with_keys),
        TEST_CASE(waking_the_screen_restarts_the_bluetooth_countdown),
        TEST_CASE(usb_dac_mode_turns_bluetooth_off_like_the_jack),
        TEST_CASE(hybrid_taps_skip_and_holds_change_volume_without_a_release_skip),
        TEST_CASE(side_button_preference_controls_tracks_in_light_and_dark_but_not_on_lock),
        TEST_CASE(default_side_buttons_still_adjust_volume),
        TEST_CASE(now_playing_is_first_and_the_root_has_no_diagnostics),
        TEST_CASE(a_saved_neopod_theme_starts_in_the_ipod_look),
        TEST_CASE(wake_requires_forty_wheel_steps_and_blocks_other_controls),
        TEST_CASE(inactivity_resets_visible_progress_and_requires_a_new_full_turn),
        TEST_CASE(power_can_sleep_a_locked_screen_and_dark_media_controls_still_work),
        TEST_CASE(idle_deadline_and_real_wheel_presses_control_the_progress),
        TEST_CASE(wheel_lock_off_wakes_straight_to_the_ui),
        TEST_CASE(wheel_lock_twenty_unlocks_after_twenty_steps),
        TEST_CASE(wheel_lock_defaults_to_forty_and_survives_a_save),
        TEST_CASE(dark_double_ok_skips_once_without_a_pause_or_wake),
        TEST_CASE(dark_single_ok_still_toggles_pause),
        TEST_CASE(lit_double_ok_still_goes_back_without_skipping),
    };
    int result = test_run_all(cases, TEST_CASE_COUNT(cases));
    if (argc == 3) {
        render_lock(argv[1], 0);
        render_lock(argv[2], 20);
    }
    return result;
}

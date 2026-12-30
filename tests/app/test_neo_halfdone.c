#include "app/app.h"
#include "app_internal.h"
#include "card_files.h"
#include "check.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "music_check.h"
#include "player.h"
#include "screens/now_playing_screen.h"
#include "screens/search_screen.h"
#include "settings_store.h"
#include <string.h>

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

static void hold(Key key)
{
    fake_hal_queue_transition(key, true, now);
    for (int step = 0; step < 12; step++) advance(100);
    fake_hal_queue_transition(key, false, now);
    advance(40);
}

static void wheel(int steps)
{
    for (int i = 0; i < steps; i++) {
        tap(KEY_WHEEL_DOWN);
        advance(60);
    }
}

static void ok(void)
{
    tap(KEY_PLAY);
    advance(400);
}

static bool title_is(const char *title)
{
    return strcmp(title, app_screen_title()) == 0;
}

static bool toast_is(const char *text)
{
    return app_toast_text() != NULL && strcmp(text, app_toast_text()) == 0;
}

static void start(SideButtons side_buttons)
{
    SettingsStore chosen;
    settings_store_load(&chosen);
    chosen.settings.language = 1;
    chosen.settings.side_buttons = side_buttons;
    (void)settings_store_save(&chosen);
    app_start();
    advance(400);
}

static void setup_with(SideButtons side_buttons)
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
    start(side_buttons);
    CHECK(app_player_status().has_track);
    CHECK_EQUAL(1, app_screen_depth());
}

static void setup(void)
{
    setup_with(SIDE_BUTTONS_VOLUME);
}

static void open_music_row(int row)
{
    wheel(1);
    ok();
    CHECK(title_is("Music"));
    wheel(row);
    ok();
}

static void holding_ok_on_a_song_queues_it_and_up_next_appears_in_music(void)
{
    setup();
    PlayerState state = app_player_status().state;
    open_music_row(6);
    CHECK(title_is("All Songs"));
    wheel(2);
    hold(KEY_PLAY);
    CHECK_EQUAL(state, app_player_status().state);
    CHECK(!title_is("All Songs"));
    ok();
    CHECK(title_is("All Songs"));
    CHECK(toast_is("Playing next"));
    uint32_t size = 0;
    CHECK(fake_hal_file_bytes(PLAYER_UP_NEXT_PATH, &size) != NULL && size > 0);
    tap(KEY_POWER);
    advance(400);
    CHECK(title_is("Music"));
    wheel(5);
    ok();
    CHECK(title_is("Up Next"));
    app_stop();
    start(SIDE_BUTTONS_VOLUME);
    CHECK_EQUAL(1, app_player_up_next_count());
}

static void holding_ok_outside_song_rows_still_pauses(void)
{
    setup();
    tap(KEY_PLAY);
    advance(400);
    CHECK(title_is("Now Playing"));
    tap(KEY_POWER);
    advance(800);
    PlayerState state = app_player_status().state;
    hold(KEY_PLAY);
    CHECK(state != app_player_status().state);
    open_music_row(1);
    CHECK(title_is("Artists"));
    state = app_player_status().state;
    hold(KEY_PLAY);
    CHECK(state != app_player_status().state);
    CHECK(title_is("Artists"));
}

static void holding_ok_in_an_empty_list_still_pauses(void)
{
    setup();
    open_music_row(8);
    CHECK(title_is("Favorites"));
    wheel(4);
    ok();
    CHECK(title_is("\xe2\x98\x85\xe2\x98\x85"));
    PlayerState state = app_player_status().state;
    hold(KEY_PLAY);
    CHECK(state != app_player_status().state);
}

static void a_double_ok_in_now_playing_shows_the_controls_without_a_pause(void)
{
    setup();
    ok();
    CHECK(title_is("Now Playing"));
    if (app_player_status().state != PLAYER_PLAYING) hold(KEY_PLAY);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    advance(NOW_PLAYING_CONTROLS_MS);
    CHECK(!app_now_playing_controls_shown());
    int depth = app_screen_depth();
    tap(KEY_PLAY);
    advance(80);
    tap(KEY_PLAY);
    advance(400);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    CHECK(title_is("Now Playing"));
    CHECK_EQUAL(depth, app_screen_depth());
    CHECK(app_now_playing_controls_shown());
    tap(KEY_PLAY);
    advance(80);
    tap(KEY_PLAY);
    advance(400);
    CHECK(!app_now_playing_controls_shown());
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    CHECK(title_is("Now Playing"));
    tap(KEY_PLAY);
    advance(400);
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    CHECK(app_now_playing_controls_shown());
}

static void fast_ok_taps_type_in_search_and_stay_there(void)
{
    setup();
    open_music_row(9);
    CHECK(title_is("Search"));
    tap(KEY_PLAY);
    advance(60);
    tap(KEY_PLAY);
    advance(400);
    CHECK(title_is("Search"));
    CHECK(strcmp("AA", search_screen_query()) == 0);
}

static void dark_volume_holds_skip_tracks_and_taps_change_volume(void)
{
    setup();
    tap(KEY_POWER);
    tap(KEY_PLAY);
    advance(400);
    CHECK(!fake_hal_display_on());
    uint8_t volume = app_player_status().volume;
    tap(KEY_VOLUME_UP);
    advance(100);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    hold(KEY_VOLUME_UP);
    CHECK_EQUAL(1, app_player_status().track);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    hold(KEY_VOLUME_DOWN);
    CHECK_EQUAL(0, app_player_status().track);
    CHECK(!fake_hal_display_on());
}

static void lit_volume_holds_still_ramp_the_volume(void)
{
    setup();
    uint8_t volume = app_player_status().volume;
    hold(KEY_VOLUME_UP);
    CHECK(app_player_status().volume > volume + 1);
    CHECK_EQUAL(0, app_player_status().track);
}

static void a_power_tap_right_after_reaching_home_keeps_the_screen_on(void)
{
    setup();
    open_music_row(1);
    tap(KEY_POWER);
    tap(KEY_POWER);
    CHECK_EQUAL(1, app_screen_depth());
    tap(KEY_POWER);
    CHECK(fake_hal_display_on());
    advance(700);
    tap(KEY_POWER);
    CHECK(!fake_hal_display_on());
}

static void shuffle_songs_plays_the_library_shuffled(void)
{
    setup();
    open_music_row(10);
    CHECK(title_is("Now Playing"));
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    CHECK_EQUAL(SHUFFLE_SONGS, app_player_status().shuffle);
}

static void favorites_shuffle_without_rated_songs_says_so(void)
{
    setup();
    open_music_row(8);
    CHECK(title_is("Favorites"));
    ShuffleMode shuffle = app_player_status().shuffle;
    ok();
    CHECK(title_is("Favorites"));
    CHECK(toast_is("Rate songs in Now Playing"));
    CHECK_EQUAL(shuffle, app_player_status().shuffle);
}

static void the_stopwatch_starts_on_the_first_ok_without_a_wait(void)
{
    setup();
    wheel(4);
    ok();
    CHECK(title_is("Extras"));
    wheel(2);
    ok();
    CHECK(title_is("Stopwatch"));
    tap(KEY_PLAY);
    CHECK(app_stopwatch_running());
    tap(KEY_PLAY);
    CHECK(!app_stopwatch_running());
    CHECK(title_is("Stopwatch"));
    tap(KEY_POWER);
    CHECK(title_is("Extras"));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(holding_ok_on_a_song_queues_it_and_up_next_appears_in_music),
        TEST_CASE(holding_ok_outside_song_rows_still_pauses),
        TEST_CASE(holding_ok_in_an_empty_list_still_pauses),
        TEST_CASE(a_double_ok_in_now_playing_shows_the_controls_without_a_pause),
        TEST_CASE(fast_ok_taps_type_in_search_and_stay_there),
        TEST_CASE(dark_volume_holds_skip_tracks_and_taps_change_volume),
        TEST_CASE(lit_volume_holds_still_ramp_the_volume),
        TEST_CASE(a_power_tap_right_after_reaching_home_keeps_the_screen_on),
        TEST_CASE(shuffle_songs_plays_the_library_shuffled),
        TEST_CASE(favorites_shuffle_without_rated_songs_says_so),
        TEST_CASE(the_stopwatch_starts_on_the_first_ok_without_a_wait),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

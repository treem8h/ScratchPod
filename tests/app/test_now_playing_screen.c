#include <string.h>
#include <stdio.h>

#include "check.h"
#include "screens/now_playing_screen.h"
#include "default_theme.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "ratings_store.h"

#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
static const uint32_t OK_GRACE_MS = NOW_PLAYING_OK_DELAY_MS;
#else
static const uint32_t OK_GRACE_MS = 0;
#endif

static NowPlayingCommand command(Key key, KeyGesture gesture)
{
    return now_playing_command_for((KeyEvent){.key = key, .gesture = gesture}, false);
}

static NowPlayingCommand scrub_command(Key key, KeyGesture gesture)
{
    return now_playing_command_for((KeyEvent){.key = key, .gesture = gesture}, true);
}

static void a_volume_tap_changes_the_volume(void)
{
    CHECK_EQUAL(NOW_PLAYING_VOLUME_UP, command(KEY_VOLUME_UP, KEY_GESTURE_PRESS));
    CHECK_EQUAL(NOW_PLAYING_VOLUME_DOWN, command(KEY_VOLUME_DOWN, KEY_GESTURE_PRESS));
}

static void holding_volume_up_skips_forward_and_volume_down_skips_back(void)
{
    CHECK_EQUAL(NOW_PLAYING_NEXT, command(KEY_VOLUME_UP, KEY_GESTURE_LONG_PRESS));
    CHECK_EQUAL(NOW_PLAYING_PREVIOUS, command(KEY_VOLUME_DOWN, KEY_GESTURE_LONG_PRESS));
    CHECK_EQUAL(NOW_PLAYING_NONE, command(KEY_VOLUME_UP, KEY_GESTURE_REPEAT));
    CHECK_EQUAL(NOW_PLAYING_NONE, command(KEY_VOLUME_DOWN, KEY_GESTURE_REPEAT));
}

static void play_toggles_pause_and_a_long_play_starts_seeking(void)
{
    CHECK_EQUAL(NOW_PLAYING_TOGGLE_PAUSE, command(KEY_PLAY, KEY_GESTURE_PRESS));
    CHECK_EQUAL(NOW_PLAYING_SCRUB_START, command(KEY_PLAY, KEY_GESTURE_LONG_PRESS));
}

static void while_seeking_volume_keys_move_the_target(void)
{
    CHECK_EQUAL(NOW_PLAYING_SCRUB_FORWARD, scrub_command(KEY_VOLUME_UP, KEY_GESTURE_PRESS));
    CHECK_EQUAL(NOW_PLAYING_SCRUB_FORWARD_FAST,
                scrub_command(KEY_VOLUME_UP, KEY_GESTURE_LONG_PRESS));
    CHECK_EQUAL(NOW_PLAYING_SCRUB_FORWARD_FAST, scrub_command(KEY_VOLUME_UP, KEY_GESTURE_REPEAT));
    CHECK_EQUAL(NOW_PLAYING_SCRUB_BACK, scrub_command(KEY_VOLUME_DOWN, KEY_GESTURE_PRESS));
    CHECK_EQUAL(NOW_PLAYING_SCRUB_BACK_FAST,
                scrub_command(KEY_VOLUME_DOWN, KEY_GESTURE_LONG_PRESS));
    CHECK_EQUAL(NOW_PLAYING_SCRUB_BACK_FAST, scrub_command(KEY_VOLUME_DOWN, KEY_GESTURE_REPEAT));
}

static void while_seeking_play_commits_and_back_cancels(void)
{
    CHECK_EQUAL(NOW_PLAYING_SCRUB_COMMIT, scrub_command(KEY_PLAY, KEY_GESTURE_PRESS));
    CHECK_EQUAL(NOW_PLAYING_SCRUB_CANCEL, scrub_command(KEY_BACK, KEY_GESTURE_PRESS));
    CHECK_EQUAL(NOW_PLAYING_HOME, scrub_command(KEY_BACK, KEY_GESTURE_LONG_PRESS));
    CHECK_EQUAL(NOW_PLAYING_NONE, scrub_command(KEY_MENU, KEY_GESTURE_PRESS));
}

static void the_seek_target_stays_inside_the_track(void)
{
    CHECK_EQUAL(65000, now_playing_scrub_target(60000, 200000, NOW_PLAYING_SCRUB_STEP_MS));
    CHECK_EQUAL(0, now_playing_scrub_target(3000, 200000, -NOW_PLAYING_SCRUB_STEP_MS));
    CHECK_EQUAL(200000, now_playing_scrub_target(198000, 200000, NOW_PLAYING_SCRUB_FAST_STEP_MS));
}

static void menu_opens_up_next(void)
{
    CHECK_EQUAL(NOW_PLAYING_UP_NEXT, command(KEY_MENU, KEY_GESTURE_PRESS));
    CHECK_EQUAL(NOW_PLAYING_NONE, command(KEY_MENU, KEY_GESTURE_LONG_PRESS));
}

static void back_leaves_and_a_long_back_goes_home(void)
{
    CHECK_EQUAL(NOW_PLAYING_LEAVE, command(KEY_BACK, KEY_GESTURE_PRESS));
    CHECK_EQUAL(NOW_PLAYING_HOME, command(KEY_BACK, KEY_GESTURE_LONG_PRESS));
}

static void power_is_left_to_the_system(void)
{
    CHECK_EQUAL(NOW_PLAYING_NONE, command(KEY_POWER, KEY_GESTURE_PRESS));
    CHECK_EQUAL(NOW_PLAYING_NONE, command(KEY_POWER, KEY_GESTURE_LONG_PRESS));
}

static void volume_changes_show_the_volume_bar(void)
{
    CHECK_EQUAL(NOW_PLAYING_FEEDBACK_VOLUME,
                now_playing_feedback_for(NOW_PLAYING_VOLUME_UP, PLAYER_PLAYING));
    CHECK_EQUAL(NOW_PLAYING_FEEDBACK_VOLUME,
                now_playing_feedback_for(NOW_PLAYING_VOLUME_DOWN, PLAYER_PAUSED));
}

static void skips_and_pauses_show_a_badge_for_the_new_state(void)
{
    CHECK_EQUAL(NOW_PLAYING_FEEDBACK_NEXT,
                now_playing_feedback_for(NOW_PLAYING_NEXT, PLAYER_PLAYING));
    CHECK_EQUAL(NOW_PLAYING_FEEDBACK_PREVIOUS,
                now_playing_feedback_for(NOW_PLAYING_PREVIOUS, PLAYER_PLAYING));
    CHECK_EQUAL(NOW_PLAYING_FEEDBACK_PAUSE,
                now_playing_feedback_for(NOW_PLAYING_TOGGLE_PAUSE, PLAYER_PAUSED));
    CHECK_EQUAL(NOW_PLAYING_FEEDBACK_PLAY,
                now_playing_feedback_for(NOW_PLAYING_TOGGLE_PAUSE, PLAYER_PLAYING));
    CHECK_EQUAL(NOW_PLAYING_FEEDBACK_NONE,
                now_playing_feedback_for(NOW_PLAYING_LEAVE, PLAYER_PLAYING));
    CHECK_EQUAL(NOW_PLAYING_FEEDBACK_NONE,
                now_playing_feedback_for(NOW_PLAYING_SCRUB_START, PLAYER_PLAYING));
}

static void the_volume_bar_stays_longer_than_a_badge(void)
{
    CHECK(now_playing_feedback_visible(NOW_PLAYING_FEEDBACK_VOLUME, 1000, 2999));
    CHECK(!now_playing_feedback_visible(NOW_PLAYING_FEEDBACK_VOLUME, 1000, 3000));
    CHECK(now_playing_feedback_visible(NOW_PLAYING_FEEDBACK_NEXT, 1000, 1699));
    CHECK(!now_playing_feedback_visible(NOW_PLAYING_FEEDBACK_NEXT, 1000, 1700));
    CHECK(!now_playing_feedback_visible(NOW_PLAYING_FEEDBACK_NONE, 1000, 1000));
}

static void the_volume_bar_fills_in_proportion_to_the_level(void)
{
    CHECK_EQUAL(0, now_playing_volume_width(0, 100));
    CHECK_EQUAL(50, now_playing_volume_width(25, 100));
    CHECK_EQUAL(100, now_playing_volume_width(50, 100));
    CHECK_EQUAL(100, now_playing_volume_width(80, 100));
}

static void progress_fills_in_proportion_to_the_position(void)
{
    CHECK_EQUAL(0, now_playing_progress_width(0, 200000, 300));
    CHECK_EQUAL(150, now_playing_progress_width(100000, 200000, 300));
    CHECK_EQUAL(300, now_playing_progress_width(200000, 200000, 300));
}

static void progress_stays_inside_the_bar(void)
{
    CHECK_EQUAL(300, now_playing_progress_width(250000, 200000, 300));
    CHECK_EQUAL(0, now_playing_progress_width(5000, 0, 300));
}

static FixtureLibrary fixture;
static Player player;
static Theme portrait;
static NowPlayingScreen playing_screen;
static Screen *screen;

static void open_now_playing(void)
{
    fake_hal_reset();
    const Library *library = fixture_library_open(&fixture);
    player_init(&player, library);
    BrowseQuery album = {.kind = BROWSE_ALBUM_TRACKS, .group = LIBRARY_ARTISTS,
                         .subject = 0, .artist = LIBRARY_NONE};
    CHECK(player_play_list(&player, album, 0, 7));
    fake_hal_audio_set_position(10000);
    portrait = DEFAULT_THEME;
    portrait.metrics.screen_width = 240;
    portrait.metrics.screen_height = 320;
    screen = now_playing_screen_init(&playing_screen, (NowPlayingConfig){
        .player = &player, .library = library, .theme = &portrait});
    screen->enter(screen->context, 0);
}

static void select_rating_page(void)
{
    open_now_playing();
    screen->handle_key(screen->context, (KeyEvent){KEY_MENU, KEY_GESTURE_LONG_PRESS}, 10);
    CHECK(playing_screen.controls_active);
    for (int i = 0; i < 3; i++) {
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 10);
    }
    CHECK_EQUAL(4, playing_screen.selected_button);
}

static void one_ok_pauses_and_opens_the_controls_on_play_pause(void)
{
    open_now_playing();
    KeyEvent ok = {KEY_PLAY, KEY_GESTURE_PRESS};
    screen->handle_key(screen->context, ok, 20);
    CHECK(playing_screen.controls_active);
    CHECK_EQUAL(1, playing_screen.selected_button);
    CHECK_EQUAL(PLAYER_PAUSED, player_status(&player).state);
    screen->handle_key(screen->context, ok, 30);
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 40);
    CHECK(!playing_screen.scrubbing);
    CHECK_EQUAL(2, playing_screen.selected_button);
    screen->handle_key(screen->context, ok, 50);
    CHECK_EQUAL(1, player_status(&player).track);
    screen->update(screen->context, 50 + NOW_PLAYING_CONTROLS_MS);
    CHECK(!playing_screen.controls_active);
}

static void the_wheel_previews_and_a_rest_cancels_without_seeking(void)
{
    open_now_playing();
    for (uint32_t i = 0; i < 3; i++) {
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 20 + 100 * i);
    }
    CHECK(playing_screen.scrubbing);
    CHECK(!playing_screen.controls_active);
    CHECK_EQUAL(25000u, playing_screen.scrub_position_ms);
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 320);
    CHECK_EQUAL(20000u, playing_screen.scrub_position_ms);
    screen->update(screen->context, 320 + NOW_PLAYING_SCRUB_IDLE_MS + OK_GRACE_MS - 1);
    CHECK(playing_screen.scrubbing);
    CHECK_EQUAL(0, fake_hal_audio_seek_count());
    screen->update(screen->context, 320 + NOW_PLAYING_SCRUB_IDLE_MS + OK_GRACE_MS);
    CHECK(!playing_screen.scrubbing);
    CHECK_EQUAL(0, fake_hal_audio_seek_count());
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
}

static void a_fast_wheel_seeks_in_bigger_steps(void)
{
    open_now_playing();
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 20);
    CHECK_EQUAL(NOW_PLAYING_SCRUB_STEP_MS + 10000u, playing_screen.scrub_position_ms);
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 40);
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 60);
    CHECK_EQUAL(NOW_PLAYING_SCRUB_STEP_MS + 2u * NOW_PLAYING_SCRUB_FAST_STEP_MS + 10000u,
                playing_screen.scrub_position_ms);
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 300);
    CHECK_EQUAL(2u * NOW_PLAYING_SCRUB_FAST_STEP_MS + 10000u, playing_screen.scrub_position_ms);
}

static void ok_delivered_after_the_double_tap_wait_still_jumps(void)
{
    open_now_playing();
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 20);
    screen->update(screen->context, 20 + NOW_PLAYING_SCRUB_IDLE_MS + OK_GRACE_MS - 1);
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS},
                       20 + NOW_PLAYING_SCRUB_IDLE_MS + OK_GRACE_MS - 1);
    CHECK_EQUAL(1, fake_hal_audio_seek_count());
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
}

static void ok_confirms_a_wheel_preview_without_pausing(void)
{
    open_now_playing();
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 20);
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 1000);
    CHECK(!playing_screen.scrubbing);
    CHECK(!playing_screen.controls_active);
    CHECK_EQUAL(1, fake_hal_audio_seek_count());
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
}

static void back_closes_the_controls_row_and_stays(void)
{
    open_now_playing();
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 20);
    CHECK(playing_screen.controls_active);
    ScreenAction action =
        screen->handle_key(screen->context, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 30);
    CHECK_EQUAL(SCREEN_ACTION_NONE, action.type);
    CHECK(!playing_screen.controls_active);
}

static void back_cancels_a_wheel_scrub_and_ok_jumps_at_once(void)
{
    open_now_playing();
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 20);
    screen->handle_key(screen->context, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 30);
    CHECK(!playing_screen.scrubbing);
    screen->update(screen->context, 5000);
    CHECK_EQUAL(0, fake_hal_audio_seek_count());
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 5010);
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 5020);
    CHECK(!playing_screen.scrubbing);
    CHECK_EQUAL(1, fake_hal_audio_seek_count());
    CHECK_EQUAL(5000u, fake_hal_audio_last_seek());
}

static Color ipod_pixel(int x, int y)
{
    static Color pixels[240 * 320];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    screen->draw(screen->context, &canvas);
    return canvas_pixel_at(&canvas, x, y);
}

static void the_volume_row_replaces_the_progress_for_two_seconds(void)
{
    open_now_playing();
    screen->update(screen->context, 1000);
    CHECK_EQUAL(COLOR_RGB(255, 255, 255), ipod_pixel(30, 279));
    now_playing_show_volume(&playing_screen, 1000);
    CHECK(ipod_pixel(30, 279) != COLOR_RGB(255, 255, 255));
    CHECK(ipod_pixel(12, 287) != COLOR_RGB(255, 255, 255));
    screen->update(screen->context, 1000 + NOW_PLAYING_VOLUME_FEEDBACK_MS - 1);
    CHECK(ipod_pixel(30, 279) != COLOR_RGB(255, 255, 255));
    screen->update(screen->context, 1000 + NOW_PLAYING_VOLUME_FEEDBACK_MS);
    CHECK_EQUAL(COLOR_RGB(255, 255, 255), ipod_pixel(30, 279));
}

static void showing_the_volume_ends_a_scrub_without_seeking(void)
{
    open_now_playing();
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 20);
    now_playing_show_volume(&playing_screen, 30);
    CHECK(!playing_screen.scrubbing);
    screen->update(screen->context, 5000);
    CHECK_EQUAL(0, fake_hal_audio_seek_count());
}

static void wheel_selects_seek_and_ok_commits_only_the_preview(void)
{
    open_now_playing();
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 20);
    CHECK(playing_screen.scrubbing);
    CHECK_EQUAL(15000u, playing_screen.scrub_position_ms);
    CHECK_EQUAL(0, fake_hal_audio_seek_count());
    CHECK_EQUAL(10000u, player_status(&player).position_ms);
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 40);
    CHECK(!playing_screen.scrubbing);
    CHECK_EQUAL(1, fake_hal_audio_seek_count());
    CHECK_EQUAL(15000u, fake_hal_audio_last_seek());
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
}

static void seek_can_be_cancelled_and_clamps_at_both_ends(void)
{
    open_now_playing();
    player_toggle_pause(&player);
    for (int i = 0; i < 4; i++)
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 30);
    CHECK_EQUAL(0u, playing_screen.scrub_position_ms);
    screen->handle_key(screen->context, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 40);
    CHECK(!playing_screen.scrubbing);
    CHECK_EQUAL(0, fake_hal_audio_seek_count());
    for (int i = 0; i < 1000; i++)
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_REPEAT}, 60);
    CHECK_EQUAL(playing_screen.status.duration_ms, playing_screen.scrub_position_ms);
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 70);
    CHECK_EQUAL(PLAYER_PAUSED, player_status(&player).state);
}

static void the_controls_row_wraps_and_has_no_seek_page(void)
{
    select_rating_page();
    for (int page = 5; page <= 7; page++) {
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 20);
        CHECK_EQUAL(page % 6, playing_screen.selected_button);
    }
    for (int page = 0; page < 3; page++) {
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 30);
    }
    CHECK_EQUAL(4, playing_screen.selected_button);
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 40);
    CHECK(playing_screen.rating_mode);
    CHECK(!playing_screen.scrubbing);
}

static void next_is_followed_by_mode_then_seek_and_four_modes_cycle(void)
{
    select_rating_page();
    KeyEvent next = {KEY_WHEEL_DOWN, KEY_GESTURE_PRESS};
    KeyEvent previous = {KEY_WHEEL_UP, KEY_GESTURE_PRESS};
    KeyEvent ok = {KEY_PLAY, KEY_GESTURE_PRESS};
    screen->handle_key(screen->context, previous, 20);
    CHECK_EQUAL(3, playing_screen.selected_button);
    screen->handle_key(screen->context, previous, 21);
    CHECK_EQUAL(2, playing_screen.selected_button);
    screen->handle_key(screen->context, next, 24);
    CHECK_EQUAL(3, playing_screen.selected_button);
    for (int cycle = 0; cycle < 2; cycle++) {
        screen->handle_key(screen->context, ok, 30);
        CHECK_EQUAL(SHUFFLE_SONGS, player_status(&player).shuffle);
        CHECK_EQUAL(REPEAT_OFF, player_status(&player).repeat);
        screen->handle_key(screen->context, ok, 40);
        CHECK_EQUAL(SHUFFLE_OFF, player_status(&player).shuffle);
        CHECK_EQUAL(REPEAT_ALL, player_status(&player).repeat);
        screen->handle_key(screen->context, ok, 45);
        CHECK_EQUAL(SHUFFLE_OFF, player_status(&player).shuffle);
        CHECK_EQUAL(REPEAT_ONE, player_status(&player).repeat);
        screen->handle_key(screen->context, ok, 50);
        CHECK_EQUAL(SHUFFLE_OFF, player_status(&player).shuffle);
        CHECK_EQUAL(REPEAT_OFF, player_status(&player).repeat);
    }
    CHECK(!playing_screen.scrubbing);
    CHECK(!playing_screen.volume_mode);
    CHECK_EQUAL(0, fake_hal_audio_seek_count());
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
    screen->handle_key(screen->context, next, 60);
    CHECK_EQUAL(4, playing_screen.selected_button);
    player_set_shuffle(&player, SHUFFLE_ALBUMS, 123);
    player_set_repeat(&player, REPEAT_ONE);
    screen->update(screen->context, 70);
    CHECK_EQUAL(SHUFFLE_ALBUMS, playing_screen.status.shuffle);
    CHECK_EQUAL(REPEAT_ONE, playing_screen.status.repeat);
}

static void controls_remain_visible_for_three_seconds_after_movement(void)
{
    select_rating_page();
    screen->update(screen->context, 3009);
    CHECK(playing_screen.controls_active);
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 3009);
    screen->update(screen->context, 6008);
    CHECK(playing_screen.controls_active);
    screen->update(screen->context, 6009);
    CHECK(!playing_screen.controls_active);
}

static void render_preview(const char *path, int mode)
{
    select_rating_page();
    if (mode == 1) {
        screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 20);
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 30);
    }
    if (mode >= 2) {
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 20);
        screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 30);
        if (mode >= 3)
            screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 40);
        if (mode == 4)
            screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 50);
    }
    static Color pixels[240 * 320];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    screen->draw(screen->context, &canvas);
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

static void the_ipod_theme_keeps_seek_controls(void)
{
    open_now_playing();
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 30);
    CHECK(playing_screen.scrubbing);
    CHECK_EQUAL(15000u, playing_screen.scrub_position_ms);
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 40);
    CHECK(!playing_screen.scrubbing);
    CHECK_EQUAL(1, fake_hal_audio_seek_count());
}

static void the_ipod_face_is_white_with_a_glossy_bar_beside_the_times(void)
{
    select_rating_page();
    screen->update(screen->context, 10000);
    static Color pixels[240 * 320];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    screen->draw(screen->context, &canvas);
    CHECK_EQUAL(COLOR_RGB(255, 255, 255), canvas_pixel_at(&canvas, 4, 120));
    CHECK_EQUAL(COLOR_RGB(237, 237, 237), canvas_pixel_at(&canvas, 150, 279));
    CHECK_EQUAL(COLOR_RGB(255, 255, 255), canvas_pixel_at(&canvas, 150, 276));
}

static void rate_with_the_wheel(int steps, uint32_t at_ms)
{
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, at_ms);
    CHECK(playing_screen.rating_mode);
    for (int step = 0; step < (steps < 0 ? -steps : steps); step++) {
        Key key = steps < 0 ? KEY_WHEEL_UP : KEY_WHEEL_DOWN;
        screen->handle_key(screen->context, (KeyEvent){key, KEY_GESTURE_PRESS}, at_ms + 1);
    }
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, at_ms + 2);
    CHECK(!playing_screen.rating_mode);
}

static void a_rating_reaches_favorites_and_the_playing_star_list(void)
{
    select_rating_page();
    fake_hal_add_file("/.echo/ratings.bin", NULL, RATINGS_FILE_BYTES);
    const Library *library = fixture_library_open(&fixture);
    CHECK_EQUAL(0, browse_count(library, browse_rated_query(0)));
    rate_with_the_wheel(4, 30);
    CHECK_EQUAL(1, browse_count(library, browse_rated_query(4)));
    CHECK_EQUAL(1, browse_count(library, browse_rated_query(0)));
    uint16_t track = player_status(&player).track;
    CHECK(player_play_list(&player, browse_rated_query(4), 0, 7));
    CHECK_EQUAL(track, player_status(&player).track);
    screen->update(screen->context, 40);
    rate_with_the_wheel(-2, 50);
    CHECK_EQUAL(0, browse_count(library, browse_rated_query(4)));
    CHECK_EQUAL(1, browse_count(library, browse_rated_query(2)));
    CHECK_EQUAL(BROWSE_RATED_TRACKS, player.queue.plan.source.kind);
    CHECK_EQUAL(1, player.queue.count);
    CHECK_EQUAL(track, player_status(&player).track);
}

static void a_full_ratings_file_says_so_and_keeps_the_old_stars(void)
{
    static uint32_t full[RATINGS_SLOTS];
    static Toast toast;
    for (uint32_t slot = 0; slot < RATINGS_SLOTS; slot++) {
        full[slot] = ((slot + 1u) << 8) | 3u;
    }
    select_rating_page();
    toast = (Toast){0};
    playing_screen.config.toast = &toast;
    fake_hal_add_file("/.echo/ratings.bin", (const uint8_t *)full, sizeof full);
    rate_with_the_wheel(4, 30);
    CHECK(toast.visible);
    CHECK(strcmp("Favorites is full (1024 songs)", toast.text) == 0);
    CHECK_EQUAL(0, playing_screen.rating);
}

static void ok_on_the_rating_page_sets_stars_saved_by_track_path(void)
{
    select_rating_page();
    fake_hal_add_file("/.echo/ratings.bin", NULL, RATINGS_FILE_BYTES);
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 30);
    CHECK(playing_screen.rating_mode);
    uint8_t volume = player_status(&player).volume;
    screen->handle_key(screen->context, (KeyEvent){KEY_VOLUME_DOWN, KEY_GESTURE_PRESS}, 35);
    CHECK_EQUAL(volume - 1, player_status(&player).volume);
    CHECK(playing_screen.rating_mode);
    for (int i = 0; i < 7; i++) {
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 40);
    }
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 50);
    CHECK_EQUAL(4, playing_screen.rating);
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 60);
    CHECK(!playing_screen.rating_mode);
    CHECK_EQUAL(4, playing_screen.rating);
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
    uint32_t key = ratings_track_key(fixture_library_open(&fixture), player_status(&player).track);
    CHECK_EQUAL(4, ratings_store_get(key));
    CHECK_EQUAL(0, ratings_store_get(key ^ 0x100u));
    CHECK(ratings_store_set(key ^ 0x100u, 2));
    CHECK(ratings_store_set(key, 0));
    CHECK_EQUAL(0, ratings_store_get(key));
    CHECK_EQUAL(2, ratings_store_get(key ^ 0x100u));
}

int main(int argc, char **argv)
{
    static const TestCase cases[] = {
        TEST_CASE(the_ipod_theme_keeps_seek_controls),
        TEST_CASE(ok_on_the_rating_page_sets_stars_saved_by_track_path),
        TEST_CASE(a_rating_reaches_favorites_and_the_playing_star_list),
        TEST_CASE(a_full_ratings_file_says_so_and_keeps_the_old_stars),
        TEST_CASE(one_ok_pauses_and_opens_the_controls_on_play_pause),
        TEST_CASE(the_wheel_previews_and_a_rest_cancels_without_seeking),
        TEST_CASE(a_fast_wheel_seeks_in_bigger_steps),
        TEST_CASE(ok_confirms_a_wheel_preview_without_pausing),
        TEST_CASE(ok_delivered_after_the_double_tap_wait_still_jumps),
        TEST_CASE(back_closes_the_controls_row_and_stays),
        TEST_CASE(back_cancels_a_wheel_scrub_and_ok_jumps_at_once),
        TEST_CASE(the_volume_row_replaces_the_progress_for_two_seconds),
        TEST_CASE(showing_the_volume_ends_a_scrub_without_seeking),
        TEST_CASE(the_ipod_face_is_white_with_a_glossy_bar_beside_the_times),
        TEST_CASE(controls_remain_visible_for_three_seconds_after_movement),
        TEST_CASE(next_is_followed_by_mode_then_seek_and_four_modes_cycle),
        TEST_CASE(wheel_selects_seek_and_ok_commits_only_the_preview),
        TEST_CASE(seek_can_be_cancelled_and_clamps_at_both_ends),
        TEST_CASE(the_controls_row_wraps_and_has_no_seek_page),
        TEST_CASE(a_volume_tap_changes_the_volume),
        TEST_CASE(holding_volume_up_skips_forward_and_volume_down_skips_back),
        TEST_CASE(play_toggles_pause_and_a_long_play_starts_seeking),
        TEST_CASE(while_seeking_volume_keys_move_the_target),
        TEST_CASE(while_seeking_play_commits_and_back_cancels),
        TEST_CASE(the_seek_target_stays_inside_the_track),
        TEST_CASE(menu_opens_up_next),
        TEST_CASE(back_leaves_and_a_long_back_goes_home),
        TEST_CASE(power_is_left_to_the_system),
        TEST_CASE(volume_changes_show_the_volume_bar),
        TEST_CASE(skips_and_pauses_show_a_badge_for_the_new_state),
        TEST_CASE(the_volume_bar_stays_longer_than_a_badge),
        TEST_CASE(the_volume_bar_fills_in_proportion_to_the_level),
        TEST_CASE(progress_fills_in_proportion_to_the_position),
        TEST_CASE(progress_stays_inside_the_bar),
    };
    int result = test_run_all(cases, TEST_CASE_COUNT(cases));
    if (argc == 3 || argc == 5 || argc == 6) {
        render_preview(argv[1], 0);
        render_preview(argv[2], 1);
        if (argc >= 5) {
            render_preview(argv[3], 2);
            render_preview(argv[4], 3);
            if (argc == 6) render_preview(argv[5], 4);
        }
    }
    return result;
}

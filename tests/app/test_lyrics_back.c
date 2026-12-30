#include <stdio.h>
#include <string.h>

#include "app/app.h"
#include "app_internal.h"
#include "card_files.h"
#include "check.h"
#include "default_theme.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "music_check.h"
#include "settings_store.h"

enum {
    LYRIC_TEXT_PIXELS = 1500
};

static uint32_t now;
static FixtureLibrary fixture;
static char song_path[PLAYER_PATH_CAPACITY];
static uint8_t song[16384];
static char lyrics[12000];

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

static uint32_t put32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
    at[2] = (uint8_t)(value >> 16);
    at[3] = (uint8_t)(value >> 24);
    return 4;
}

static uint32_t song_with_lyrics(int lines)
{
    int length = snprintf(lyrics, sizeof lyrics, "LYRICS=");
    for (int line = 0; line < lines; line++) {
        length += snprintf(lyrics + length, sizeof lyrics - (size_t)length,
                           "[%02d:%02d.00]Line %d of a song that keeps going round\n", line * 2 / 60, line * 2 % 60,
                           line);
    }
    uint32_t at = 8;
    memcpy(song, "fLaC", 4);
    at += put32(song + at, 6);
    memcpy(song + at, "vendor", 6);
    at += 6;
    at += put32(song + at, 1);
    at += put32(song + at, (uint32_t)length);
    memcpy(song + at, lyrics, (size_t)length);
    at += (uint32_t)length;
    song[4] = 0x84;
    song[5] = (uint8_t)((at - 8) >> 16);
    song[6] = (uint8_t)((at - 8) >> 8);
    song[7] = (uint8_t)(at - 8);
    return at + 16;
}

static void setup(int lines, bool playing)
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
    Player saved;
    player_init(&saved, fixture_library_open(&fixture));
    CHECK(player_play_list(&saved, browse_root_query(BROWSE_ALL_SONGS), 0, 1));
    CHECK(player_track_path(&saved, player_status(&saved).track, song_path, sizeof song_path));
    fake_hal_add_file(song_path, song, song_with_lyrics(lines));
    CHECK(player_save(&saved));
    SettingsStore chosen;
    settings_store_load(&chosen);
    chosen.settings.language = 1;
    (void)settings_store_save(&chosen);
    app_start();
    advance(400);
    tap(KEY_MENU);
    advance(400);
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    tap(KEY_PLAY);
    advance(400);
    for (int i = 0; i < 4; i++) {
        tap(KEY_WHEEL_DOWN);
    }
    if ((app_player_status().state == PLAYER_PLAYING) != playing) {
        fake_hal_queue_transition(KEY_PLAY, true, now);
        advance(1100);
        fake_hal_queue_transition(KEY_PLAY, false, now);
        advance(40);
    }
    tap(KEY_PLAY);
    advance(400);
    CHECK(strcmp("Lyrics", app_screen_title()) == 0);
    CHECK_EQUAL(playing, app_player_status().state == PLAYER_PLAYING);
}

static int lyric_pixels(void)
{
    int dark = 0;
    for (int y = 80; y < 300; y++) {
        for (int x = 0; x < 240; x++) {
            dark += fake_hal_pixel(x, y) != 0xFFFF;
        }
    }
    return dark;
}

static void back_and_check(void)
{
    int depth = app_screen_depth();
    long pixels = fake_hal_pixels_written();
    tap(KEY_POWER);
    for (int frame = 0; frame < 40; frame++) {
        advance(16);
    }
    CHECK_EQUAL(depth - 1, app_screen_depth());
    CHECK(strcmp("Now Playing", app_screen_title()) == 0);
    CHECK(fake_hal_pixels_written() > pixels);
    CHECK(fake_hal_display_on());
}

static void reopen_and_check(void)
{
    advance(3500);
    tap(KEY_PLAY);
    advance(400);
    for (int i = 0; i < 4; i++) {
        tap(KEY_WHEEL_DOWN);
    }
    tap(KEY_PLAY);
    advance(400);
    CHECK(strcmp("Lyrics", app_screen_title()) == 0);
    advance(100);
    CHECK(lyric_pixels() > LYRIC_TEXT_PIXELS);
}

static void back_from_lyrics_never_hangs(void)
{
    const int sizes[] = {3, 180};
    for (int size = 0; size < 2; size++) {
        for (int playing = 0; playing < 2; playing++) {
            for (int how = 0; how < 3; how++) {
                setup(sizes[size], playing != 0);
                advance(100);
                CHECK(lyric_pixels() > LYRIC_TEXT_PIXELS);
                if (how == 1) {
                    tap(KEY_WHEEL_DOWN);
                    tap(KEY_WHEEL_DOWN);
                }
                if (how == 2) {
                    fake_hal_audio_set_position(app_player_status().position_ms + 2000);
                    fake_hal_set_milliseconds(now);
                }
                back_and_check();
                reopen_and_check();
            }
        }
    }
}

static long pixels_over(int frames)
{
    long before = fake_hal_pixels_written();
    for (int frame = 0; frame < frames; frame++) {
        advance(33);
    }
    return fake_hal_pixels_written() - before;
}

static void lyrics_scroll_in_steps_and_rest_between_lines(void)
{
    setup(180, true);
    fake_hal_audio_set_position(40000);
    (void)pixels_over(10);
    CHECK_EQUAL(0, pixels_over(20));
    fake_hal_audio_set_position(42000);
    CHECK(pixels_over(1) > 0);
    CHECK_EQUAL(0, pixels_over(20));
    tap(KEY_WHEEL_DOWN);
    (void)pixels_over(10);
    CHECK_EQUAL(0, pixels_over(20));
}

int main(void)
{
    const TestCase cases[] = {
        TEST_CASE(back_from_lyrics_never_hangs),
        TEST_CASE(lyrics_scroll_in_steps_and_rest_between_lines),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

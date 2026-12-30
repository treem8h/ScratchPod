#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "default_theme.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "screens/lyrics_screen.h"
#include "screens/quiz_screen.h"
#include "screens/search_screen.h"

static FixtureLibrary fixture;
static Player player;
static BrowsePool pool;
static Screen now_playing_stub;

static void search_matches_word_starts_ignoring_case_and_accents(void)
{
    CHECK(search_matches("BEA", "The Beatles"));
    CHECK(search_matches("BJO", "Bj\xC3\xB6rk"));
    CHECK(search_matches("BLACK", "Back in Black"));
    CHECK(search_matches("BACK IN", "Back in Black"));
    CHECK(search_matches("SOME", "The Best of (Something)"));
    CHECK(!search_matches("EATLES", "The Beatles"));
    CHECK(!search_matches("BEATLESS", "The Beatles"));
}

static void typing_finds_artists_albums_and_songs_and_ok_plays_a_song(void)
{
    fake_hal_reset();
    const Library *library = fixture_library_open(&fixture);
    player_init(&player, library);
    browse_pool_init(&pool, (BrowsePoolConfig){.library = library, .theme = &DEFAULT_THEME, .player = &player});
    void *search = search_screen_init((SearchConfig){.library = library, .browse = &pool, .player = &player,
                                                     .now_playing = &now_playing_stub, .theme = &DEFAULT_THEME});
    Screen *screen = search_screen_open(search).target;
    CHECK(screen != NULL);
    KeyEvent ok = {KEY_PLAY, KEY_GESTURE_PRESS};
    KeyEvent down = {KEY_WHEEL_DOWN, KEY_GESTURE_PRESS};
    KeyEvent up = {KEY_WHEEL_UP, KEY_GESTURE_PRESS};
    const int moves[] = {7, -3, 7, 27};
    for (int step = 0; step < 4; step++) {
        for (int i = 0; i < (moves[step] < 0 ? -moves[step] : moves[step]); i++) {
            screen->handle_key(screen->context, moves[step] < 0 ? up : down, 10);
        }
        screen->handle_key(screen->context, ok, 10);
        if (step == 2) {
            for (int i = 0; i < 20; i++) {
                screen->update(screen->context, 20);
            }
        }
    }
    ScreenAction action = screen->handle_key(screen->context, ok, 40);
    CHECK(action.type == SCREEN_ACTION_PUSH);
    CHECK(action.target == &now_playing_stub);
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
    CHECK(screen->handle_key(screen->context, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 50).type ==
          SCREEN_ACTION_NONE);
    CHECK(screen->handle_key(screen->context, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 60).type ==
          SCREEN_ACTION_POP);
}

static void lrc_lines_drop_tags_and_keep_their_times(void)
{
    char text[] = "[ar:Someone]\r\n[00:01.50]First line\r\n[00:12.00][01:00.00]Second\n\nPlain\r[bad";
    LyricsLine lines[8];
    bool synced = false;
    uint16_t count = lyrics_parse(text, lines, 8, &synced);
    CHECK(synced);
    CHECK_EQUAL(4, count);
    CHECK(strcmp("First line", text + lines[0].offset) == 0);
    CHECK_EQUAL(15, lines[0].tenths);
    CHECK(strcmp("Second", text + lines[1].offset) == 0);
    CHECK_EQUAL(120, lines[1].tenths);
    CHECK(strcmp("", text + lines[2].offset) == 0);
    CHECK(strcmp("Plain", text + lines[3].offset) == 0);
    CHECK_EQUAL(0, lyrics_current_line(lines, count, 0));
    CHECK_EQUAL(1, lyrics_current_line(lines, count, 12000));
    char plain[] = "One\nTwo";
    CHECK_EQUAL(2, lyrics_parse(plain, lines, 8, &synced));
    CHECK(!synced);
}

static uint32_t put32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
    at[2] = (uint8_t)(value >> 16);
    at[3] = (uint8_t)(value >> 24);
    return 4;
}

static uint32_t comment(uint8_t *at, const char *text)
{
    uint32_t length = (uint32_t)strlen(text);
    put32(at, length);
    memcpy(at + 4, text, length);
    return 4 + length;
}

static void the_lyrics_screen_reads_the_flac_lyrics_comment(void)
{
    fake_hal_reset();
    const Library *library = fixture_library_open(&fixture);
    player_init(&player, library);
    CHECK(player_play_list(&player, browse_root_query(BROWSE_ALL_SONGS), 0, 1));
    char path[PLAYER_PATH_CAPACITY];
    CHECK(player_track_path(&player, player_status(&player).track, path, sizeof path));
    static uint8_t file[512];
    uint32_t at = 8;
    memcpy(file, "fLaC", 4);
    at += comment(file + at, "vendor");
    at += put32(file + at, 3);
    at += comment(file + at, "TITLE=x");
    at += comment(file + at, "lyrics=[00:00.00]Hello\n[00:05.00]World");
    at += comment(file + at, "ARTIST=y");
    file[4] = 0x84;
    file[5] = 0;
    file[6] = (uint8_t)((at - 8) >> 8);
    file[7] = (uint8_t)(at - 8);
    fake_hal_add_file(path, file, at + 16);
    static CoverCache covers;
    static LyricsScreen lyrics;
    Screen *screen = lyrics_screen_init(&lyrics, &player, &covers, &DEFAULT_THEME);
    screen->enter(screen->context, 0);
    CHECK_EQUAL(2, lyrics.count);
    CHECK(lyrics.synced);
    CHECK(strcmp("World", lyrics.text + lyrics.lines[1].offset) == 0);
    CHECK(screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 10).type ==
          SCREEN_ACTION_POP);
}

static void add_lyrics_song(const char *lyrics_text)
{
    fake_hal_reset();
    const Library *library = fixture_library_open(&fixture);
    player_init(&player, library);
    CHECK(player_play_list(&player, browse_root_query(BROWSE_ALL_SONGS), 0, 1));
    static char path[PLAYER_PATH_CAPACITY];
    CHECK(player_track_path(&player, player_status(&player).track, path, sizeof path));
    static uint8_t file[16384];
    uint32_t at = 8;
    memcpy(file, "fLaC", 4);
    at += comment(file + at, "vendor");
    at += put32(file + at, lyrics_text != NULL ? 1 : 0);
    if (lyrics_text != NULL) {
        at += comment(file + at, lyrics_text);
    }
    file[4] = 0x84;
    file[5] = (uint8_t)((at - 8) >> 16);
    file[6] = (uint8_t)((at - 8) >> 8);
    file[7] = (uint8_t)(at - 8);
    fake_hal_add_file(path, file, at + 16);
}

static void lyrics_preview(const char *name, const char *lyrics_text, uint32_t position_ms)
{
    add_lyrics_song(lyrics_text);
    fake_hal_audio_set_position(position_ms);
    static CoverCache covers;
    static LyricsScreen lyrics;
    Screen *screen = lyrics_screen_init(&lyrics, &player, &covers, &DEFAULT_THEME);
    screen->enter(screen->context, 0);
    for (uint32_t ms = 0; ms < 2000; ms += 16) {
        screen->update(screen->context, ms);
    }
    const char *directory = getenv("NEO_PREVIEW_DIR");
    if (directory == NULL) {
        return;
    }
    static Color pixels[240 * 320];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    canvas_fill_rect(&canvas, (Rect){0, 0, 240, 320}, 0xFFFF);
    screen->draw(screen->context, &canvas);
    char out_path[512];
    snprintf(out_path, sizeof out_path, "%s/%s.ppm", directory, name);
    FILE *out = fopen(out_path, "wb");
    if (out == NULL) {
        return;
    }
    fprintf(out, "P6\n240 320\n255\n");
    for (int i = 0; i < 240 * 320; i++) {
        Color c = pixels[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63),
                                (unsigned char)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, out);
    }
    fclose(out);
}

static void lyrics_previews_render(void)
{
    lyrics_preview("lyrics_synced",
                   "LYRICS=[00:01.00]I was born in the morning light\n[00:05.00]Running down the open road\n"
                   "[00:09.00]Every song I ever heard was calling out my name\n[00:14.00]Turn it up\n"
                   "[00:17.00]And let the needle drop again tonight\n[00:21.00]We keep on spinning round and round\n"
                   "[00:25.00]Under the city lights\n[00:29.00]Nothing ever sounded quite the same\n"
                   "[00:33.00]Hold on\n[00:36.00]Hold on to the groove\n[00:40.00]Until the morning comes",
                   18000);
    lyrics_preview("lyrics_unsynced",
                   "UNSYNCEDLYRICS=I was born in the morning light\nRunning down the open road\n"
                   "Every song I ever heard was calling out my name\n\nTurn it up\nAnd let the needle drop again tonight\n"
                   "We keep on spinning round and round\nUnder the city lights",
                   0);
    lyrics_preview("lyrics_none", NULL, 0);
}

static char long_lyrics[12000];

static const char *timed_lyrics(int lines)
{
    int at = snprintf(long_lyrics, sizeof long_lyrics, "LYRICS=");
    for (int line = 0; line < lines; line++) {
        at += snprintf(long_lyrics + at, sizeof long_lyrics - (size_t)at,
                       "[%02d:%02d.00]Line %d of the song that goes on and on\n", line * 3 / 60, line * 3 % 60,
                       line);
    }
    return long_lyrics;
}

static CoverCache lyric_covers;
static LyricsScreen lyric_screen;
static Color lyric_pixels[240 * 320];

static Screen *open_lyrics_with_covers(const char *text, uint32_t position_ms)
{
    add_lyrics_song(text);
    uint32_t size = 0;
    const uint8_t *bytes = fixture_covers_bytes(&size);
    fake_hal_add_file("/.echo/covers.bin", bytes, size);
    cover_cache_open(&lyric_covers, player.library);
    fake_hal_audio_set_position(position_ms);
    Screen *screen = lyrics_screen_init(&lyric_screen, &player, &lyric_covers, &DEFAULT_THEME);
    screen->enter(screen->context, 0);
    return screen;
}

static int dark_text_pixels(Screen *screen)
{
    Canvas canvas = canvas_make(lyric_pixels, (Rect){0, 0, 240, 320});
    canvas_fill_rect(&canvas, (Rect){0, 0, 240, 320}, 0xFFFF);
    screen->draw(screen->context, &canvas);
    Rect content = theme_content_area(&DEFAULT_THEME);
    int dark = 0;
    for (int y = content.y + 30; y < content.y + content.height; y++) {
        for (int x = 0; x < 240; x++) {
            dark += lyric_pixels[y * 240 + x] != 0xFFFF;
        }
    }
    return dark;
}

static void lyrics_never_draw_from_a_cover_that_took_their_buffer(void)
{
    const int sizes[] = {2, 200};
    for (int size = 0; size < 2; size++) {
        for (int moved = 0; moved < 3; moved++) {
            Screen *screen = open_lyrics_with_covers(timed_lyrics(sizes[size]), 40000);
            CHECK_EQUAL(sizes[size], lyric_screen.count);
            CHECK(dark_text_pixels(screen) > 0);
            if (moved == 1) {
                screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 100);
            }
            if (moved == 2) {
                fake_hal_audio_set_position(50000);
            }
            screen->update(screen->context, 200);
            CHECK(cover_cache_load_full(&lyric_covers, 0));
            CHECK_EQUAL(COVER_LOADED, lyric_covers.full_state);
            CHECK_EQUAL(0, dark_text_pixels(screen));
            CHECK(screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 300).type ==
                  SCREEN_ACTION_NONE);
            CHECK_EQUAL(0, dark_text_pixels(screen));
            screen->update(screen->context, 400);
            CHECK_EQUAL(COVER_EMPTY, lyric_covers.full_state);
            CHECK_EQUAL(sizes[size], lyric_screen.count);
            CHECK(dark_text_pixels(screen) > 0);
        }
    }
}

static void lyrics_jump_to_a_new_line_in_one_step(void)
{
    Screen *screen = open_lyrics_with_covers(timed_lyrics(200), 0);
    CHECK_EQUAL(0, lyric_screen.scroll);
    fake_hal_audio_set_position(60000);
    screen->update(screen->context, 16);
    CHECK_EQUAL(20, lyric_screen.current);
    int32_t jumped = lyric_screen.scroll;
    CHECK(jumped > 0);
    uint32_t key = lyrics_frame_key(&lyric_screen);
    for (uint32_t ms = 32; ms < 1000; ms += 16) {
        screen->update(screen->context, ms);
    }
    CHECK_EQUAL(jumped, lyric_screen.scroll);
    CHECK_EQUAL(key, lyrics_frame_key(&lyric_screen));
    screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 1000);
    CHECK_EQUAL(jumped + font_line_height(DEFAULT_THEME.fonts.body), lyric_screen.scroll);
    CHECK(key != lyrics_frame_key(&lyric_screen));
    fake_hal_audio_set_position(63000);
    screen->update(screen->context, 1016);
    CHECK_EQUAL(21, lyric_screen.current);
    CHECK_EQUAL(jumped + font_line_height(DEFAULT_THEME.fonts.body), lyric_screen.scroll);
    screen->update(screen->context, 1000 + 4000);
    CHECK(lyric_screen.scroll > jumped + font_line_height(DEFAULT_THEME.fonts.body) - 1);
    for (int i = 0; i < 1000; i++) {
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 6000);
    }
    CHECK_EQUAL(lyric_screen.height - theme_content_area(&DEFAULT_THEME).height / 2, lyric_screen.scroll);
    CHECK(dark_text_pixels(screen) > 0);
}

static void the_quiz_plays_the_answer_and_scores_by_time_left(void)
{
    fake_hal_reset();
    const Library *library = fixture_library_open(&fixture);
    player_init(&player, library);
    static QuizScreen quiz;
    Screen *screen = quiz_screen_init(&quiz, library, &player, &DEFAULT_THEME);
    screen->enter(screen->context, 5000);
    CHECK_EQUAL(0, quiz.round);
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
    CHECK_EQUAL(quiz.tracks[quiz.answer], player_status(&player).track);
    for (int i = 0; i < 5; i++) {
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 5000);
    }
    for (int i = 0; i < 4 - quiz.answer; i++) {
        screen->handle_key(screen->context, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 5000);
    }
    screen->handle_key(screen->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 7500);
    CHECK_EQUAL(8, quiz.score);
    screen->update(screen->context, 9100);
    CHECK_EQUAL(1, quiz.round);
    screen->update(screen->context, 9100 + QUIZ_ROUND_MS);
    screen->update(screen->context, 9100 + QUIZ_ROUND_MS + 2000);
    CHECK_EQUAL(2, quiz.round);
    CHECK_EQUAL(8, quiz.score);
    CHECK_EQUAL(0u, quiz_points(QUIZ_ROUND_MS));
    CHECK_EQUAL(10u, quiz_points(0));
}

static void leaving_the_quiz_puts_back_the_music_that_was_playing(void)
{
    fake_hal_reset();
    const Library *library = fixture_library_open(&fixture);
    player_init(&player, library);
    BrowseQuery album = {.kind = BROWSE_ALBUM_TRACKS, .group = LIBRARY_ARTISTS, .subject = 0,
                         .artist = LIBRARY_NONE};
    CHECK(player_play_list(&player, album, 1, 7));
    fake_hal_audio_set_position(42000);
    CHECK(player_save(&player));
    PlayerStatus before = player_status(&player);
    uint32_t size = 0;
    uint8_t saved[64];
    const uint8_t *file = fake_hal_file_bytes(PLAYER_RESUME_PATH, &size);
    CHECK(size <= sizeof saved);
    memcpy(saved, file, size);
    static QuizScreen quiz;
    Screen *screen = quiz_screen_init(&quiz, library, &player, &DEFAULT_THEME);
    screen->enter(screen->context, 5000);
    CHECK_EQUAL(quiz.tracks[quiz.answer], player_status(&player).track);
    screen->update(screen->context, 5000 + QUIZ_ROUND_MS + 2000);
    player_update(&player, 40000);
    CHECK(memcmp(saved, fake_hal_file_bytes(PLAYER_RESUME_PATH, &size), size) == 0);
    ScreenAction action = screen->handle_key(screen->context, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 41000);
    CHECK_EQUAL(SCREEN_ACTION_POP, action.type);
    PlayerStatus after = player_status(&player);
    CHECK_EQUAL(before.track, after.track);
    CHECK_EQUAL(PLAYER_PLAYING, after.state);
    CHECK_EQUAL(before.place.number, after.place.number);
    CHECK_EQUAL(42000, fake_hal_audio_play_start());
}

static void leaving_the_quiz_over_paused_music_lets_the_audio_stop(void)
{
    fake_hal_reset();
    const Library *library = fixture_library_open(&fixture);
    player_init(&player, library);
    BrowseQuery album = {.kind = BROWSE_ALBUM_TRACKS, .group = LIBRARY_ARTISTS, .subject = 0,
                         .artist = LIBRARY_NONE};
    CHECK(player_play_list(&player, album, 1, 7));
    player_toggle_pause(&player);
    static QuizScreen quiz;
    Screen *screen = quiz_screen_init(&quiz, library, &player, &DEFAULT_THEME);
    screen->enter(screen->context, 5000);
    screen->update(screen->context, 5000 + QUIZ_ROUND_MS + 2000);
    player_update(&player, 40000);
    ScreenAction action = screen->handle_key(screen->context, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 41000);
    CHECK_EQUAL(SCREEN_ACTION_POP, action.type);
    CHECK_EQUAL(PLAYER_PAUSED, player_status(&player).state);
    CHECK_EQUAL(HAL_AUDIO_STOPPED, fake_hal_audio_state());
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(search_matches_word_starts_ignoring_case_and_accents),
        TEST_CASE(lrc_lines_drop_tags_and_keep_their_times),
        TEST_CASE(the_quiz_plays_the_answer_and_scores_by_time_left),
        TEST_CASE(leaving_the_quiz_puts_back_the_music_that_was_playing),
        TEST_CASE(leaving_the_quiz_over_paused_music_lets_the_audio_stop),
        TEST_CASE(the_lyrics_screen_reads_the_flac_lyrics_comment),
        TEST_CASE(lyrics_previews_render),
        TEST_CASE(lyrics_never_draw_from_a_cover_that_took_their_buffer),
        TEST_CASE(lyrics_jump_to_a_new_line_in_one_step),
        TEST_CASE(typing_finds_artists_albums_and_songs_and_ok_plays_a_song),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

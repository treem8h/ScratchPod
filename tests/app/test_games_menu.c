#include <stdio.h>
#include <string.h>

#include "check.h"
#include "fake_hal.h"
#include "core/lang.h"
#include "games_menu.h"

static uint8_t modules[4][0x40];
static Toast toast;
static ScratchEntry scratch = {.toast = &toast};

static const uint8_t *module(int index, const char *title)
{
    uint8_t *bytes = modules[index];
    memset(bytes, 0, sizeof modules[index]);
    memcpy(bytes, "EGAM", 4);
    bytes[0x1C] = 1;
    strncpy((char *)&bytes[0x20], title, 19);
    return bytes;
}

static const char *label(int index)
{
    return games_menu_items()[index].label;
}

static MenuItem quiz(void)
{
    return (MenuItem){.label = "Music Quiz"};
}

static void lists_music_quiz_alone_without_games(void)
{
    fake_hal_reset();
    CHECK_EQUAL(1, games_menu_scan(&scratch, quiz()));
    CHECK(strcmp("Music Quiz", label(0)) == 0);
}

static void sorts_module_titles_with_music_quiz(void)
{
    fake_hal_reset();
    fake_hal_add_file("/.echo/games/zed.bin", module(0, "Zed Runner"), 0x40);
    fake_hal_add_file("/.echo/games/groove.bin", module(1, "Groove Chain"), 0x40);
    fake_hal_add_file("/.echo/games/apple.bin", module(2, "apple catch"), 0x40);
    fake_hal_add_file("/.echo/games/groove/assets.bin", module(3, "Not a game"), 0x40);
    CHECK_EQUAL(4, games_menu_scan(&scratch, quiz()));
    CHECK(strcmp("apple catch", label(0)) == 0);
    CHECK(strcmp("Groove Chain", label(1)) == 0);
    CHECK(strcmp("Music Quiz", label(2)) == 0);
    CHECK(strcmp("Zed Runner", label(3)) == 0);
}

static void names_a_module_without_a_header_by_its_file(void)
{
    static const uint8_t junk[0x40] = {1, 2, 3};
    fake_hal_reset();
    fake_hal_add_file("/.echo/games/old.bin", junk, sizeof junk);
    fake_hal_add_file("/.echo/games/notes.txt", junk, sizeof junk);
    CHECK_EQUAL(2, games_menu_scan(&scratch, quiz()));
    CHECK(strcmp("Music Quiz", label(0)) == 0);
    CHECK(strcmp("old.bin", label(1)) == 0);
}

static void falls_back_to_the_old_groove_chain_file(void)
{
    fake_hal_reset();
    fake_hal_add_file("/.echo/neo_game.bin", module(0, "Groove Chain"), 0x40);
    CHECK_EQUAL(2, games_menu_scan(&scratch, quiz()));
    CHECK(strcmp("Groove Chain", label(0)) == 0);
}

static void a_missing_module_shows_a_message(void)
{
    fake_hal_reset();
    fake_hal_add_file("/.echo/games/zed.bin", module(0, "Zed Runner"), 0x40);
    CHECK_EQUAL(2, games_menu_scan(&scratch, quiz()));
    const MenuItem *game = &games_menu_items()[1];
    ScreenAction action = game->select(game->context);
    CHECK_EQUAL(SCREEN_ACTION_NONE, action.type);
    CHECK(toast.visible);
    CHECK(strcmp("Game file not found", toast.text) == 0);
}

static void stops_at_twenty_games_and_keeps_music_quiz(void)
{
    static char paths[25][32];
    static const uint8_t junk[0x40] = {1, 2, 3};
    fake_hal_reset();
    for (int i = 0; i < 25; i++) {
        snprintf(paths[i], sizeof paths[i], "/.echo/games/g%02d.bin", i);
        fake_hal_add_file(paths[i], junk, sizeof junk);
    }
    CHECK_EQUAL(21, games_menu_scan(&scratch, quiz()));
    CHECK(strcmp("g00.bin", label(0)) == 0);
    CHECK(strcmp("g19.bin", label(19)) == 0);
    CHECK(strcmp("Music Quiz", label(20)) == 0);
}

static void skips_names_too_long_for_a_path(void)
{
    fake_hal_reset();
    fake_hal_add_file("/.echo/games/abcdefghijklm.bin", module(0, "Fits"), 0x40);
    fake_hal_add_file("/.echo/games/abcdefghijklmn.bin", module(1, "Too long"), 0x40);
    CHECK_EQUAL(2, games_menu_scan(&scratch, quiz()));
    CHECK(strcmp("Fits", label(0)) == 0);
    CHECK(strcmp("Music Quiz", label(1)) == 0);
}

static void an_unterminated_or_short_header_falls_back_to_the_file_name(void)
{
    static uint8_t open_title[0x40];
    fake_hal_reset();
    memcpy(open_title, module(0, "x"), sizeof open_title);
    memset(&open_title[0x20], 'A', 20);
    fake_hal_add_file("/.echo/games/open.bin", open_title, sizeof open_title);
    fake_hal_add_file("/.echo/games/short.bin", module(1, "Short"), 0x34);
    fake_hal_add_file("/.echo/games/.hidden.bin", module(2, "Hidden"), 0x40);
    fake_hal_add_file("/.echo/games/.bin", module(3, "Bare"), 0x40);
    CHECK_EQUAL(3, games_menu_scan(&scratch, quiz()));
    CHECK(strcmp("Music Quiz", label(0)) == 0);
    CHECK(strcmp("open.bin", label(1)) == 0);
    CHECK(strcmp("short.bin", label(2)) == 0);
}

static void italian_only_games_are_listed_only_in_italian(void)
{
    static SettingsStore settings;
    ScratchEntry italian = {.toast = &toast, .settings = &settings};
    fake_hal_reset();
    const char *const ids[3] = {"quiz", "parole", "snake"};
    const char *const titles[3] = {"Quiz Italia", "Parole in Giro", "Cable Snake"};
    const char *const paths[3] = {"/.echo/games/quiz.bin", "/.echo/games/parole.bin", "/.echo/games/snake.bin"};
    for (int i = 0; i < 3; i++) {
        module(i, titles[i]);
        memcpy(&modules[i][0x34], ids[i], strlen(ids[i]));
        fake_hal_add_file(paths[i], modules[i], 0x40);
    }
    settings.settings.language = LANG_ENGLISH;
    CHECK_EQUAL(2, games_menu_scan(&italian, quiz()));
    CHECK(strcmp("Cable Snake", label(0)) == 0);
    CHECK(strcmp("Music Quiz", label(1)) == 0);
    CHECK_EQUAL(2, games_menu_scan(&scratch, quiz()));
    settings.settings.language = LANG_ITALIAN;
    CHECK_EQUAL(4, games_menu_scan(&italian, quiz()));
    CHECK(strcmp("Parole in Giro", label(2)) == 0);
    CHECK(strcmp("Quiz Italia", label(3)) == 0);
}

int main(void)
{
    static const TestCase CASES[] = {
        TEST_CASE(lists_music_quiz_alone_without_games),
        TEST_CASE(italian_only_games_are_listed_only_in_italian),
        TEST_CASE(sorts_module_titles_with_music_quiz),
        TEST_CASE(names_a_module_without_a_header_by_its_file),
        TEST_CASE(falls_back_to_the_old_groove_chain_file),
        TEST_CASE(a_missing_module_shows_a_message),
        TEST_CASE(stops_at_twenty_games_and_keeps_music_quiz),
        TEST_CASE(skips_names_too_long_for_a_path),
        TEST_CASE(an_unterminated_or_short_header_falls_back_to_the_file_name),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

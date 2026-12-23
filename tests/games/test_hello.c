#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "gs_host.h"
#include "hello.h"

static char card[256];

static void open_game(void)
{
    gs_host_open(&hello_game, "hello", card);
    gs_host_frames(4);
}

static uint32_t screen_hash(void)
{
    uint32_t hash = 2166136261u;
    const GsColor *screen = gs_host_screen();
    for (int i = 0; i < GS_W * GS_H; i++) {
        hash = (hash ^ screen[i]) * 16777619u;
    }
    return hash;
}

static void title_paints_the_whole_screen(void)
{
    open_game();
    CHECK_EQUAL(hello_game.background, gs_host_pixel(2, 2));
    CHECK_EQUAL(hello_game.background, gs_host_pixel(GS_W - 3, GS_H - 3));
    int lit = 0;
    for (int x = 0; x < GS_W; x++) {
        lit += gs_host_pixel(x, 108) == GS_RGB(255, 255, 255);
    }
    CHECK(lit > 0);
}

static void play_draws_only_what_moves(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(6);
    CHECK_EQUAL(hello_game.background, gs_host_pixel(165, 288));
    GsColor paddle = gs_host_pixel(100, 288);
    CHECK(paddle != hello_game.background);
    gs_host_wheel(5);
    gs_host_frames(1);
    CHECK(gs_host_stats().frame_pixels < GS_W * GS_H / 10);
    CHECK_EQUAL(paddle, gs_host_pixel(165, 288));
    CHECK_EQUAL(hello_game.background, gs_host_pixel(100, 288));
}

static void same_input_gives_same_frames(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_wheel(3);
    gs_host_frames(90);
    uint32_t first = screen_hash();
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_wheel(3);
    gs_host_frames(90);
    CHECK_EQUAL(first, screen_hash());
}

static void power_pauses_then_quits(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(5);
    CHECK(!gs_host_power());
    gs_host_frames(2);
    CHECK(gs_paused());
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK(!gs_paused());
    CHECK(!gs_host_power());
    CHECK(gs_host_power());
    CHECK(gs_host_quit());
}

static void game_over_saves_the_best_score(void)
{
    char path[512];
    snprintf(path, sizeof path, "%s/.echo/games/hello/save.bin", card);
    remove(path);
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_wheel(-40);
    for (int i = 0; i < 2000 && gs_host_pixel(5, 5) != 0; i++) {
        gs_host_wheel(i % 40 < 20 ? 3 : -3);
        gs_host_frames(1);
    }
    gs_host_frames(900);
    struct stat info;
    CHECK(stat(path, &info) == 0);
    CHECK_EQUAL(8, info.st_size);
}

static void sleep_pauses_and_wake_repaints(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(5);
    gs_host_sleep();
    gs_host_frames(5);
    gs_host_wake();
    gs_host_frames(4);
    CHECK(gs_paused());
    CHECK_EQUAL(GS_RGB(255, 255, 255), gs_host_pixel(GS_W / 2, GS_H / 2 - 37));
}

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-hello-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    static const TestCase CASES[] = {
        TEST_CASE(title_paints_the_whole_screen), TEST_CASE(play_draws_only_what_moves),
        TEST_CASE(same_input_gives_same_frames),  TEST_CASE(power_pauses_then_quits),
        TEST_CASE(game_over_saves_the_best_score), TEST_CASE(sleep_pauses_and_wake_repaints),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

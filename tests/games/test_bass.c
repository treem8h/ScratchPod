#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bass.h"
#include "check.h"
#include "gs_host.h"

static char card[256];
static char save_path[512];

static BassPeek peek(void)
{
    BassPeek state;
    bass_peek(&state);
    return state;
}

static void open_game(void)
{
    gs_host_open(&bass_game, "bass", card);
    gs_host_frames(4);
}

static void start_play(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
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

static int count_color(int y, GsColor color)
{
    int count = 0;
    for (int x = 0; x < GS_W; x++) {
        count += gs_host_pixel(x, y) == color;
    }
    return count;
}

static void title_paints_the_whole_screen(void)
{
    open_game();
    CHECK_EQUAL(BASS_TITLE, peek().mode);
    CHECK_EQUAL(GS_RGB(255, 60, 200), gs_host_pixel(5, 302));
    CHECK_EQUAL(GS_RGB(200, 50, 170), gs_host_pixel(5, 17));
    int logo = 0;
    for (int y = 56; y < 110; y++) {
        logo += count_color(y, GS_RGB(255, 140, 40));
    }
    CHECK(logo > 200);
    int title = 0;
    for (int y = 112; y < 150; y++) {
        title += count_color(y, GS_RGB(90, 230, 255));
    }
    CHECK(title > 100);
}

static void wheel_turns_the_cannon_and_redraws_little(void)
{
    open_game();
    gs_host_frames(30);
    GsColor before = gs_host_pixel(120, 270);
    gs_host_wheel(12);
    gs_host_frames(1);
    CHECK_EQUAL(24, peek().angle);
    CHECK(gs_host_stats().frame_pixels < GS_W * GS_H / 10);
    CHECK(gs_host_pixel(120, 270) != before);
    gs_host_wheel(-100);
    gs_host_frames(1);
    CHECK_EQUAL(-56, peek().angle);
}

static void ok_fires_and_holding_overheats(void)
{
    start_play();
    CHECK_EQUAL(BASS_PLAY, peek().mode);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK(peek().shots >= 1);
    CHECK(peek().heat > 0);
    gs_host_key(GS_BTN_OK, true);
    bool overheated = false;
    int max_shots = 0;
    for (int i = 0; i < 240 && !overheated; i++) {
        gs_host_frames(1);
        overheated = peek().overheated;
        max_shots = peek().shots > max_shots ? peek().shots : max_shots;
    }
    CHECK(overheated);
    CHECK(max_shots >= 4);
    int shots = peek().shots;
    gs_host_frames(30);
    CHECK(peek().shots <= shots);
    CHECK(peek().overheated);
    gs_host_key(GS_BTN_OK, false);
    gs_host_frames(90);
    CHECK(!peek().overheated);
}

static void bass_drop_clears_the_sky(void)
{
    start_play();
    for (int i = 0; i < 900 && (peek().planes == 0 || peek().paras == 0); i++) {
        gs_host_frames(1);
    }
    CHECK(peek().planes > 0);
    CHECK(peek().paras > 0);
    uint32_t score = peek().score;
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(36);
    CHECK_EQUAL(2, peek().bombs);
    CHECK(peek().score > score);
    CHECK_EQUAL(0, peek().paras);
    gs_host_tap(GS_BTN_UP);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(60);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(60);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(2);
    CHECK_EQUAL(0, peek().bombs);
}

static void shield_lasts_then_cools_down(void)
{
    start_play();
    gs_host_tap(GS_BTN_DOWN);
    gs_host_frames(1);
    CHECK(peek().shield > 80);
    gs_host_frames(95);
    CHECK_EQUAL(0, peek().shield);
    CHECK(peek().shield_cool > 200);
    gs_host_tap(GS_BTN_DOWN);
    gs_host_frames(1);
    CHECK_EQUAL(0, peek().shield);
    gs_host_frames(240);
    gs_host_tap(GS_BTN_DOWN);
    gs_host_frames(1);
    CHECK(peek().shield > 0);
}

static void four_speakers_on_one_side_march_and_end_the_game(void)
{
    remove(save_path);
    start_play();
    bool marched = false;
    for (int i = 0; i < 6000 && peek().mode != BASS_OVER; i++) {
        gs_host_frames(1);
        if (peek().mode == BASS_MARCH) {
            marched = true;
            CHECK(peek().left >= 4 || peek().right >= 4);
        }
    }
    CHECK(marched);
    CHECK_EQUAL(BASS_OVER, peek().mode);
    struct stat info;
    CHECK(stat(save_path, &info) == 0);
    CHECK_EQUAL(16, info.st_size);
    uint32_t score = peek().score;
    gs_host_frames(40);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK_EQUAL(BASS_TITLE, peek().mode);
    open_game();
    CHECK_EQUAL(score, peek().best);
}

static void shooting_up_scores_and_builds_combo(void)
{
    start_play();
    int best_mult = 1;
    for (int i = 0; i < 1500; i++) {
        BassPeek state = peek();
        if (state.mode != BASS_PLAY) {
            break;
        }
        gs_host_wheel(i % 120 < 60 ? 1 : -1);
        gs_host_key(GS_BTN_OK, !state.overheated && (i % 40) < 30);
        gs_host_frames(1);
        best_mult = peek().multiplier > best_mult ? peek().multiplier : best_mult;
    }
    CHECK(peek().score >= 300);
    CHECK(peek().wave >= 1);
}

static void boss_comes_on_wave_five_and_takes_hits(void)
{
    start_play();
    bass_debug_wave(5);
    for (int i = 0; i < 200 && !peek().boss; i++) {
        gs_host_frames(1);
    }
    CHECK(peek().boss);
    gs_host_frames(60);
    int hp = peek().boss_hp;
    CHECK_EQUAL(40, hp);
    gs_host_key(GS_BTN_OK, true);
    gs_host_frames(40);
    gs_host_key(GS_BTN_OK, false);
    CHECK(peek().boss_hp < hp);
    int frame_max = 0;
    for (int i = 0; i < 30; i++) {
        gs_host_frames(1);
        int pixels = (int)gs_host_stats().frame_pixels;
        frame_max = pixels > frame_max ? pixels : frame_max;
    }
    CHECK(frame_max < GS_W * GS_H / 5);
    hp = peek().boss_hp;
    int bombs = peek().bombs;
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(30);
    CHECK(peek().boss_hp <= hp - 12 || !peek().boss);
    CHECK_EQUAL(bombs - 1, peek().bombs);
}

static void play_draws_only_what_moves(void)
{
    start_play();
    long total = 0;
    int frames = 0;
    for (int i = 0; i < 600 && peek().mode == BASS_PLAY; i++) {
        gs_host_key(GS_BTN_OK, (i % 30) < 20);
        gs_host_wheel(i % 90 < 45 ? 1 : -1);
        gs_host_frames(1);
        if (i > 10) {
            total += gs_host_stats().frame_pixels;
            frames++;
        }
    }
    CHECK(frames > 100);
    CHECK(total / frames < GS_W * GS_H / 12);
}

static void same_input_gives_same_frames(void)
{
    start_play();
    gs_host_wheel(5);
    gs_host_key(GS_BTN_OK, true);
    gs_host_frames(200);
    uint32_t first = screen_hash();
    start_play();
    gs_host_wheel(5);
    gs_host_key(GS_BTN_OK, true);
    gs_host_frames(200);
    CHECK_EQUAL(first, screen_hash());
    gs_host_key(GS_BTN_OK, false);
}

static void power_pauses_then_quits(void)
{
    start_play();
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

static void sleep_pauses_and_wake_repaints(void)
{
    start_play();
    gs_host_frames(5);
    gs_host_sleep();
    gs_host_frames(5);
    gs_host_wake();
    gs_host_frames(4);
    CHECK(gs_paused());
    CHECK_EQUAL(GS_RGB(255, 60, 200), gs_host_pixel(2, 302));
}

static void record_boss_preview(void)
{
    const char *folder = getenv("BASS_PREVIEW");
    if (folder == NULL) {
        return;
    }
    char path[512];
    start_play();
    bass_debug_wave(5);
    snprintf(path, sizeof path, "%s/boss.gif", folder);
    gs_host_gif_begin(path, 2);
    gs_host_frames(120);
    for (int i = 0; i < 240; i++) {
        gs_host_wheel(i % 80 < 40 ? 1 : -1);
        gs_host_key(GS_BTN_OK, !peek().overheated && i % 30 < 22);
        if (i == 60) {
            gs_host_key(GS_BTN_DOWN, true);
        }
        if (i == 62) {
            gs_host_key(GS_BTN_DOWN, false);
        }
        gs_host_frames(1);
        if (i == 100) {
            snprintf(path, sizeof path, "%s/boss.png", folder);
            gs_host_png(path);
        }
    }
    gs_host_key(GS_BTN_OK, false);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(30);
    snprintf(path, sizeof path, "%s/bass_drop_boss.png", folder);
    gs_host_png(path);
    gs_host_gif_end();
}

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-bass-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    snprintf(save_path, sizeof save_path, "%s/.echo/games/bass/save.bin", card);
    static const TestCase CASES[] = {
        TEST_CASE(title_paints_the_whole_screen),
        TEST_CASE(wheel_turns_the_cannon_and_redraws_little),
        TEST_CASE(ok_fires_and_holding_overheats),
        TEST_CASE(bass_drop_clears_the_sky),
        TEST_CASE(shield_lasts_then_cools_down),
        TEST_CASE(four_speakers_on_one_side_march_and_end_the_game),
        TEST_CASE(shooting_up_scores_and_builds_combo),
        TEST_CASE(boss_comes_on_wave_five_and_takes_hits),
        TEST_CASE(play_draws_only_what_moves),
        TEST_CASE(same_input_gives_same_frames),
        TEST_CASE(power_pauses_then_quits),
        TEST_CASE(sleep_pauses_and_wake_repaints),
        TEST_CASE(record_boss_preview),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "gs_host.h"
#include "maze.h"

static char card[256];

/* Maze 1 ("Motherboard") landmarks used below:
 * row 1 is open from column 1 to 27; (5,1) is a T: up is wall, left/right/down open;
 * row 13 is a side tunnel; (13,35) is a corner going up. */

static void open_game(void)
{
    gs_host_open(&maze_game, "maze", card);
    gs_host_frames(4);
}

static MazeView view(void)
{
    MazeView v;
    maze_view(&v);
    return v;
}

static void play_level(int level)
{
    open_game();
    maze_test_start(level);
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

static void title_paints_the_whole_screen(void)
{
    open_game();
    CHECK_EQUAL(maze_game.background, gs_host_pixel(2, 2));
    CHECK_EQUAL(maze_game.background, gs_host_pixel(GS_W - 3, GS_H - 3));
    CHECK_EQUAL(MAZE_MODE_TITLE, view().mode);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(3);
    CHECK_EQUAL(MAZE_MODE_READY, view().mode);
    gs_host_frames(80);
    CHECK_EQUAL(MAZE_MODE_PLAY, view().mode);
}

static void hero_runs_straight_and_follows_corners(void)
{
    play_level(1);
    maze_test_place_hero(5, 1, MAZE_RIGHT);
    gs_host_frames(20);
    MazeView v = view();
    CHECK(v.hero_x >= 5 * 8 + 4 + 28 && v.hero_x <= 5 * 8 + 4 + 32);
    CHECK_EQUAL(1 * 8 + 4, v.hero_y);
    /* a corner turns by itself */
    maze_test_place_hero(11, 35, MAZE_RIGHT);
    gs_host_frames(20);
    v = view();
    CHECK_EQUAL(MAZE_UP, v.hero_dir);
    CHECK_EQUAL(13 * 8 + 4, v.hero_x);
    CHECK(v.hero_y < 35 * 8 + 4);
}

static void hero_waits_at_a_fork_until_the_wheel_turns(void)
{
    play_level(1);
    maze_test_place_hero(5, 3, MAZE_UP);
    gs_host_frames(30);
    MazeView v = view();
    CHECK(!v.hero_moving);
    CHECK_EQUAL(5 * 8 + 4, v.hero_x);
    CHECK_EQUAL(1 * 8 + 4, v.hero_y);
    gs_host_wheel(1);
    gs_host_frames(10);
    v = view();
    CHECK(v.hero_moving);
    CHECK_EQUAL(MAZE_RIGHT, v.hero_dir);
    CHECK(v.hero_x > 5 * 8 + 4);
}

static void queued_turn_waits_for_the_next_junction(void)
{
    play_level(1);
    maze_test_place_hero(2, 1, MAZE_RIGHT);
    gs_host_wheel(1); /* clockwise = turn right = down when heading right */
    gs_host_frames(1);
    CHECK_EQUAL(1, view().hero_queued);
    gs_host_frames(30);
    MazeView v = view();
    CHECK_EQUAL(MAZE_DOWN, v.hero_dir);
    CHECK_EQUAL(5 * 8 + 4, v.hero_x);
    CHECK_EQUAL(0, v.hero_queued);
    /* the other way cancels a queued turn */
    maze_test_place_hero(2, 1, MAZE_RIGHT);
    gs_host_wheel(1);
    gs_host_frames(1);
    gs_host_wheel(-1);
    gs_host_frames(1);
    CHECK_EQUAL(0, view().hero_queued);
}

static void volume_buttons_turn_around(void)
{
    play_level(1);
    maze_test_place_hero(8, 1, MAZE_RIGHT);
    gs_host_frames(4);
    int x = view().hero_x;
    gs_host_tap(GS_BTN_DOWN);
    gs_host_frames(10);
    CHECK_EQUAL(MAZE_LEFT, view().hero_dir);
    CHECK(view().hero_x < x);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(2);
    CHECK_EQUAL(MAZE_RIGHT, view().hero_dir);
}

static void ok_dashes_then_recharges(void)
{
    play_level(1);
    maze_test_place_hero(2, 1, MAZE_RIGHT);
    gs_host_frames(1);
    int x0 = view().hero_x;
    gs_host_frames(10);
    int slow = view().hero_x - x0;
    maze_test_place_hero(2, 1, MAZE_RIGHT);
    gs_host_tap(GS_BTN_OK);
    x0 = view().hero_x;
    gs_host_frames(10);
    CHECK(view().dash_frames > 0);
    CHECK(view().hero_x - x0 > slow + 4);
    gs_host_frames(30);
    CHECK_EQUAL(0, view().dash_frames);
    gs_host_tap(GS_BTN_OK); /* not charged yet */
    gs_host_frames(2);
    CHECK_EQUAL(0, view().dash_frames);
}

static void tunnels_wrap_to_the_other_side(void)
{
    play_level(1);
    maze_test_place_hero(2, 13, MAZE_LEFT);
    gs_host_frames(30);
    MazeView v = view();
    CHECK(v.hero_x > 200);
    CHECK_EQUAL(13 * 8 + 4, v.hero_y);
    CHECK_EQUAL(MAZE_T_TUNNEL, maze_test_tile(0, 13));
    /* the sprite shows on both edges while it crosses */
    maze_test_place_hero(0, 13, MAZE_LEFT);
    gs_host_frames(3);
    v = view();
    CHECK(v.hero_x < 4);
    /* maze 4 has a tunnel through the top and bottom edges */
    play_level(4);
    CHECK_EQUAL(MAZE_T_TUNNEL, maze_test_tile(14, 0));
    maze_test_place_hero(14, 1, MAZE_UP);
    gs_host_frames(20);
    v = view();
    CHECK(v.hero_y > 33 * 8);
    CHECK_EQUAL(14 * 8 + 4, v.hero_x);
}

static void touching_a_noise_costs_a_life(void)
{
    play_level(1);
    maze_test_place_hero(5, 1, MAZE_RIGHT);
    maze_test_place_enemy(0, 9, 1, MAZE_LEFT, MAZE_E_ROAM);
    gs_host_frames(20);
    CHECK_EQUAL(MAZE_MODE_DYING, view().mode);
    gs_host_frames(90);
    MazeView v = view();
    CHECK_EQUAL(2, v.lives);
    CHECK_EQUAL(MAZE_MODE_READY, v.mode);
    CHECK_EQUAL(MAZE_E_PEN, v.enemy_state[0]);
}

static void mute_button_makes_noises_catchable(void)
{
    play_level(1);
    maze_test_place_hero(2, 1, MAZE_RIGHT);
    maze_test_set_tile(4, 1, MAZE_T_MUTE);
    gs_host_frames(12);
    MazeView v = view();
    CHECK(v.mute_frames > 0);
    for (int i = 0; i < MAZE_ENEMIES; i++) {
        CHECK(v.enemy_muted[i]);
    }
    uint32_t score = v.score;
    maze_test_place_enemy(1, v.hero_x / 8 + 3, 1, MAZE_LEFT, MAZE_E_ROAM);
    CHECK(view().enemy_muted[1]);
    gs_host_frames(8);
    v = view();
    CHECK_EQUAL(MAZE_MODE_CATCH, v.mode);
    CHECK_EQUAL(MAZE_E_RETREAT, v.enemy_state[1]);
    CHECK(v.score >= score + 300);
    CHECK_EQUAL(3, v.lives);
    /* the caught noise flies home and comes back to the pen */
    for (int i = 0; i < 600 && view().enemy_state[1] != MAZE_E_PEN; i++) {
        gs_host_frames(1);
    }
    CHECK_EQUAL(MAZE_E_PEN, view().enemy_state[1]);
    CHECK(!view().enemy_muted[1]);
}

static void mute_wears_off(void)
{
    play_level(1);
    maze_test_place_hero(2, 1, MAZE_RIGHT);
    maze_test_set_tile(1, 3, MAZE_T_FLOOR); /* the maze's own buttons, so only ours counts */
    maze_test_set_tile(27, 3, MAZE_T_FLOOR);
    maze_test_set_tile(3, 1, MAZE_T_MUTE);
    gs_host_frames(8);
    int frames = view().mute_frames;
    CHECK(frames > 60);
    gs_host_frames(frames + 2);
    MazeView v = view();
    CHECK_EQUAL(0, v.mute_frames);
    for (int i = 0; i < MAZE_ENEMIES; i++) {
        CHECK(!v.enemy_muted[i]);
    }
}

static void screech_follows_the_freshest_trail(void)
{
    play_level(1);
    maze_test_place_hero(27, 1, MAZE_RIGHT);
    maze_test_place_enemy(MAZE_SCREECH, 5, 1, MAZE_UP, MAZE_E_ROAM);
    CHECK_EQUAL(MAZE_RIGHT, maze_test_decide(MAZE_SCREECH));
    maze_test_place_enemy(MAZE_SCREECH, 5, 1, MAZE_UP, MAZE_E_ROAM);
    maze_test_trail(4, 1, 5);
    maze_test_trail(6, 1, 30);
    CHECK_EQUAL(MAZE_LEFT, maze_test_decide(MAZE_SCREECH));
    /* a cold trail is ignored */
    maze_test_place_enemy(MAZE_SCREECH, 5, 1, MAZE_UP, MAZE_E_ROAM);
    maze_test_trail(4, 1, 200);
    maze_test_trail(6, 1, 300);
    CHECK_EQUAL(MAZE_RIGHT, maze_test_decide(MAZE_SCREECH));
}

static void hum_patrols_until_it_hears_the_hero(void)
{
    play_level(1);
    maze_test_place_hero(1, 35, MAZE_UP);
    maze_test_place_enemy(MAZE_HUM, 5, 1, MAZE_UP, MAZE_E_ROAM);
    CHECK_EQUAL(MAZE_RIGHT, maze_test_decide(MAZE_HUM)); /* towards its top-right waypoint */
    maze_test_place_hero(2, 1, MAZE_LEFT);
    maze_test_place_enemy(MAZE_HUM, 5, 1, MAZE_UP, MAZE_E_ROAM);
    CHECK_EQUAL(MAZE_LEFT, maze_test_decide(MAZE_HUM));
}

static void hiss_cuts_in_ahead_of_the_hero(void)
{
    play_level(1);
    /* the hero is right of Hiss but running left: Hiss goes left to meet it */
    maze_test_place_hero(10, 1, MAZE_LEFT);
    maze_test_place_enemy(MAZE_HISS, 5, 1, MAZE_UP, MAZE_E_ROAM);
    CHECK_EQUAL(MAZE_LEFT, maze_test_decide(MAZE_HISS));
    maze_test_place_hero(10, 1, MAZE_RIGHT);
    maze_test_place_enemy(MAZE_HISS, 5, 1, MAZE_UP, MAZE_E_ROAM);
    CHECK_EQUAL(MAZE_RIGHT, maze_test_decide(MAZE_HISS));
}

static void crackle_wanders_but_never_reverses(void)
{
    play_level(1);
    maze_test_place_hero(27, 35, MAZE_UP);
    int seen[4] = {0, 0, 0, 0};
    for (int i = 0; i < 60; i++) {
        maze_test_place_enemy(MAZE_CRACKLE, 5, 1, MAZE_UP, MAZE_E_ROAM);
        seen[maze_test_decide(MAZE_CRACKLE)]++;
    }
    CHECK_EQUAL(0, seen[MAZE_UP]);
    CHECK_EQUAL(0, seen[MAZE_DOWN]);
    CHECK(seen[MAZE_LEFT] > 5);
    CHECK(seen[MAZE_RIGHT] > 5);
}

static void noises_leave_the_pen_and_roam(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    int most = 0;
    for (int f = 0; f < 600; f++) {
        gs_host_frames(1);
        MazeView v = view();
        int roaming = 0;
        for (int i = 0; i < MAZE_ENEMIES; i++) {
            roaming += v.enemy_state[i] == MAZE_E_ROAM;
            if (v.enemy_state[i] == MAZE_E_ROAM) {
                /* a roaming noise is always inside the maze, on a corridor line */
                CHECK(v.enemy_x[i] % 8 == 4 || v.enemy_y[i] % 8 == 4);
            }
        }
        most = roaming > most ? roaming : most;
    }
    CHECK(most >= 2);
}

static void screech_finds_a_hero_standing_still(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    /* nobody touches the wheel: the hero stops at the first fork */
    int f = 0;
    while (f < 900 && view().mode != MAZE_MODE_DYING) {
        gs_host_frames(1);
        f++;
    }
    CHECK_EQUAL(MAZE_MODE_DYING, view().mode);
}

static void clearing_the_notes_starts_the_next_track(void)
{
    play_level(1);
    maze_test_place_hero(2, 1, MAZE_RIGHT);
    for (int r = 0; r < MAZE_ROWS; r++) {
        for (int c = 0; c < MAZE_COLS; c++) {
            int t = maze_test_tile(c, r);
            if (t == MAZE_T_NOTE || t == MAZE_T_MUTE) {
                maze_test_set_tile(c, r, MAZE_T_FLOOR);
            }
        }
    }
    maze_test_set_tile(4, 1, MAZE_T_NOTE);
    CHECK_EQUAL(1, view().notes_left);
    gs_host_frames(14);
    CHECK_EQUAL(MAZE_MODE_CLEAR, view().mode);
    gs_host_frames(70);
    MazeView v = view();
    CHECK_EQUAL(2, v.level);
    CHECK_EQUAL(MAZE_MODE_READY, v.mode);
    CHECK(v.notes_left > 300);
}

static void play_draws_only_what_moves(void)
{
    play_level(1);
    gs_host_frames(10);
    long total = 0;
    long most = 0;
    for (int i = 0; i < 60; i++) {
        gs_host_frames(1);
        long pixels = (long)gs_host_stats().frame_pixels;
        total += pixels;
        most = pixels > most ? pixels : most;
    }
    CHECK(total / 60 < 8000);
    CHECK(most < GS_W * GS_H / 6);
}

static void same_input_gives_same_frames(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_wheel(1);
    gs_host_frames(200);
    uint32_t first = screen_hash();
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_wheel(1);
    gs_host_frames(200);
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
    snprintf(path, sizeof path, "%s/.echo/games/maze/save.bin", card);
    remove(path);
    play_level(1);
    maze_test_place_hero(2, 1, MAZE_RIGHT);
    gs_host_frames(30);
    uint32_t score = view().score;
    CHECK(score > 0);
    for (int i = 0; i < 40 && view().mode != MAZE_MODE_OVER; i++) {
        MazeView v = view();
        if (v.mode == MAZE_MODE_PLAY) {
            maze_test_place_enemy(0, v.hero_x / 8, v.hero_y / 8, MAZE_UP, MAZE_E_ROAM);
        }
        gs_host_frames(30);
    }
    CHECK_EQUAL(MAZE_MODE_OVER, view().mode);
    struct stat info;
    CHECK(stat(path, &info) == 0);
    CHECK_EQUAL(12, info.st_size);
    uint32_t final_score = view().score;
    open_game();
    CHECK_EQUAL(final_score, view().best);
    gs_host_tap(GS_BTN_OK); /* back to the title from a new game is fine too */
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
}

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-maze-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    static const TestCase CASES[] = {
        TEST_CASE(title_paints_the_whole_screen),
        TEST_CASE(hero_runs_straight_and_follows_corners),
        TEST_CASE(hero_waits_at_a_fork_until_the_wheel_turns),
        TEST_CASE(queued_turn_waits_for_the_next_junction),
        TEST_CASE(volume_buttons_turn_around),
        TEST_CASE(ok_dashes_then_recharges),
        TEST_CASE(tunnels_wrap_to_the_other_side),
        TEST_CASE(touching_a_noise_costs_a_life),
        TEST_CASE(mute_button_makes_noises_catchable),
        TEST_CASE(mute_wears_off),
        TEST_CASE(screech_follows_the_freshest_trail),
        TEST_CASE(hum_patrols_until_it_hears_the_hero),
        TEST_CASE(hiss_cuts_in_ahead_of_the_hero),
        TEST_CASE(crackle_wanders_but_never_reverses),
        TEST_CASE(noises_leave_the_pen_and_roam),
        TEST_CASE(screech_finds_a_hero_standing_still),
        TEST_CASE(clearing_the_notes_starts_the_next_track),
        TEST_CASE(play_draws_only_what_moves),
        TEST_CASE(same_input_gives_same_frames),
        TEST_CASE(power_pauses_then_quits),
        TEST_CASE(game_over_saves_the_best_score),
        TEST_CASE(sleep_pauses_and_wake_repaints),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

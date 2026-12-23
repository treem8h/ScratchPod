#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "gs_host.h"
#include "snake.h"

enum {
    READY_WAIT = 40,
    START_COL = 14,
    START_ROW = 31
};

static char card[256];
static char save_path[512];

static void open_game(void)
{
    gs_host_open(&snake_game, "snake", card);
    gs_host_frames(4);
}

static void start_mode(SnakeMode mode)
{
    open_game();
    while (snake_probe().mode != mode) {
        gs_host_wheel(1);
        gs_host_frames(1);
    }
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(READY_WAIT);
    CHECK_EQUAL(SNAKE_RUN, snake_probe().screen);
}

static bool moved(SnakeProbe before, SnakeProbe after)
{
    return before.head_col != after.head_col || before.head_row != after.head_row;
}

static int advance_steps(int steps)
{
    int done = 0;
    for (int frame = 0; frame < 2000 && done < steps; frame++) {
        SnakeProbe before = snake_probe();
        gs_host_frames(1);
        if (snake_probe().screen != SNAKE_RUN) {
            return done + (moved(before, snake_probe()) ? 1 : 0);
        }
        done += moved(before, snake_probe()) ? 1 : 0;
    }
    return done;
}

static void run_until_screen(SnakeScreen screen, int limit)
{
    for (int i = 0; i < limit && snake_probe().screen != screen; i++) {
        gs_host_frames(1);
    }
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

static GsColor cell_centre(int col, int row)
{
    return gs_host_pixel(SNAKE_FIELD_X + col * SNAKE_CELL + 4,
                         SNAKE_FIELD_Y + row * SNAKE_CELL + 4);
}

static const int DX[4] = {0, 1, 0, -1};
static const int DY[4] = {-1, 0, 1, 0};

static bool blocked(int col, int row, bool wrap, SnakeProbe probe)
{
    if (wrap) {
        col = (col + SNAKE_COLS) % SNAKE_COLS;
        row = (row + SNAKE_ROWS) % SNAKE_ROWS;
    } else if (col < 0 || col >= SNAKE_COLS || row < 0 || row >= SNAKE_ROWS) {
        return true;
    }
    SnakeKind kind = snake_cell(col, row);
    return kind == SNAKE_WALL ||
           (kind == SNAKE_BODY && !(col == probe.tail_col && row == probe.tail_row));
}

static int room(int col, int row, bool wrap, SnakeProbe probe)
{
    static uint8_t seen[SNAKE_ROWS][SNAKE_COLS];
    static int stack[SNAKE_ROWS * SNAKE_COLS][2];
    memset(seen, 0, sizeof seen);
    int top = 0;
    int count = 0;
    stack[top][0] = col;
    stack[top][1] = row;
    top++;
    while (top > 0 && count < 400) {
        top--;
        int c = stack[top][0];
        int r = stack[top][1];
        if (wrap) {
            c = (c + SNAKE_COLS) % SNAKE_COLS;
            r = (r + SNAKE_ROWS) % SNAKE_ROWS;
        }
        if (blocked(c, r, wrap, probe) || seen[r][c]) {
            continue;
        }
        seen[r][c] = 1;
        count++;
        for (int d = 0; d < 4 && top < SNAKE_ROWS * SNAKE_COLS - 4; d++) {
            stack[top][0] = c + DX[d];
            stack[top][1] = r + DY[d];
            top++;
        }
    }
    return count;
}

static int food_distance[SNAKE_ROWS][SNAKE_COLS];

static void measure_food(bool wrap, SnakeProbe probe)
{
    static int queue[SNAKE_ROWS * SNAKE_COLS][2];
    int head = 0;
    int tail = 0;
    for (int r = 0; r < SNAKE_ROWS; r++) {
        for (int c = 0; c < SNAKE_COLS; c++) {
            SnakeKind kind = snake_cell(c, r);
            food_distance[r][c] = 1000;
            if (kind == SNAKE_NOTE || kind == SNAKE_GOLD) {
                food_distance[r][c] = 0;
                queue[tail][0] = c;
                queue[tail][1] = r;
                tail++;
            }
        }
    }
    while (head < tail) {
        int c = queue[head][0];
        int r = queue[head][1];
        head++;
        for (int d = 0; d < 4; d++) {
            int nc = c + DX[d];
            int nr = r + DY[d];
            if (wrap) {
                nc = (nc + SNAKE_COLS) % SNAKE_COLS;
                nr = (nr + SNAKE_ROWS) % SNAKE_ROWS;
            }
            if (nc < 0 || nc >= SNAKE_COLS || nr < 0 || nr >= SNAKE_ROWS ||
                food_distance[nr][nc] != 1000) {
                continue;
            }
            if (blocked(nc, nr, wrap, probe) && !(nc == probe.head_col && nr == probe.head_row)) {
                continue;
            }
            food_distance[nr][nc] = food_distance[r][c] + 1;
            queue[tail][0] = nc;
            queue[tail][1] = nr;
            tail++;
        }
    }
}

static int autopilot_turn(void)
{
    SnakeProbe probe = snake_probe();
    bool wrap = probe.mode == SNAKE_WRAP;
    int best_turn = 0;
    long best_score = -1000000;
    measure_food(wrap, probe);
    for (int turn = -1; turn <= 1; turn++) {
        int dir = (probe.dir + turn + 4) & 3;
        int col = probe.head_col + DX[dir];
        int row = probe.head_row + DY[dir];
        if (blocked(col, row, wrap, probe)) {
            continue;
        }
        int space = room(col, row, wrap, probe);
        long score =
            (space >= probe.length + 4 ? 10000 : space * 10) -
            food_distance[(row + SNAKE_ROWS) % SNAKE_ROWS][(col + SNAKE_COLS) % SNAKE_COLS] * 10 -
            (turn != 0 ? 1 : 0);
        if (score > best_score) {
            best_score = score;
            best_turn = turn;
        }
    }
    return best_turn;
}

static int autopilot(int frames, int stop_length)
{
    int decided_col = -1;
    int decided_row = -1;
    uint8_t held = 0;
    for (int i = 0; i < frames; i++) {
        SnakeProbe probe = snake_probe();
        if (held != 0) {
            gs_host_key(held, false);
            held = 0;
        } else if (probe.screen == SNAKE_RUN && probe.pending_turns == 0 &&
                   (probe.head_col != decided_col || probe.head_row != decided_row)) {
            decided_col = probe.head_col;
            decided_row = probe.head_row;
            int turn = autopilot_turn();
            if (turn != 0) {
                held = turn > 0 ? GS_BTN_UP : GS_BTN_DOWN;
                gs_host_key(held, true);
            }
        }
        gs_host_frames(1);
        if (snake_probe().screen == SNAKE_OVER || snake_probe().length >= stop_length) {
            return i;
        }
    }
    return frames;
}

static void preview_path(char *path, size_t size, const char *name)
{
    const char *dir = getenv("SNAKE_PREVIEW_DIR");
    snprintf(path, size, "%s/%s", dir != NULL ? dir : "", name);
}

static void autopilot_plays_every_mode(void)
{
    static const char *const NAMES[SNAKE_MODES] = {"play_classic", "play_wrap", "play_maze",
                                                   "play_beat"};
    static const int FRAMES[SNAKE_MODES] = {2400, 2400, 2400, 2000};
    bool record = getenv("SNAKE_PREVIEW_DIR") != NULL;
    for (int mode = 0; mode < SNAKE_MODES; mode++) {
        char path[600];
        char name[64];
        start_mode((SnakeMode)mode);
        if (record) {
            snprintf(name, sizeof name, "%s.gif", NAMES[mode]);
            preview_path(path, sizeof path, name);
            gs_host_gif_begin(path, 3);
        }
        autopilot(FRAMES[mode] / 2, 1000);
        if (record) {
            snprintf(name, sizeof name, "%s.png", NAMES[mode]);
            preview_path(path, sizeof path, name);
            gs_host_png(path);
        }
        autopilot(FRAMES[mode] / 2, 1000);
        if (record) {
            gs_host_gif_end();
        }
        SnakeProbe probe = snake_probe();
        CHECK(probe.score >= 100u);
        if (mode == SNAKE_MAZE) {
            CHECK(probe.stage >= 1);
        } else {
            CHECK(probe.length >= 12);
        }
    }
}

static void title_shows_the_modes_and_the_wheel_picks_one(void)
{
    open_game();
    SnakeProbe probe = snake_probe();
    CHECK_EQUAL(SNAKE_TITLE, probe.screen);
    CHECK_EQUAL(SNAKE_CLASSIC, probe.mode);
    CHECK_EQUAL(snake_game.background, gs_host_pixel(2, GS_H - 3));
    gs_host_wheel(1);
    gs_host_frames(1);
    CHECK_EQUAL(SNAKE_WRAP, snake_probe().mode);
    gs_host_wheel(-2);
    gs_host_frames(1);
    CHECK_EQUAL(SNAKE_CLASSIC, snake_probe().mode);
    gs_host_wheel(-1);
    gs_host_frames(1);
    CHECK_EQUAL(SNAKE_BEAT, snake_probe().mode);
}

static void the_cable_starts_still_then_moves_up_one_cell_per_step(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(10);
    SnakeProbe probe = snake_probe();
    CHECK_EQUAL(SNAKE_READY, probe.screen);
    CHECK_EQUAL(START_ROW, probe.head_row);
    CHECK_EQUAL(3, probe.length);
    gs_host_frames(READY_WAIT);
    CHECK_EQUAL(SNAKE_RUN, snake_probe().screen);
    int row = snake_probe().head_row;
    CHECK_EQUAL(4, advance_steps(4));
    probe = snake_probe();
    CHECK_EQUAL(row - 4, probe.head_row);
    CHECK_EQUAL(START_COL, probe.head_col);
    CHECK_EQUAL(probe.head_row + 2, probe.tail_row);
    CHECK_EQUAL(3, probe.length);
}

static void a_step_redraws_only_a_few_cells(void)
{
    start_mode(SNAKE_CLASSIC);
    uint32_t most = 0;
    for (int i = 0; i < 60; i++) {
        gs_host_frames(1);
        uint32_t pixels = gs_host_stats().frame_pixels;
        most = pixels > most ? pixels : most;
    }
    CHECK(most > 0);
    CHECK(most <= 4u * 64u + 240u);
}

static void wheel_turns_relative_to_the_cable(void)
{
    start_mode(SNAKE_CLASSIC);
    gs_host_wheel(1);
    advance_steps(1);
    CHECK_EQUAL(1, snake_probe().dir);
    gs_host_frames(4);
    gs_host_wheel(1);
    advance_steps(1);
    CHECK_EQUAL(2, snake_probe().dir);
    gs_host_frames(4);
    gs_host_wheel(-1);
    advance_steps(1);
    CHECK_EQUAL(1, snake_probe().dir);
    gs_host_tap(GS_BTN_DOWN);
    advance_steps(1);
    CHECK_EQUAL(0, snake_probe().dir);
    gs_host_tap(GS_BTN_UP);
    advance_steps(1);
    CHECK_EQUAL(1, snake_probe().dir);
}

static void two_quick_turns_are_buffered_into_a_u_turn(void)
{
    start_mode(SNAKE_CLASSIC);
    advance_steps(1);
    SnakeProbe start = snake_probe();
    gs_host_wheel(1);
    gs_host_key(GS_BTN_UP, true);
    gs_host_frames(1);
    gs_host_key(GS_BTN_UP, false);
    CHECK_EQUAL(2, snake_probe().pending_turns);
    advance_steps(2);
    SnakeProbe probe = snake_probe();
    CHECK_EQUAL(2, probe.dir);
    CHECK_EQUAL(start.head_col + 1, probe.head_col);
    CHECK_EQUAL(start.head_row + 1, probe.head_row);
}

static void wheel_bounce_and_overshoot_do_not_double_turn(void)
{
    start_mode(SNAKE_CLASSIC);
    advance_steps(1);
    gs_host_wheel(1);
    gs_host_frames(1);
    if (snake_probe().pending_turns == 1) {
        gs_host_wheel(1);
        gs_host_frames(1);
        CHECK_EQUAL(1, snake_probe().pending_turns);
        gs_host_wheel(-1);
        gs_host_frames(1);
        CHECK_EQUAL(0, snake_probe().pending_turns);
        CHECK_EQUAL(0, snake_probe().dir);
    }
}

static void notes_grow_the_cable_and_score(void)
{
    start_mode(SNAKE_CLASSIC);
    SnakeProbe probe = snake_probe();
    snake_put(probe.head_col, probe.head_row - 1, SNAKE_NOTE);
    snake_put(probe.head_col, probe.head_row - 2, SNAKE_NOTE);
    advance_steps(1);
    CHECK_EQUAL(4, snake_probe().length);
    advance_steps(1);
    probe = snake_probe();
    CHECK_EQUAL(20u, probe.score);
    CHECK_EQUAL(5, probe.length);
    CHECK_EQUAL(probe.head_row + 4, probe.tail_row);
    advance_steps(2);
    CHECK_EQUAL(5, snake_probe().length);
}

static void golden_record_and_shrink_pill(void)
{
    start_mode(SNAKE_CLASSIC);
    SnakeProbe probe = snake_probe();
    snake_put(probe.head_col - 1, probe.head_row - 3, SNAKE_GOLD);
    CHECK_EQUAL(SNAKE_GOLD, snake_cell(probe.head_col, probe.head_row - 2));
    advance_steps(2);
    probe = snake_probe();
    CHECK(probe.score >= 50u + 10u * 5u);
    CHECK_EQUAL(SNAKE_EMPTY, snake_cell(probe.head_col - 1, probe.head_row));
    advance_steps(3);
    probe = snake_probe();
    CHECK_EQUAL(5, probe.length);
    for (int i = 1; i <= 4; i++) {
        snake_put(probe.head_col, probe.head_row - i, SNAKE_NOTE);
    }
    snake_put(probe.head_col, probe.head_row - 5, SNAKE_PILL);
    advance_steps(4);
    CHECK_EQUAL(9, snake_probe().length);
    advance_steps(1);
    CHECK_EQUAL(5, snake_probe().length);
}

static void classic_walls_unplug_the_cable(void)
{
    start_mode(SNAKE_CLASSIC);
    run_until_screen(SNAKE_DYING, 2000);
    SnakeProbe probe = snake_probe();
    CHECK_EQUAL(SNAKE_DYING, probe.screen);
    CHECK_EQUAL(0, probe.head_row);
    run_until_screen(SNAKE_OVER, 200);
    CHECK_EQUAL(SNAKE_OVER, snake_probe().screen);
}

static void running_into_the_cable_unplugs_it(void)
{
    start_mode(SNAKE_CLASSIC);
    SnakeProbe probe = snake_probe();
    for (int i = 1; i <= 4; i++) {
        snake_put(probe.head_col, probe.head_row - i, SNAKE_NOTE);
    }
    advance_steps(4);
    CHECK_EQUAL(7, snake_probe().length);
    for (int i = 0; i < 3; i++) {
        gs_host_tap(GS_BTN_UP);
        advance_steps(1);
    }
    probe = snake_probe();
    CHECK_EQUAL(SNAKE_DYING, probe.screen);
}

static void the_tail_cell_is_free_to_enter(void)
{
    start_mode(SNAKE_CLASSIC);
    SnakeProbe probe = snake_probe();
    snake_put(probe.head_col, probe.head_row - 1, SNAKE_NOTE);
    advance_steps(1);
    CHECK_EQUAL(4, snake_probe().length);
    for (int i = 0; i < 3; i++) {
        gs_host_tap(GS_BTN_UP);
        advance_steps(1);
    }
    CHECK_EQUAL(SNAKE_RUN, snake_probe().screen);
}

static void wrap_mode_comes_back_on_the_other_side(void)
{
    start_mode(SNAKE_WRAP);
    advance_steps(START_ROW + 1);
    SnakeProbe probe = snake_probe();
    CHECK_EQUAL(SNAKE_RUN, probe.screen);
    CHECK_EQUAL(SNAKE_ROWS - 1, probe.head_row);
    gs_host_tap(GS_BTN_DOWN);
    advance_steps(START_COL + 1);
    probe = snake_probe();
    CHECK_EQUAL(SNAKE_RUN, probe.screen);
    CHECK_EQUAL(SNAKE_COLS - 1, probe.head_col);
}

static void maze_mode_has_walls_and_clears_stages(void)
{
    start_mode(SNAKE_MAZE);
    CHECK_EQUAL(SNAKE_WALL, snake_cell(3, 4));
    CHECK(cell_centre(3, 4) != snake_game.background);
    SnakeProbe probe = snake_probe();
    for (int i = 1; i <= 10; i++) {
        snake_put(probe.head_col, probe.head_row - i, SNAKE_NOTE);
    }
    advance_steps(10);
    run_until_screen(SNAKE_CLEAR, 30);
    CHECK_EQUAL(SNAKE_CLEAR, snake_probe().screen);
    run_until_screen(SNAKE_READY, 100);
    probe = snake_probe();
    CHECK_EQUAL(1, probe.stage);
    CHECK_EQUAL(3, probe.length);
    CHECK_EQUAL(SNAKE_WALL, snake_cell(2, 3));
    CHECK(probe.score >= 100u + 100u);
}

static void maze_walls_unplug_the_cable(void)
{
    start_mode(SNAKE_MAZE);
    run_until_screen(SNAKE_DYING, 2000);
    SnakeProbe probe = snake_probe();
    CHECK_EQUAL(SNAKE_DYING, probe.screen);
    CHECK_EQUAL(START_COL, probe.head_col);
    CHECK_EQUAL(16, probe.head_row);
}

static void beat_mode_pulses_the_speed(void)
{
    int spread[2] = {0, 0};
    for (int mode = 0; mode < 2; mode++) {
        start_mode(mode == 0 ? SNAKE_CLASSIC : SNAKE_BEAT);
        int shortest = 1000;
        int longest = 0;
        int last = -1;
        for (int i = 0; i < 90 && snake_probe().screen == SNAKE_RUN; i++) {
            SnakeProbe before = snake_probe();
            gs_host_frames(1);
            if (moved(before, snake_probe())) {
                if (last >= 0) {
                    shortest = i - last < shortest ? i - last : shortest;
                    longest = i - last > longest ? i - last : longest;
                }
                last = i;
            }
        }
        spread[mode] = longest - shortest;
    }
    CHECK(spread[0] <= 1);
    CHECK(spread[1] >= 3);
}

static void boost_makes_the_cable_faster(void)
{
    start_mode(SNAKE_CLASSIC);
    int plain = 0;
    for (int i = 0; i < 60; i++) {
        SnakeProbe before = snake_probe();
        gs_host_frames(1);
        plain += moved(before, snake_probe());
    }
    start_mode(SNAKE_CLASSIC);
    gs_host_key(GS_BTN_OK, true);
    int boosted = 0;
    for (int i = 0; i < 60; i++) {
        SnakeProbe before = snake_probe();
        gs_host_frames(1);
        boosted += moved(before, snake_probe());
    }
    gs_host_key(GS_BTN_OK, false);
    CHECK(boosted > plain);
}

static void game_over_saves_the_best_score_per_mode(void)
{
    remove(save_path);
    start_mode(SNAKE_WRAP);
    SnakeProbe probe = snake_probe();
    snake_put(probe.head_col, probe.head_row - 1, SNAKE_NOTE);
    snake_put(probe.head_col, probe.head_row - 2, SNAKE_NOTE);
    advance_steps(2);
    for (int i = 0; i < 3; i++) {
        gs_host_tap(GS_BTN_UP);
        advance_steps(1);
    }
    run_until_screen(SNAKE_OVER, 300);
    CHECK_EQUAL(SNAKE_OVER, snake_probe().screen);
    uint32_t score = snake_probe().score;
    CHECK(score >= 20u);
    struct stat info;
    CHECK(stat(save_path, &info) == 0);
    CHECK_EQUAL(SNAKE_SAVE_SIZE, info.st_size);
    open_game();
    SnakeProbe again = snake_probe();
    CHECK_EQUAL(score, again.best[SNAKE_WRAP]);
    CHECK_EQUAL(0u, again.best[SNAKE_CLASSIC]);
    CHECK_EQUAL(SNAKE_WRAP, again.mode);
}

static void a_damaged_save_is_ignored(void)
{
    FILE *file = fopen(save_path, "wb");
    CHECK(file != NULL);
    static const unsigned char junk[SNAKE_SAVE_SIZE] = {1, 2, 3, 4, 5};
    fwrite(junk, 1, sizeof junk, file);
    fclose(file);
    open_game();
    SnakeProbe probe = snake_probe();
    CHECK_EQUAL(0u, probe.best[SNAKE_CLASSIC]);
    CHECK_EQUAL(SNAKE_CLASSIC, probe.mode);
    remove(save_path);
}

static void same_input_gives_same_frames(void)
{
    start_mode(SNAKE_CLASSIC);
    gs_host_wheel(1);
    gs_host_frames(90);
    uint32_t first = screen_hash();
    start_mode(SNAKE_CLASSIC);
    gs_host_wheel(1);
    gs_host_frames(90);
    CHECK_EQUAL(first, screen_hash());
}

static void power_pauses_then_quits(void)
{
    start_mode(SNAKE_CLASSIC);
    CHECK(!gs_host_power());
    gs_host_frames(2);
    CHECK(gs_paused());
    SnakeProbe paused = snake_probe();
    gs_host_frames(30);
    CHECK_EQUAL(paused.head_row, snake_probe().head_row);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK(!gs_paused());
    CHECK(!gs_host_power());
    CHECK(gs_host_power());
    CHECK(gs_host_quit());
}

static void sleep_pauses_and_wake_repaints_the_field(void)
{
    start_mode(SNAKE_CLASSIC);
    SnakeProbe probe = snake_probe();
    GsColor neck = cell_centre(probe.head_col, probe.head_row + 1);
    gs_host_sleep();
    gs_host_frames(5);
    gs_host_wake();
    gs_host_frames(4);
    CHECK(gs_paused());
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(4);
    probe = snake_probe();
    CHECK(neck != snake_game.background);
    CHECK(cell_centre(probe.tail_col, probe.tail_row) != snake_game.background);
    CHECK(cell_centre(probe.head_col, probe.head_row + 1) != snake_game.background);
}

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-snake-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    snprintf(save_path, sizeof save_path, "%s/.echo/games/snake/save.bin", card);
    static const TestCase CASES[] = {
        TEST_CASE(title_shows_the_modes_and_the_wheel_picks_one),
        TEST_CASE(the_cable_starts_still_then_moves_up_one_cell_per_step),
        TEST_CASE(a_step_redraws_only_a_few_cells),
        TEST_CASE(wheel_turns_relative_to_the_cable),
        TEST_CASE(two_quick_turns_are_buffered_into_a_u_turn),
        TEST_CASE(wheel_bounce_and_overshoot_do_not_double_turn),
        TEST_CASE(notes_grow_the_cable_and_score),
        TEST_CASE(golden_record_and_shrink_pill),
        TEST_CASE(classic_walls_unplug_the_cable),
        TEST_CASE(running_into_the_cable_unplugs_it),
        TEST_CASE(the_tail_cell_is_free_to_enter),
        TEST_CASE(wrap_mode_comes_back_on_the_other_side),
        TEST_CASE(maze_mode_has_walls_and_clears_stages),
        TEST_CASE(maze_walls_unplug_the_cable),
        TEST_CASE(beat_mode_pulses_the_speed),
        TEST_CASE(boost_makes_the_cable_faster),
        TEST_CASE(game_over_saves_the_best_score_per_mode),
        TEST_CASE(a_damaged_save_is_ignored),
        TEST_CASE(same_input_gives_same_frames),
        TEST_CASE(power_pauses_then_quits),
        TEST_CASE(autopilot_plays_every_mode),
        TEST_CASE(sleep_pauses_and_wake_repaints_the_field),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

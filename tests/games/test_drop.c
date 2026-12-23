#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "board.h"
#include "check.h"
#include "drop.h"
#include "gs_host.h"

static char card[256];
static char save_path[512];

static void fill_rows(DropBoard *board, const char *const rows[DROP_ROWS])
{
    memset(board, 0, sizeof *board);
    for (int r = 0; r < DROP_ROWS; r++) {
        for (int c = 0; c < DROP_COLS && rows[r] != NULL && rows[r][c] != '\0'; c++) {
            char ch = rows[r][c];
            board->cell[r][c] = (uint8_t)(ch == '.' ? 0 : ch == 'B' ? DROP_BEAT : ch - '0');
        }
    }
}

static DropBoard board_from_bottom(const char *const *lines, int count)
{
    const char *rows[DROP_ROWS] = {NULL};
    for (int i = 0; i < count; i++) {
        rows[DROP_ROWS - count + i] = lines[i];
    }
    DropBoard board;
    fill_rows(&board, rows);
    return board;
}

static int marked(DropMarks marks)
{
    int count = 0;
    for (int r = 0; r < DROP_ROWS; r++) {
        for (int c = 0; c < DROP_COLS; c++) {
            count += marks[r][c] != 0;
        }
    }
    return count;
}

static void three_in_a_row_column_and_diagonal_match(void)
{
    static const char *const LINES[] = {
        "4......",
        "24.....",
        "254....",
        "2.54...",
        "1115...",
    };
    DropBoard board = board_from_bottom(LINES, 5);
    DropMarks marks = {{0}};
    int count = drop_mark_matches(&board, marks);
    CHECK_EQUAL(13, count);
    CHECK_EQUAL(13, marked(marks));
    CHECK(marks[16][0] && marks[16][1] && marks[16][2]);
    CHECK(marks[13][0] && marks[14][0] && marks[15][0]);
    CHECK(marks[12][0] && marks[13][1] && marks[14][2] && marks[15][3]);
    CHECK(marks[14][1] && marks[15][2] && marks[16][3]);
}

static void two_of_a_colour_and_beats_do_not_match(void)
{
    static const char *const LINES[] = {
        "B......",
        "B......",
        "B12....",
        "1212121",
    };
    DropBoard board = board_from_bottom(LINES, 4);
    DropMarks marks = {{0}};
    CHECK_EQUAL(0, drop_mark_matches(&board, marks));
    CHECK_EQUAL(0, marked(marks));
}

static void long_runs_and_crossing_lines_count_each_crate_once(void)
{
    static const char *const LINES[] = {
        "..3....",
        "..3....",
        "3333333",
    };
    DropBoard board = board_from_bottom(LINES, 3);
    DropMarks marks = {{0}};
    CHECK_EQUAL(9, drop_mark_matches(&board, marks));
}

static void gravity_drops_floating_crates_one_row_per_step(void)
{
    static const char *const LINES[] = {
        "1......",
        "2..5...",
        ".......",
        ".......",
        "3......",
    };
    DropBoard board = board_from_bottom(LINES, 5);
    CHECK(drop_fall_step(&board));
    CHECK_EQUAL(1, board.cell[13][0]);
    CHECK_EQUAL(2, board.cell[14][0]);
    CHECK_EQUAL(5, board.cell[14][3]);
    CHECK_EQUAL(0, board.cell[12][0]);
    CHECK_EQUAL(2, drop_settle(&board));
    CHECK_EQUAL(1, board.cell[14][0]);
    CHECK_EQUAL(2, board.cell[15][0]);
    CHECK_EQUAL(3, board.cell[16][0]);
    CHECK_EQUAL(5, board.cell[16][3]);
    CHECK(!drop_fall_step(&board));
}

static void clearing_and_gravity_make_a_chain(void)
{
    static const char *const LINES[] = {
        "2......",
        "1......",
        "1......",
        "122....",
    };
    DropBoard board = board_from_bottom(LINES, 4);
    DropMarks marks = {{0}};
    CHECK_EQUAL(3, drop_mark_matches(&board, marks));
    CHECK_EQUAL(3, drop_clear_marked(&board, marks));
    CHECK(drop_settle(&board) > 0);
    CHECK_EQUAL(2, board.cell[16][0]);
    DropMarks second = {{0}};
    CHECK_EQUAL(3, drop_mark_matches(&board, second));
}

static void a_beat_clears_every_crate_of_the_colour_below(void)
{
    static const char *const LINES[] = {
        "B......",
        "3...3..",
        "1.3..2.",
        "21313.3",
    };
    DropBoard board = board_from_bottom(LINES, 4);
    DropMarks marks = {{0}};
    CHECK_EQUAL(7, drop_mark_beats(&board, marks));
    CHECK(marks[13][0]);
    CHECK(marks[14][0] && marks[14][4] && marks[15][2] && marks[16][2] && marks[16][4] && marks[16][6]);
    CHECK(!marks[16][1] && !marks[15][5]);
}

static void a_beat_on_the_floor_takes_the_most_common_colour(void)
{
    static const char *const LINES[] = {
        "...4...",
        "...4...",
        "B..5.44",
    };
    DropBoard board = board_from_bottom(LINES, 3);
    DropMarks marks = {{0}};
    CHECK_EQUAL(5, drop_mark_beats(&board, marks));
    CHECK(!marks[16][3]);
}

static void pairs_turn_around_their_pivot_with_wall_kicks(void)
{
    DropBoard board = {{{0}}};
    DropPiece pair = {.size = 2, .cells = {1, 2}, .col = 3, .y = 64};
    int dx;
    int dy;
    for (int turn = 1; turn <= 4; turn++) {
        CHECK(drop_piece_rotate(&board, &pair));
        CHECK_EQUAL(turn & 3, pair.turn);
        CHECK_EQUAL(3, pair.col);
    }
    drop_piece_offset(&pair, 0, &dx, &dy);
    CHECK_EQUAL(0, dx);
    CHECK_EQUAL(-1, dy);
    pair.col = DROP_COLS - 1;
    CHECK(drop_piece_rotate(&board, &pair));
    CHECK_EQUAL(1, pair.turn);
    CHECK_EQUAL(DROP_COLS - 2, pair.col);
    drop_piece_offset(&pair, 0, &dx, &dy);
    CHECK_EQUAL(1, dx);
    CHECK_EQUAL(0, dy);
    pair = (DropPiece){.size = 2, .turn = 1, .cells = {1, 2}, .col = 2, .y = (DROP_ROWS - 1) * DROP_CELL};
    CHECK(drop_piece_rotate(&board, &pair));
    CHECK_EQUAL(2, pair.turn);
    CHECK_EQUAL((DROP_ROWS - 2) * DROP_CELL, pair.y);
}

static void a_boxed_in_pair_cannot_turn(void)
{
    static const char *const LINES[] = {
        "1.1....",
        "1.1....",
        "111....",
    };
    DropBoard board = board_from_bottom(LINES, 3);
    DropPiece pair = {.size = 2, .cells = {3, 4}, .col = 1, .y = (DROP_ROWS - 2) * DROP_CELL};
    board.cell[13][1] = 5;
    CHECK(drop_piece_fits(&board, &pair, 1, pair.y));
    CHECK(!drop_piece_rotate(&board, &pair));
    CHECK_EQUAL(0, pair.turn);
}

static void triples_cycle_their_colours(void)
{
    DropBoard board = {{{0}}};
    DropPiece triple = {.size = 3, .cells = {1, 2, 3}, .col = 0, .y = 0};
    CHECK(drop_piece_rotate(&board, &triple));
    CHECK_EQUAL(3, triple.cells[0]);
    CHECK_EQUAL(1, triple.cells[1]);
    CHECK_EQUAL(2, triple.cells[2]);
    CHECK(drop_piece_rotate(&board, &triple));
    CHECK(drop_piece_rotate(&board, &triple));
    CHECK_EQUAL(1, triple.cells[0]);
}

static void landing_and_locking_respect_the_stack(void)
{
    static const char *const LINES[] = {
        "...2...",
        "...1...",
    };
    DropBoard board = board_from_bottom(LINES, 2);
    DropPiece triple = {.size = 3, .cells = {4, 5, 6}, .col = 3, .y = -DROP_CELL + 5};
    CHECK_EQUAL((DROP_ROWS - 3) * DROP_CELL, drop_piece_landing(&board, &triple));
    CHECK(!drop_piece_fits(&board, &triple, 3, (DROP_ROWS - 3) * DROP_CELL + 1));
    triple.y = (int16_t)drop_piece_landing(&board, &triple);
    CHECK(drop_piece_lock(&board, &triple));
    CHECK_EQUAL(6, board.cell[DROP_ROWS - 3][3]);
    CHECK_EQUAL(4, board.cell[DROP_ROWS - 5][3]);
    DropPiece high = {.size = 3, .cells = {1, 1, 2}, .col = 0, .y = DROP_CELL};
    CHECK(!drop_piece_lock(&board, &high));
    CHECK_EQUAL(2, board.cell[1][0]);
    CHECK_EQUAL(1, board.cell[0][0]);
}

static void open_game(void)
{
    gs_host_open(&drop_game, "drop", card);
    gs_host_frames(4);
}

static void start_mode(int mode)
{
    open_game();
    if (mode != 0) {
        gs_host_wheel(mode);
        gs_host_frames(2);
    }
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

static void title_then_play_draws_only_what_moves(void)
{
    open_game();
    CHECK_EQUAL(DROP_MODE_TITLE, drop_info().mode);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(10);
    CHECK_EQUAL(DROP_MODE_PLAY, drop_info().mode);
    int most = 0;
    for (int i = 0; i < 30; i++) {
        gs_host_frames(1);
        int pixels = (int)gs_host_stats().frame_pixels;
        most = pixels > most ? pixels : most;
    }
    CHECK(most > 0);
    CHECK(most < GS_W * GS_H / 8);
}

static void the_wheel_moves_one_column_per_detent(void)
{
    start_mode(0);
    CHECK_EQUAL(3, drop_current()->col);
    gs_host_wheel(1);
    gs_host_frames(1);
    CHECK_EQUAL(4, drop_current()->col);
    gs_host_wheel(-3);
    gs_host_frames(1);
    CHECK_EQUAL(1, drop_current()->col);
    gs_host_wheel(-9);
    gs_host_frames(1);
    CHECK_EQUAL(0, drop_current()->col);
}

static void soft_drop_is_faster_and_hard_drop_locks_at_once(void)
{
    start_mode(0);
    int y0 = drop_current()->y;
    gs_host_frames(10);
    int normal = drop_current()->y - y0;
    gs_host_key(GS_BTN_DOWN, true);
    int y1 = drop_current()->y;
    gs_host_frames(10);
    gs_host_key(GS_BTN_DOWN, false);
    CHECK(drop_current()->y - y1 > normal * 4);
    uint32_t before = drop_info().score;
    CHECK(before > 0);
    DropPiece piece = *drop_current();
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(1);
    int filled = 0;
    for (int r = 0; r < DROP_ROWS; r++) {
        for (int c = 0; c < DROP_COLS; c++) {
            filled += drop_board()->cell[r][c] != 0;
        }
    }
    CHECK_EQUAL(piece.size, filled);
    CHECK(drop_board()->cell[DROP_ROWS - 1][piece.col] != 0);
    CHECK(drop_info().score > before);
}

static void a_landing_piece_starts_a_scored_chain(void)
{
    start_mode(0);
    static const char *const LINES[] = {
        ".2.....",
        ".2.....",
        ".11....",
        "324....",
    };
    *drop_board() = board_from_bottom(LINES, 4);
    *drop_current() = (DropPiece){.size = 3, .cells = {4, 5, 1}, .col = 0, .y = -DROP_CELL};
    gs_host_tap(GS_BTN_UP);
    for (int i = 0; i < 200 && drop_info().phase != DROP_PHASE_FALL; i++) {
        gs_host_frames(1);
    }
    DropInfo info = drop_info();
    CHECK_EQUAL(2, info.max_chain);
    CHECK_EQUAL(6, info.cleared);
    CHECK(info.score >= 30 + 60);
    CHECK_EQUAL(0, drop_board()->cell[16][1]);
    CHECK_EQUAL(3, drop_board()->cell[16][0]);
    CHECK_EQUAL(5, drop_board()->cell[15][0]);
    CHECK_EQUAL(4, drop_board()->cell[16][2]);
}

static void a_beat_piece_clears_its_colour(void)
{
    start_mode(0);
    static const char *const LINES[] = {
        ".5.....",
        ".4.5...",
        "24.4.45",
    };
    *drop_board() = board_from_bottom(LINES, 3);
    *drop_current() = (DropPiece){.size = 2, .cells = {2, DROP_BEAT}, .col = 1, .y = -DROP_CELL};
    gs_host_tap(GS_BTN_UP);
    for (int i = 0; i < 200 && drop_info().phase != DROP_PHASE_FALL; i++) {
        gs_host_frames(1);
    }
    int fives = 0;
    int fours = 0;
    for (int r = 0; r < DROP_ROWS; r++) {
        for (int c = 0; c < DROP_COLS; c++) {
            fives += drop_board()->cell[r][c] == 5;
            fours += drop_board()->cell[r][c] == 4;
        }
    }
    CHECK_EQUAL(0, fives);
    CHECK_EQUAL(4, fours);
    CHECK(drop_info().cleared >= 4);
}

static void stacking_one_column_ends_the_game_and_saves(void)
{
    remove(save_path);
    start_mode(0);
    for (int i = 0; i < 400 && drop_info().mode == DROP_MODE_PLAY; i++) {
        if (drop_info().phase == DROP_PHASE_FALL) {
            gs_host_tap(GS_BTN_UP);
        }
        gs_host_frames(1);
    }
    gs_host_frames(60);
    DropInfo info = drop_info();
    CHECK_EQUAL(DROP_MODE_OVER, info.mode);
    CHECK(info.score > 0);
    CHECK_EQUAL(info.score, info.best[DROP_CLASSIC]);
    CHECK(info.new_best);
    struct stat status;
    CHECK(stat(save_path, &status) == 0);
    CHECK_EQUAL(DROP_SAVE_BYTES, status.st_size);
    DropSave save;
    FILE *file = fopen(save_path, "rb");
    CHECK(file != NULL);
    CHECK_EQUAL(1, fread(&save, sizeof save, 1, file));
    fclose(file);
    CHECK_EQUAL(DROP_SAVE_MAGIC, save.magic);
    CHECK_EQUAL(info.score, save.best[DROP_CLASSIC]);
    CHECK_EQUAL(1, save.games);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(4);
    CHECK_EQUAL(DROP_MODE_TITLE, drop_info().mode);
    open_game();
    CHECK_EQUAL(info.score, drop_info().best[DROP_CLASSIC]);
}

static void a_lower_score_keeps_the_best(void)
{
    FILE *file = fopen(save_path, "wb");
    CHECK(file != NULL);
    DropSave save = {.magic = DROP_SAVE_MAGIC, .version = 1, .games = 4, .best = {999999, 77}};
    fwrite(&save, sizeof save, 1, file);
    fclose(file);
    start_mode(0);
    for (int i = 0; i < 400 && drop_info().mode == DROP_MODE_PLAY; i++) {
        if (drop_info().phase == DROP_PHASE_FALL) {
            gs_host_tap(GS_BTN_UP);
        }
        gs_host_frames(1);
    }
    gs_host_frames(60);
    CHECK_EQUAL(DROP_MODE_OVER, drop_info().mode);
    CHECK(!drop_info().new_best);
    CHECK_EQUAL(999999, drop_info().best[DROP_CLASSIC]);
    CHECK_EQUAL(77, drop_info().best[DROP_COUNTDOWN]);
    file = fopen(save_path, "rb");
    CHECK_EQUAL(1, fread(&save, sizeof save, 1, file));
    fclose(file);
    CHECK_EQUAL(5, save.games);
}

static void countdown_stops_after_two_minutes(void)
{
    remove(save_path);
    start_mode(1);
    CHECK_EQUAL(DROP_COUNTDOWN, drop_info().game_mode);
    for (int i = 0; i < DROP_COUNTDOWN_FRAMES - 30; i++) {
        if (i % 300 == 0) {
            memset(drop_board(), 0, sizeof(DropBoard));
        }
        gs_host_frames(1);
    }
    CHECK_EQUAL(DROP_MODE_PLAY, drop_info().mode);
    CHECK(drop_info().time_left <= 30);
    gs_host_frames(120);
    CHECK_EQUAL(DROP_MODE_OVER, drop_info().mode);
    CHECK_EQUAL(0, drop_info().time_left);
}

static void same_input_gives_same_frames(void)
{
    start_mode(0);
    gs_host_wheel(2);
    gs_host_frames(60);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(30);
    uint32_t first = screen_hash();
    start_mode(0);
    gs_host_wheel(2);
    gs_host_frames(60);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(30);
    CHECK_EQUAL(first, screen_hash());
}

static void power_pauses_then_quits(void)
{
    start_mode(0);
    gs_host_frames(5);
    CHECK(!gs_host_power());
    gs_host_frames(2);
    CHECK(gs_paused());
    int y = drop_current()->y;
    gs_host_frames(30);
    CHECK_EQUAL(y, drop_current()->y);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK(!gs_paused());
    CHECK(!gs_host_power());
    CHECK(gs_host_power());
    CHECK(gs_host_quit());
}

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-drop-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    snprintf(save_path, sizeof save_path, "%s/.echo/games/drop/save.bin", card);
    static const TestCase CASES[] = {
        TEST_CASE(three_in_a_row_column_and_diagonal_match),
        TEST_CASE(two_of_a_colour_and_beats_do_not_match),
        TEST_CASE(long_runs_and_crossing_lines_count_each_crate_once),
        TEST_CASE(gravity_drops_floating_crates_one_row_per_step),
        TEST_CASE(clearing_and_gravity_make_a_chain),
        TEST_CASE(a_beat_clears_every_crate_of_the_colour_below),
        TEST_CASE(a_beat_on_the_floor_takes_the_most_common_colour),
        TEST_CASE(pairs_turn_around_their_pivot_with_wall_kicks),
        TEST_CASE(a_boxed_in_pair_cannot_turn),
        TEST_CASE(triples_cycle_their_colours),
        TEST_CASE(landing_and_locking_respect_the_stack),
        TEST_CASE(title_then_play_draws_only_what_moves),
        TEST_CASE(the_wheel_moves_one_column_per_detent),
        TEST_CASE(soft_drop_is_faster_and_hard_drop_locks_at_once),
        TEST_CASE(a_landing_piece_starts_a_scored_chain),
        TEST_CASE(a_beat_piece_clears_its_colour),
        TEST_CASE(stacking_one_column_ends_the_game_and_saves),
        TEST_CASE(a_lower_score_keeps_the_best),
        TEST_CASE(countdown_stops_after_two_minutes),
        TEST_CASE(same_input_gives_same_frames),
        TEST_CASE(power_pauses_then_quits),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

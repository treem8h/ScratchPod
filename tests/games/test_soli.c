#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "gs_host.h"
#include "klondike.h"
#include "soli.h"

static char card_dir[256];
static char save_path[512];

static uint8_t parse(const char *code)
{
    static const char RANKS[] = "A23456789TJQK";
    static const char SUITS[] = "HDCS";
    char rank = code[0] >= 'a' ? (char)(code[0] - 'a' + 'A') : code[0];
    char suit = code[1] >= 'a' ? (char)(code[1] - 'a' + 'A') : code[1];
    int r = (int)(strchr(RANKS, rank) - RANKS) + 1;
    int s = (int)(strchr(SUITS, suit) - SUITS);
    return k_card(r, s, code[2] != '-');
}

static void put(KGame *game, int pile, const char *cards)
{
    game->b.n[pile] = 0;
    for (const char *at = cards; *at != '\0';) {
        while (*at == ' ') {
            at++;
        }
        if (*at == '\0') {
            break;
        }
        game->b.c[pile][game->b.n[pile]++] = parse(at);
        at += 2;
        if (*at == '-') {
            at++;
        }
    }
}

static bool same_board(const KBoard *a, const KBoard *b)
{
    for (int p = 0; p < K_PILES; p++) {
        if (a->n[p] != b->n[p] || memcmp(a->c[p], b->c[p], a->n[p]) != 0) {
            return false;
        }
    }
    return true;
}

static void empty_game(KGame *game, uint8_t draw)
{
    memset(game, 0, sizeof *game);
    game->draw = draw;
}

static void fill_foundation(KGame *game, int suit, int count)
{
    int pile = K_FOUND + suit;
    game->b.n[pile] = (uint8_t)count;
    for (int i = 0; i < count; i++) {
        game->b.c[pile][i] = k_card(i + 1, suit, true);
    }
}

static void deal_gives_a_full_klondike_layout(void)
{
    static KGame game;
    k_deal(&game, 1, 1234);
    CHECK(k_valid(&game));
    CHECK_EQUAL(24, game.b.n[K_STOCK]);
    CHECK_EQUAL(0, game.b.n[K_WASTE]);
    for (int col = 0; col < 7; col++) {
        int pile = K_TAB + col;
        CHECK_EQUAL(col + 1, game.b.n[pile]);
        for (int i = 0; i < col + 1; i++) {
            CHECK_EQUAL(i == col, k_up(game.b.c[pile][i]));
        }
    }
    static KGame other;
    k_deal(&other, 3, 1234);
    CHECK(same_board(&game.b, &other.b));
    CHECK_EQUAL(3, other.draw);
    k_deal(&other, 1, 99);
    CHECK(!same_board(&game.b, &other.b));
}

static void tableau_rules(void)
{
    static KGame game;
    empty_game(&game, 1);
    put(&game, K_TAB + 0, "9C- 8H 7S");
    put(&game, K_TAB + 1, "QD");
    put(&game, K_TAB + 2, "");
    put(&game, K_TAB + 3, "9S 8D");
    put(&game, K_WASTE, "KC JS");
    put(&game, K_TAB + 4, "9H");
    const KBoard *b = &game.b;
    CHECK_EQUAL(2, k_run(b, K_TAB + 0));
    CHECK_EQUAL(2, k_run(b, K_TAB + 3));
    CHECK_EQUAL(1, k_run(b, K_WASTE));
    CHECK_EQUAL(0, k_run(b, K_STOCK));
    CHECK(k_can_drop(b, K_WASTE, 1, K_TAB + 1));
    CHECK(!k_can_drop(b, K_WASTE, 1, K_TAB + 2));
    CHECK(!k_can_drop(b, K_WASTE, 2, K_TAB + 1));
    CHECK(k_can_drop(b, K_TAB + 0, 1, K_TAB + 3));
    CHECK(!k_can_drop(b, K_TAB + 3, 1, K_TAB + 0));
    CHECK(!k_can_drop(b, K_TAB + 0, 3, K_TAB + 1));
    CHECK(!k_can_drop(b, K_TAB + 3, 2, K_TAB + 4));
    CHECK(!k_can_drop(b, K_TAB + 4, 1, K_TAB + 4));
    CHECK(!k_can_drop(b, K_TAB + 1, 1, K_WASTE));
    CHECK(!k_can_drop(b, K_TAB + 1, 1, K_STOCK));
    put(&game, K_TAB + 5, "9C");
    CHECK(k_can_drop(b, K_TAB + 0, 2, K_TAB + 5));
    CHECK(k_can_drop(b, K_TAB + 3, 1, K_TAB + 5));
    CHECK(!k_can_drop(b, K_TAB + 3, 1, K_TAB + 4));
    put(&game, K_TAB + 6, "KH");
    CHECK(k_can_drop(b, K_TAB + 6, 1, K_TAB + 2));
    put(&game, K_TAB + 6, "4H- KH");
    CHECK(k_can_drop(b, K_TAB + 6, 1, K_TAB + 2));
}

static void foundation_rules(void)
{
    static KGame game;
    empty_game(&game, 1);
    put(&game, K_TAB + 0, "AH");
    put(&game, K_TAB + 1, "2H");
    put(&game, K_TAB + 2, "AS");
    put(&game, K_WASTE, "3H");
    const KBoard *b = &game.b;
    CHECK(k_can_drop(b, K_TAB + 0, 1, K_FOUND + K_HEARTS));
    CHECK(!k_can_drop(b, K_TAB + 0, 1, K_FOUND + K_SPADES));
    CHECK(!k_can_drop(b, K_TAB + 1, 1, K_FOUND + K_HEARTS));
    CHECK_EQUAL(K_FOUND + K_HEARTS, k_foundation_for(b, K_TAB + 0));
    CHECK_EQUAL(-1, k_foundation_for(b, K_TAB + 1));
    int from = -1;
    CHECK(k_next_home(b, &from));
    CHECK(from == K_TAB + 0 || from == K_TAB + 2);
    CHECK(k_move(&game, K_TAB + 0, 1, K_FOUND + K_HEARTS, NULL));
    CHECK(k_move(&game, K_TAB + 1, 1, K_FOUND + K_HEARTS, NULL));
    CHECK(k_move(&game, K_WASTE, 1, K_FOUND + K_HEARTS, NULL));
    CHECK_EQUAL(3, b->n[K_FOUND + K_HEARTS]);
    CHECK(k_can_drop(b, K_FOUND + K_HEARTS, 1, K_TAB + 3) == false);
    put(&game, K_TAB + 3, "4C");
    CHECK(k_can_drop(b, K_FOUND + K_HEARTS, 1, K_TAB + 3));
    CHECK_EQUAL(3, game.moves);
}

static void move_flips_and_undo_restores(void)
{
    static KGame game;
    empty_game(&game, 1);
    put(&game, K_TAB + 0, "4D- 9C- 8H 7S");
    put(&game, K_TAB + 1, "9S");
    put(&game, K_TAB + 2, "");
    KMove move;
    CHECK(!k_move(&game, K_TAB + 0, 3, K_TAB + 1, &move));
    CHECK(k_move(&game, K_TAB + 0, 2, K_TAB + 1, &move));
    CHECK_EQUAL(KM_FLIP, move.flags);
    CHECK_EQUAL(2, game.b.n[K_TAB + 0]);
    CHECK(k_up(game.b.c[K_TAB + 0][1]));
    CHECK_EQUAL(3, game.b.n[K_TAB + 1]);
    CHECK_EQUAL(1, game.moves);
    KMove undone;
    CHECK(k_undo(&game, &undone));
    CHECK_EQUAL(K_TAB + 0, undone.from);
    CHECK_EQUAL(4, game.b.n[K_TAB + 0]);
    CHECK(!k_up(game.b.c[K_TAB + 0][1]));
    CHECK_EQUAL(parse("8H"), game.b.c[K_TAB + 0][2]);
    CHECK_EQUAL(parse("7S"), game.b.c[K_TAB + 0][3]);
    CHECK_EQUAL(1, game.b.n[K_TAB + 1]);
    CHECK_EQUAL(0, game.moves);
    CHECK(!k_undo(&game, &undone));
}

static void draw_one_three_and_recycle(void)
{
    static KGame game;
    static KGame before;
    for (uint8_t draw = 1; draw <= 3; draw = (uint8_t)(draw + 2)) {
        k_deal(&game, draw, 77);
        before = game;
        int draws = 0;
        KMove move;
        while (game.b.n[K_STOCK] > 0) {
            CHECK(k_draw(&game, &move));
            CHECK_EQUAL(KM_DRAW, move.flags);
            CHECK(move.count == draw || game.b.n[K_STOCK] == 0);
            CHECK(k_up(k_top(&game.b, K_WASTE)));
            draws++;
        }
        CHECK_EQUAL(draw == 1 ? 24 : 8, draws);
        CHECK_EQUAL(24, game.b.n[K_WASTE]);
        CHECK_EQUAL(before.b.c[K_STOCK][23] & 0x3F, game.b.c[K_WASTE][0] & 0x3F);
        CHECK(k_draw(&game, &move));
        CHECK_EQUAL(KM_RECYCLE, move.flags);
        CHECK_EQUAL(24, game.b.n[K_STOCK]);
        CHECK(same_board(&game.b, &before.b));
        while (k_undo(&game, NULL)) {
        }
        CHECK(same_board(&game.b, &before.b));
        CHECK_EQUAL(0, game.moves);
    }
    empty_game(&game, 1);
    put(&game, K_TAB, "KH");
    CHECK(!k_draw(&game, NULL));
}

static void history_keeps_the_latest_moves(void)
{
    static KGame game;
    k_deal(&game, 1, 5);
    for (int i = 0; i < K_HISTORY + 30; i++) {
        CHECK(k_draw(&game, NULL));
    }
    CHECK_EQUAL(K_HISTORY, game.history_len);
    CHECK_EQUAL(K_HISTORY + 30, game.moves);
    int undone = 0;
    while (k_undo(&game, NULL)) {
        undone++;
    }
    CHECK_EQUAL(K_HISTORY, undone);
    CHECK(k_valid(&game));
}

static void build_near_win(KGame *game, bool hide_one)
{
    empty_game(game, 1);
    for (int s = 0; s < 4; s++) {
        fill_foundation(game, s, 10);
    }
    put(game, K_TAB + 0, "KH QS JH");
    put(game, K_TAB + 1, "KS QH JS");
    put(game, K_TAB + 2, "KD QC");
    put(game, K_WASTE, "JD");
    if (hide_one) {
        put(game, K_TAB + 3, "KC");
        put(game, K_TAB + 4, "QD- JC");
    } else {
        put(game, K_TAB + 3, "KC QD");
        put(game, K_STOCK, "JC-");
    }
}

static void win_and_auto_finish(void)
{
    static KGame game;
    empty_game(&game, 1);
    for (int s = 0; s < 4; s++) {
        fill_foundation(&game, s, 13);
    }
    CHECK(k_won(&game.b));
    game.b.n[K_FOUND]--;
    CHECK(!k_won(&game.b));
    build_near_win(&game, false);
    CHECK(k_valid(&game));
    CHECK(k_all_up(&game.b));
    CHECK(k_auto_finishes(&game));
    build_near_win(&game, true);
    CHECK(k_valid(&game));
    CHECK(!k_all_up(&game.b));
    CHECK(!k_auto_finishes(&game));
    empty_game(&game, 3);
    for (int s = 0; s < 4; s++) {
        fill_foundation(&game, s, 12);
    }
    put(&game, K_STOCK, "KH- KD- KC- KS-");
    CHECK(k_auto_finishes(&game));
}

static void valid_rejects_broken_saves(void)
{
    static KGame game;
    k_deal(&game, 1, 3);
    CHECK(k_valid(&game));
    game.b.c[K_TAB + 6][0] = game.b.c[K_TAB + 5][0];
    CHECK(!k_valid(&game));
    k_deal(&game, 1, 3);
    game.draw = 2;
    CHECK(!k_valid(&game));
    k_deal(&game, 1, 3);
    game.b.n[K_STOCK] = 30;
    CHECK(!k_valid(&game));
    k_deal(&game, 1, 3);
    game.b.n[K_STOCK]--;
    CHECK(!k_valid(&game));
}

static void open_game(void)
{
    gs_host_open(&soli_game, "soli", card_dir);
    gs_host_frames(60);
}

static void fresh_card(void)
{
    remove(save_path);
}

static int cursor_pile(void)
{
    int pile;
    int depth;
    bool holding;
    soli_cursor(&pile, &depth, &holding);
    return pile;
}

static bool holding_now(void)
{
    int pile;
    int depth;
    bool holding;
    soli_cursor(&pile, &depth, &holding);
    return holding;
}

static void turn_to(int pile)
{
    for (int i = 0; i < 40 && cursor_pile() != pile; i++) {
        gs_host_wheel(1);
        gs_host_frames(1);
    }
    CHECK_EQUAL(pile, cursor_pile());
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

static void opening_deals_and_paints_the_table(void)
{
    fresh_card();
    open_game();
    const KGame *game = soli_state();
    CHECK(k_valid(game));
    CHECK_EQUAL(24, game->b.n[K_STOCK]);
    CHECK_EQUAL(GS_RGB(24, 105, 65), gs_host_pixel(100, 160));
    CHECK_EQUAL(GS_RGB(250, 249, 244), gs_host_pixel(6 + 15, 74 + 36));
    CHECK_EQUAL(GS_RGB(250, 249, 244), gs_host_pixel(6 + 33 * 6 + 15, 74 + 6 * 4 + 36));
    CHECK_EQUAL(K_STOCK, cursor_pile());
}

static void wheel_moves_cursor_with_small_redraws(void)
{
    fresh_card();
    open_game();
    gs_host_wheel(1);
    gs_host_frames(1);
    CHECK(gs_host_stats().frame_pixels < GS_W * GS_H / 8);
    CHECK(cursor_pile() != K_STOCK);
    gs_host_wheel(1);
    gs_host_frames(1);
    CHECK(gs_host_stats().frame_pixels < GS_W * GS_H / 8);
    gs_host_frames(1);
    CHECK(gs_host_stats().frame_pixels < GS_W * GS_H / 10);
}

static void ok_on_stock_draws_and_undo_puts_back(void)
{
    fresh_card();
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(10);
    const KGame *game = soli_state();
    CHECK_EQUAL(23, game->b.n[K_STOCK]);
    CHECK_EQUAL(1, game->b.n[K_WASTE]);
    CHECK_EQUAL(1, game->moves);
    gs_host_tap(GS_BTN_DOWN);
    gs_host_frames(10);
    CHECK_EQUAL(24, game->b.n[K_STOCK]);
    CHECK_EQUAL(0, game->b.n[K_WASTE]);
    CHECK_EQUAL(0, game->moves);
}

static void pick_and_drop_with_the_wheel(void)
{
    fresh_card();
    open_game();
    static KGame game;
    empty_game(&game, 1);
    put(&game, K_STOCK, "2C-");
    put(&game, K_TAB + 0, "5S- 9S 8H");
    put(&game, K_TAB + 1, "3C");
    put(&game, K_TAB + 2, "TD");
    put(&game, K_TAB + 3, "TH");
    soli_set_game(&game);
    gs_host_frames(4);
    turn_to(K_TAB + 0);
    gs_host_wheel(1);
    gs_host_frames(1);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK(holding_now());
    int first_target = cursor_pile();
    CHECK(first_target == K_TAB + 2 || first_target == K_TAB + 3);
    gs_host_wheel(1);
    gs_host_frames(1);
    CHECK(cursor_pile() != first_target);
    CHECK(cursor_pile() == K_TAB + 2 || cursor_pile() == K_TAB + 3 || cursor_pile() == K_TAB + 0);
    turn_to(K_TAB + 3);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(12);
    const KGame *now = soli_state();
    CHECK(!holding_now());
    CHECK_EQUAL(3, now->b.n[K_TAB + 3]);
    CHECK_EQUAL(1, now->b.n[K_TAB + 0]);
    CHECK(k_up(now->b.c[K_TAB + 0][0]));
    CHECK_EQUAL(K_TAB + 0, cursor_pile());
    gs_host_tap(GS_BTN_DOWN);
    gs_host_frames(12);
    CHECK_EQUAL(3, now->b.n[K_TAB + 0]);
    CHECK(!k_up(now->b.c[K_TAB + 0][0]));
    CHECK_EQUAL(1, now->b.n[K_TAB + 3]);
}

static void vol_up_sends_cards_home(void)
{
    fresh_card();
    open_game();
    static KGame game;
    empty_game(&game, 1);
    put(&game, K_TAB + 0, "KD 2S");
    put(&game, K_TAB + 1, "AS");
    put(&game, K_WASTE, "QH");
    put(&game, K_STOCK, "");
    fill_foundation(&game, K_HEARTS, 0);
    soli_set_game(&game);
    gs_host_frames(2);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(10);
    const KGame *now = soli_state();
    CHECK_EQUAL(1, now->b.n[K_FOUND + K_SPADES]);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(10);
    CHECK_EQUAL(2, now->b.n[K_FOUND + K_SPADES]);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(10);
    CHECK_EQUAL(2, now->b.n[K_FOUND + K_SPADES]);
    CHECK_EQUAL(2, now->moves);
}

static void auto_finish_wins_and_counts(void)
{
    fresh_card();
    open_game();
    uint32_t wins = soli_wins();
    static KGame game;
    build_near_win(&game, true);
    soli_set_game(&game);
    gs_host_frames(2);
    CHECK(!soli_autoplay());
    turn_to(K_TAB + 4);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(3);
    CHECK(soli_autoplay() || soli_won());
    gs_host_frames(200);
    CHECK(soli_won());
    CHECK(k_won(&soli_state()->b));
    CHECK_EQUAL(wins + 1, soli_wins());
    struct stat info;
    CHECK(stat(save_path, &info) == 0);
    CHECK_EQUAL(GS_RGB(255, 206, 30), gs_host_pixel(21, 97));
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(60);
    CHECK(!soli_won());
    CHECK_EQUAL(24, soli_state()->b.n[K_STOCK]);
}

static void leaving_saves_and_reopening_resumes(void)
{
    fresh_card();
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(10);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(10);
    static KGame before;
    before = *soli_state();
    CHECK_EQUAL(2, before.moves);
    CHECK(!gs_host_power());
    gs_host_frames(2);
    CHECK(gs_host_power());
    CHECK(gs_host_quit());
    struct stat info;
    CHECK(stat(save_path, &info) == 0);
    off_t size = info.st_size;
    CHECK(size > 1000);
    open_game();
    const KGame *after = soli_state();
    CHECK(same_board(&before.b, &after->b));
    CHECK_EQUAL(2, after->moves);
    CHECK_EQUAL(2, after->history_len);
    gs_host_tap(GS_BTN_DOWN);
    gs_host_frames(10);
    CHECK_EQUAL(1, after->moves);
    gs_host_close();
    CHECK(stat(save_path, &info) == 0);
    CHECK_EQUAL(size, info.st_size);
    FILE *file = fopen(save_path, "r+b");
    CHECK(file != NULL);
    if (file != NULL) {
        fseek(file, 200, SEEK_SET);
        fputc(0x5A, file);
        fclose(file);
    }
    open_game();
    CHECK_EQUAL(0, soli_state()->moves);
    CHECK_EQUAL(24, soli_state()->b.n[K_STOCK]);
}

static void sleep_saves_and_wake_repaints(void)
{
    fresh_card();
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(10);
    uint32_t before = screen_hash();
    gs_host_sleep();
    struct stat info;
    CHECK(stat(save_path, &info) == 0);
    gs_host_wake();
    gs_host_frames(4);
    CHECK_EQUAL(before, screen_hash());
}

static void menu_starts_a_new_game_with_draw_three(void)
{
    fresh_card();
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(10);
    CHECK(!gs_host_power());
    gs_host_frames(2);
    gs_host_wheel(2);
    gs_host_frames(1);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK_EQUAL(1, soli_state()->draw);
    gs_host_wheel(-1);
    gs_host_frames(1);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(60);
    CHECK_EQUAL(3, soli_state()->draw);
    CHECK_EQUAL(0, soli_state()->moves);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(10);
    CHECK_EQUAL(3, soli_state()->b.n[K_WASTE]);
}

static void same_input_gives_same_frames(void)
{
    fresh_card();
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_wheel(5);
    gs_host_frames(30);
    uint32_t first = screen_hash();
    fresh_card();
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_wheel(5);
    gs_host_frames(30);
    CHECK_EQUAL(first, screen_hash());
}

static void random_play_keeps_the_board_valid(void)
{
    fresh_card();
    open_game();
    static const uint8_t KEYS[4] = {GS_BTN_OK, GS_BTN_OK, GS_BTN_UP, GS_BTN_DOWN};
    uint32_t x = 12345;
    for (int i = 0; i < 1500; i++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        if (x % 3 == 0) {
            gs_host_tap(KEYS[(x >> 8) % 4]);
        } else {
            gs_host_wheel((int32_t)((x >> 4) % 5) - 2);
        }
        gs_host_frames(1 + (int)((x >> 12) % 3));
        if (soli_won()) {
            gs_host_tap(GS_BTN_OK);
        }
        CHECK(k_valid(soli_state()));
    }
}

int main(void)
{
    snprintf(card_dir, sizeof card_dir, "/tmp/gs-test-soli-XXXXXX");
    if (mkdtemp(card_dir) == NULL) {
        return 1;
    }
    char folder[400];
    static const char *const PARTS[3] = {"/.echo", "/games", "/soli"};
    snprintf(folder, sizeof folder, "%s", card_dir);
    for (int i = 0; i < 3; i++) {
        strncat(folder, PARTS[i], sizeof folder - strlen(folder) - 1);
        mkdir(folder, 0755);
    }
    snprintf(save_path, sizeof save_path, "%s/save.bin", folder);
    static const TestCase CASES[] = {
        TEST_CASE(deal_gives_a_full_klondike_layout),
        TEST_CASE(tableau_rules),
        TEST_CASE(foundation_rules),
        TEST_CASE(move_flips_and_undo_restores),
        TEST_CASE(draw_one_three_and_recycle),
        TEST_CASE(history_keeps_the_latest_moves),
        TEST_CASE(win_and_auto_finish),
        TEST_CASE(valid_rejects_broken_saves),
        TEST_CASE(opening_deals_and_paints_the_table),
        TEST_CASE(wheel_moves_cursor_with_small_redraws),
        TEST_CASE(ok_on_stock_draws_and_undo_puts_back),
        TEST_CASE(pick_and_drop_with_the_wheel),
        TEST_CASE(vol_up_sends_cards_home),
        TEST_CASE(auto_finish_wins_and_counts),
        TEST_CASE(leaving_saves_and_reopening_resumes),
        TEST_CASE(sleep_saves_and_wake_repaints),
        TEST_CASE(menu_starts_a_new_game_with_draw_three),
        TEST_CASE(same_input_gives_same_frames),
        TEST_CASE(random_play_keeps_the_board_valid),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

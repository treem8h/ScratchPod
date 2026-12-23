#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "gs_host.h"
#include "quiz.h"

static char card[256];
static char save_path[512];
static unsigned char bank[200000];
static long bank_size;

static uint32_t u32_at(long offset)
{
    return (uint32_t)bank[offset] | ((uint32_t)bank[offset + 1] << 8) | ((uint32_t)bank[offset + 2] << 16) |
           ((uint32_t)bank[offset + 3] << 24);
}

static uint16_t u16_at(long offset)
{
    return (uint16_t)(bank[offset] | (bank[offset + 1] << 8));
}

static void copy_bank_to_card(void)
{
    char source[512];
    const char *file = __FILE__;
    const char *cut = strstr(file, "tests/games/test_quiz.c");
    snprintf(source, sizeof source, "%.*ssrc/games/quiz/sd/domande.bin", (int)(cut != NULL ? cut - file : 0), file);
    FILE *in = fopen(source, "rb");
    if (in == NULL) {
        fprintf(stderr, "cannot open %s\n", source);
        exit(1);
    }
    bank_size = (long)fread(bank, 1, sizeof bank, in);
    fclose(in);
    char folder[512];
    snprintf(folder, sizeof folder, "%s/.echo", card);
    mkdir(folder, 0755);
    snprintf(folder, sizeof folder, "%s/.echo/games", card);
    mkdir(folder, 0755);
    snprintf(folder, sizeof folder, "%s/.echo/games/quiz", card);
    mkdir(folder, 0755);
    char target[600];
    snprintf(target, sizeof target, "%s/domande.bin", folder);
    FILE *out = fopen(target, "wb");
    fwrite(bank, 1, (size_t)bank_size, out);
    fclose(out);
    snprintf(save_path, sizeof save_path, "%s/save.bin", folder);
}

static void open_game(void)
{
    gs_host_open(&quiz_game, "quiz", card);
    gs_host_frames(4);
}

static void fresh_game(void)
{
    remove(save_path);
    open_game();
}

static bool run_until(QuizScreen screen, int limit)
{
    for (int i = 0; i < limit; i++) {
        if (quiz_state()->screen == screen) {
            return true;
        }
        gs_host_frames(1);
    }
    return quiz_state()->screen == screen;
}

static void choose_menu(int item)
{
    gs_host_wheel(item - quiz_state()->cursor);
    gs_host_frames(1);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(1);
}

static void spin(void)
{
    CHECK(run_until(QUIZ_SPIN, 10));
    gs_host_tap(GS_BTN_OK);
    CHECK(run_until(QUIZ_QUESTION, 600));
    gs_host_frames(2);
}

static void reply(bool right)
{
    QuizState *quiz = quiz_state();
    int target = quiz_correct_slot();
    if (!right) {
        target = (target + 1) % 4;
    }
    gs_host_wheel(target - quiz->selected);
    gs_host_frames(1);
    CHECK_EQUAL(target, quiz->selected);
    gs_host_tap(GS_BTN_OK);
    CHECK(run_until(QUIZ_REVEAL, 3));
    CHECK_EQUAL(right, quiz->right);
}

static void next(void)
{
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
}

static bool drawable(uint32_t code)
{
    return (code >= 32 && code <= 126) || (code >= 160 && code <= 255 && code != 173);
}

static void bank_is_packed_for_the_game(void)
{
    CHECK(bank_size > 44);
    CHECK(memcmp(bank, "QZIT", 4) == 0);
    CHECK_EQUAL(1, u16_at(4));
    int count = u16_at(6);
    CHECK_EQUAL(600, count);
    long meta = (long)u32_at(12);
    long index = (long)u32_at(16);
    int total = 0;
    for (int cat = 0; cat < QUIZ_CATEGORIES; cat++) {
        int first = u16_at(20 + 2 * cat);
        int size = u16_at(32 + 2 * cat);
        CHECK_EQUAL(total, first);
        CHECK_EQUAL(100, size);
        int per_level[3] = {0, 0, 0};
        for (int i = first; i < first + size; i++) {
            CHECK_EQUAL(cat, bank[meta + i] >> 4);
            per_level[bank[meta + i] & 15]++;
        }
        CHECK_EQUAL(40, per_level[0]);
        CHECK_EQUAL(40, per_level[1]);
        CHECK_EQUAL(20, per_level[2]);
        total += size;
    }
    CHECK_EQUAL(bank_size, (long)u32_at(index + 4L * count));
    for (int i = 0; i < count; i++) {
        long start = (long)u32_at(index + 4L * i);
        long end = (long)u32_at(index + 4L * i + 4);
        CHECK(end > start && end - start <= QUIZ_RECORD_MAX);
        int strings = 0;
        for (long p = start; p < end;) {
            uint32_t code = bank[p];
            int extra = code < 0x80 ? 0 : code < 0xE0 ? 1 : code < 0xF0 ? 2 : 3;
            if (code == 0) {
                strings++;
                p++;
                continue;
            }
            code &= extra == 0 ? 0x7F : extra == 1 ? 0x1F : extra == 2 ? 0x0F : 0x07;
            for (int k = 1; k <= extra; k++) {
                CHECK((bank[p + k] & 0xC0) == 0x80);
                code = (code << 6) | (bank[p + k] & 0x3F);
            }
            CHECK(drawable(code));
            p += 1 + extra;
        }
        CHECK_EQUAL(5, strings);
        CHECK_EQUAL(0, bank[end - 1]);
    }
}

static void every_question_fits_the_screen(void)
{
    fresh_game();
    QuizState *quiz = quiz_state();
    CHECK_EQUAL(QUIZ_MENU, quiz->screen);
    CHECK_EQUAL(600, quiz->count);
    uint8_t starts[QUIZ_MAX_LINES + 2];
    uint8_t lengths[QUIZ_MAX_LINES + 2];
    int big = 0;
    int two_line_answers = 0;
    for (int i = 0; i < quiz->count; i++) {
        CHECK(quiz_load(i));
        int lines = quiz_wrap(quiz->text[0], GS_FONT_BIG, 210, starts, lengths, 3);
        if (lines <= 3) {
            big++;
        } else {
            CHECK(quiz_wrap(quiz->text[0], GS_FONT_SMALL, 210, starts, lengths, 6) <= 5);
        }
        for (int a = 1; a <= 4; a++) {
            int answer_lines = quiz_wrap(quiz->text[a], GS_FONT_SMALL, 184, starts, lengths, 2);
            CHECK(answer_lines >= 1 && answer_lines <= 2);
            two_line_answers += answer_lines == 2;
            for (int l = 0; l < answer_lines; l++) {
                char line[64];
                memcpy(line, quiz->text[a] + starts[l], lengths[l]);
                line[lengths[l]] = '\0';
                CHECK(gs_text_width(line, GS_FONT_SMALL) <= 184);
            }
        }
    }
    printf("  %d of 600 questions in the big font, %d two-line answers\n", big, two_line_answers);
    CHECK(big > 200);
}

static void wrap_breaks_between_words(void)
{
    fresh_game();
    uint8_t starts[QUIZ_MAX_LINES + 2];
    uint8_t lengths[QUIZ_MAX_LINES + 2];
    const char *text = "Quale pianeta ha il giorno più lungo dell'anno solare?";
    int lines = quiz_wrap(text, GS_FONT_BIG, 120, starts, lengths, 6);
    CHECK(lines >= 3);
    for (int i = 0; i < lines; i++) {
        CHECK(text[starts[i]] != ' ');
        CHECK(text[starts[i] + lengths[i]] == ' ' || text[starts[i] + lengths[i]] == '\0');
    }
    CHECK_EQUAL(0, quiz_wrap("", GS_FONT_BIG, 120, starts, lengths, 6));
    CHECK_EQUAL(3, quiz_wrap(text, GS_FONT_BIG, 60, starts, lengths, 2));
}

static void questions_do_not_repeat_until_used_up(void)
{
    fresh_game();
    QuizState *quiz = quiz_state();
    static bool used[QUIZ_MAX_QUESTIONS];
    memset(used, 0, sizeof used);
    for (int round = 0; round < 100; round++) {
        for (int cat = 0; cat < QUIZ_CATEGORIES; cat++) {
            int index = quiz_pick(cat, QUIZ_LEVEL_ANY);
            CHECK(index >= quiz->cat_first[cat] && index < quiz->cat_first[cat] + quiz->cat_count[cat]);
            CHECK(!used[index]);
            used[index] = true;
        }
    }
    CHECK_EQUAL(600, quiz_seen_count());
    int again = quiz_pick(2, QUIZ_LEVEL_ANY);
    CHECK(again >= 0);
    CHECK_EQUAL(501, quiz_seen_count());
}

static void levels_pick_the_right_difficulty(void)
{
    fresh_game();
    QuizState *quiz = quiz_state();
    for (int i = 0; i < 80; i++) {
        int index = quiz_pick(0, QUIZ_LEVEL_NORMAL);
        CHECK((quiz->meta[index] & 15) <= 1);
    }
    for (int i = 0; i < 20; i++) {
        int index = quiz_pick(0, QUIZ_LEVEL_SLICE);
        CHECK_EQUAL(2, quiz->meta[index] & 15);
    }
    CHECK_EQUAL(100, quiz_seen_count());
    for (int i = 0; i < 60; i++) {
        int index = quiz_pick(1, QUIZ_LEVEL_SLICE);
        CHECK((quiz->meta[index] & 15) >= 1);
    }
    int fallback = quiz_pick(1, QUIZ_LEVEL_SLICE);
    CHECK_EQUAL(0, quiz->meta[fallback] & 15);
}

static void points_reward_difficulty_and_speed(void)
{
    CHECK_EQUAL(200u, quiz_points(0, QUIZ_TIME_FRAMES));
    CHECK_EQUAL(100u, quiz_points(0, 0));
    CHECK_EQUAL(150u + 50u, quiz_points(1, 300));
    CHECK_EQUAL(200u + 5u, quiz_points(2, 59));
}

static void solo_answers_win_slices_and_score(void)
{
    fresh_game();
    QuizState *quiz = quiz_state();
    choose_menu(0);
    CHECK_EQUAL(QUIZ_SOLO, quiz->mode);
    spin();
    int category = quiz->category;
    CHECK(!quiz->slice_question);
    CHECK(quiz->difficulty <= 1);
    gs_host_frames(28);
    int timer = quiz->timer;
    uint32_t expected = quiz_points(quiz->difficulty, timer - 1);
    reply(true);
    CHECK_EQUAL(expected, quiz->player[0].score);
    CHECK_EQUAL(QUIZ_NEXT_SLICE, quiz->next);
    next();
    CHECK_EQUAL(QUIZ_QUESTION, quiz->screen);
    CHECK(quiz->slice_question);
    CHECK_EQUAL(category, quiz->category);
    CHECK(quiz->difficulty >= 1);
    uint32_t before = quiz->player[0].score;
    reply(true);
    CHECK_EQUAL(1u << category, quiz->player[0].slices);
    CHECK_EQUAL(before + quiz_points(quiz->difficulty, quiz->timer) + QUIZ_SLICE_BONUS, quiz->player[0].score);
    next();
    CHECK_EQUAL(QUIZ_SPIN, quiz->screen);
    spin();
    reply(false);
    CHECK_EQUAL(QUIZ_SOLO_LIVES - 1, quiz->lives);
    CHECK_EQUAL(QUIZ_NEXT_SPIN, quiz->next);
}

static void timeout_costs_a_life_and_three_end_the_game(void)
{
    fresh_game();
    QuizState *quiz = quiz_state();
    choose_menu(0);
    for (int life = 0; life < QUIZ_SOLO_LIVES; life++) {
        spin();
        gs_host_frames(QUIZ_TIME_FRAMES + 2);
        CHECK_EQUAL(QUIZ_REVEAL, quiz->screen);
        CHECK_EQUAL(-1, quiz->chosen);
        CHECK(!quiz->right);
        next();
    }
    CHECK_EQUAL(QUIZ_END, quiz->screen);
    CHECK_EQUAL(0, quiz->lives);
    CHECK_EQUAL(3, quiz->player[0].asked);
}

static void party_passes_the_turn_on_a_miss(void)
{
    fresh_game();
    QuizState *quiz = quiz_state();
    choose_menu(1);
    CHECK_EQUAL(QUIZ_PLAYERS, quiz->screen);
    choose_menu(1);
    CHECK_EQUAL(QUIZ_PARTY, quiz->mode);
    CHECK_EQUAL(3, quiz->players);
    CHECK_EQUAL(QUIZ_HANDOFF, quiz->screen);
    CHECK_EQUAL(0, quiz->turn);
    next();
    spin();
    reply(true);
    next();
    CHECK_EQUAL(0, quiz->turn);
    reply(false);
    next();
    CHECK_EQUAL(QUIZ_HANDOFF, quiz->screen);
    CHECK_EQUAL(1, quiz->turn);
    CHECK_EQUAL(0, quiz->player[0].slices);
    CHECK(quiz->player[0].score > 0);
    next();
    spin();
    reply(false);
    next();
    CHECK_EQUAL(2, quiz->turn);
    next();
    spin();
    reply(false);
    next();
    CHECK_EQUAL(0, quiz->turn);
}

static void party_ends_when_a_player_has_all_slices(void)
{
    fresh_game();
    QuizState *quiz = quiz_state();
    choose_menu(1);
    choose_menu(0);
    CHECK_EQUAL(2, quiz->players);
    next();
    quiz->turn = 1;
    quiz->player[1].slices = QUIZ_ALL_SLICES;
    spin();
    quiz->player[1].slices = (uint8_t)(QUIZ_ALL_SLICES & ~(1u << quiz->category));
    reply(true);
    next();
    CHECK(quiz->slice_question);
    reply(true);
    CHECK_EQUAL(QUIZ_NEXT_END, quiz->next);
    next();
    CHECK_EQUAL(QUIZ_END, quiz->screen);
    CHECK_EQUAL(1, quiz->winner);
}

static void rapid_asks_ten_and_keeps_the_best(void)
{
    fresh_game();
    QuizState *quiz = quiz_state();
    choose_menu(2);
    CHECK_EQUAL(QUIZ_RAPID, quiz->mode);
    for (int i = 0; i < QUIZ_RAPID_QUESTIONS; i++) {
        CHECK(run_until(QUIZ_QUESTION, 5));
        reply(i % 3 != 0);
        next();
    }
    CHECK_EQUAL(QUIZ_END, quiz->screen);
    CHECK_EQUAL(6, quiz->player[0].right);
    CHECK(quiz->new_record);
    uint32_t best = quiz->player[0].score;
    CHECK_EQUAL(best, quiz->save.best_rapid);
    open_game();
    CHECK_EQUAL(best, quiz_state()->save.best_rapid);
    CHECK_EQUAL(10, quiz_seen_count());
}

static void save_keeps_seen_questions_and_resets_on_a_new_bank(void)
{
    fresh_game();
    for (int i = 0; i < 25; i++) {
        quiz_pick(i % QUIZ_CATEGORIES, QUIZ_LEVEL_ANY);
    }
    CHECK(gs_host_power() == false);
    CHECK(gs_host_power());
    struct stat info;
    CHECK(stat(save_path, &info) == 0);
    CHECK_EQUAL(sizeof(QuizSave), info.st_size);
    CHECK_EQUAL(156, info.st_size);
    open_game();
    CHECK_EQUAL(25, quiz_seen_count());
    for (int i = 0; i < 5; i++) {
        quiz_pick(3, QUIZ_LEVEL_ANY);
    }
    gs_host_sleep();
    gs_host_wake();
    CHECK(stat(save_path, &info) == 0);
    CHECK_EQUAL(156, info.st_size);
    open_game();
    CHECK_EQUAL(30, quiz_seen_count());
    QuizSave save;
    FILE *file = fopen(save_path, "r+b");
    CHECK(fread(&save, sizeof save, 1, file) == 1);
    save.bank ^= 1u;
    save.best_solo = 777;
    fseek(file, 0, SEEK_SET);
    fwrite(&save, sizeof save, 1, file);
    fclose(file);
    open_game();
    CHECK_EQUAL(0, quiz_seen_count());
    CHECK_EQUAL(777u, quiz_state()->save.best_solo);
}

static void missing_bank_shows_a_message(void)
{
    char path[600];
    char moved[600];
    snprintf(path, sizeof path, "%s/.echo/games/quiz/domande.bin", card);
    snprintf(moved, sizeof moved, "%s/.echo/games/quiz/away.bin", card);
    rename(path, moved);
    gs_host_open(&quiz_game, "quiz", card);
    gs_host_frames(4);
    CHECK_EQUAL(QUIZ_NO_DATA, quiz_state()->screen);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    rename(moved, path);
}

static void question_frames_draw_little(void)
{
    fresh_game();
    choose_menu(0);
    spin();
    gs_host_frames(5);
    CHECK(gs_host_stats().frame_pixels < 200);
    gs_host_wheel(1);
    gs_host_frames(1);
    CHECK(gs_host_stats().frame_pixels <= 2 * 224 * 30 + 200);
    CHECK(gs_host_pixel(226, 166 + 33 + 15) != gs_host_pixel(226, 166 + 15));
}

static void sleep_and_pause_keep_the_timer(void)
{
    fresh_game();
    QuizState *quiz = quiz_state();
    choose_menu(0);
    spin();
    int timer = quiz->timer;
    CHECK(!gs_host_power());
    gs_host_frames(60);
    CHECK_EQUAL(timer, quiz->timer);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(3);
    CHECK(quiz->timer < timer);
    CHECK_EQUAL(QUIZ_QUESTION, quiz->screen);
}

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-quiz-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    copy_bank_to_card();
    static const TestCase CASES[] = {
        TEST_CASE(bank_is_packed_for_the_game),
        TEST_CASE(every_question_fits_the_screen),
        TEST_CASE(wrap_breaks_between_words),
        TEST_CASE(questions_do_not_repeat_until_used_up),
        TEST_CASE(levels_pick_the_right_difficulty),
        TEST_CASE(points_reward_difficulty_and_speed),
        TEST_CASE(solo_answers_win_slices_and_score),
        TEST_CASE(timeout_costs_a_life_and_three_end_the_game),
        TEST_CASE(party_passes_the_turn_on_a_miss),
        TEST_CASE(party_ends_when_a_player_has_all_slices),
        TEST_CASE(rapid_asks_ten_and_keeps_the_best),
        TEST_CASE(save_keeps_seen_questions_and_resets_on_a_new_bank),
        TEST_CASE(missing_bank_shows_a_message),
        TEST_CASE(question_frames_draw_little),
        TEST_CASE(sleep_and_pause_keep_the_timer),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

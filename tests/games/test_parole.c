#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "gs_host.h"
#include "lessico.h"
#include "parole.h"

typedef struct TestSave {
    uint32_t magic;
    uint32_t games;
    uint32_t last_day;
    uint8_t free_best[5][4];
    struct {
        uint32_t day;
        uint16_t score;
        uint16_t words;
    } daily[8];
} TestSave;

static char card[256];
static char folder[512];
static uint8_t *dictionary;
static long dictionary_size;
static uint8_t scan_buffer[LX_SCAN_BYTES];

static void path_in_card(char *path, size_t size, const char *name)
{
    snprintf(path, size, "%s/%s", folder, name);
}

static void install_data(void)
{
    char source[512];
    snprintf(source, sizeof source, "%s", __FILE__);
    char *cut = strstr(source, "/tests/games/test_parole.c");
    CHECK(cut != NULL);
    *cut = '\0';
    snprintf(folder, sizeof folder, "%s/.echo/games/parole", card);
    char command[2048];
    snprintf(command, sizeof command, "mkdir -p '%s' && cp '%s/src/games/parole/sd/'*.bin '%s/'",
             folder, source, folder);
    CHECK_EQUAL(0, system(command));
    char path[600];
    path_in_card(path, sizeof path, "parole.bin");
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    fseek(file, 0, SEEK_END);
    dictionary_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    dictionary = malloc((size_t)dictionary_size);
    CHECK_EQUAL(1, fread(dictionary, (size_t)dictionary_size, 1, file));
    fclose(file);
}

static void open_game(void)
{
    gs_host_open(&parole_game, "parole", card);
    gs_host_frames(4);
}

static void remove_save(void)
{
    char path[600];
    path_in_card(path, sizeof path, "save.bin");
    remove(path);
}

static uint64_t record_key(uint32_t index)
{
    return lx_key_from_record(&dictionary[124 + index * LX_RECORD]);
}

static uint32_t record_count(void)
{
    return (uint32_t)((dictionary_size - 124) / LX_RECORD);
}

static void keys_keep_dictionary_order(void)
{
    CHECK(lx_encode("CASA") < lx_encode("CASALE"));
    CHECK(lx_encode("CASA") < lx_encode("CASB"));
    CHECK(lx_encode("ZOO") > lx_encode("ABBAINO"));
    CHECK_EQUAL(lx_encode("casa"), lx_encode("CASA"));
    CHECK_EQUAL(0, lx_encode("CITTÀ"));
    CHECK_EQUAL(0, lx_encode("ABCDEFGHI"));
    char text[9];
    CHECK_EQUAL(7, lx_decode(lx_encode("PROFUMO"), text));
    CHECK(strcmp(text, "PROFUMO") == 0);
    CHECK_EQUAL(4, lx_key_length(lx_encode("ROSA")));
    for (uint32_t i = 1; i < record_count(); i++) {
        if (record_key(i - 1) >= record_key(i)) {
            CHECK(false);
            return;
        }
    }
}

static void dictionary_lookup_streams_from_the_card(void)
{
    open_game();
    LxDict dict;
    CHECK(lx_dict_open(&dict, "parole.bin"));
    CHECK_EQUAL(record_count(), dict.count);
    const char *words[] = {"CASA",    "TRE",   "ORA",   "CITTA", "PERCHE",
                           "PROFUMO", "GATTO", "ZUCCA", "ABACO"};
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        dict.reads = 0;
        LxResult result = lx_dict_find(&dict, "parole.bin", lx_encode(words[i]));
        if (result != LX_OK) {
            printf("missing %s\n", words[i]);
        }
        CHECK_EQUAL(LX_OK, result);
        CHECK(dict.reads <= 12);
    }
    const char *wrong[] = {"CASAQ", "XQZ", "AAAAAAA", "ZZZ", "AAA", "PROFUMX"};
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        CHECK_EQUAL(LX_UNKNOWN, lx_dict_find(&dict, "parole.bin", lx_encode(wrong[i])));
    }
    CHECK_EQUAL(LX_SHORT, lx_dict_find(&dict, "parole.bin", lx_encode("RE")));
    for (uint32_t i = 0; i < record_count(); i += 97) {
        if (lx_dict_find(&dict, "parole.bin", record_key(i)) != LX_OK) {
            CHECK(false);
            return;
        }
    }
    CHECK_EQUAL(LX_OK, lx_dict_find(&dict, "parole.bin", record_key(0)));
    CHECK_EQUAL(LX_OK, lx_dict_find(&dict, "parole.bin", record_key(record_count() - 1)));
    LxDict missing;
    CHECK(!lx_dict_open(&missing, "nothing.bin"));
    CHECK_EQUAL(LX_NO_DICTIONARY, lx_dict_find(&missing, "nothing.bin", lx_encode("CASA")));
}

static void scoring_uses_our_values(void)
{
    CHECK_EQUAL(1, lx_letter_value('A'));
    CHECK_EQUAL(8, lx_letter_value('Q'));
    CHECK_EQUAL(6, lx_letter_value('Z'));
    CHECK_EQUAL(4, lx_word_score(lx_encode("ORA")));
    CHECK_EQUAL(8, lx_word_score(lx_encode("CASA")));
    CHECK_EQUAL(15 + 3 + 2 + 1 + 4 + 3 + 3 + 1, lx_word_score(lx_encode("PROFUMO")));
    CHECK_EQUAL(0, lx_word_score(lx_encode("RE")));
}

static void submit_scores_once_and_pays_the_secret_bonus(void)
{
    open_game();
    LxDict dict;
    CHECK(lx_dict_open(&dict, "parole.bin"));
    LxRound round;
    lx_round_begin(&round, lx_encode("PROFUMO"), 7);
    uint32_t points = 0;
    CHECK_EQUAL(LX_OK, lx_round_submit(&round, &dict, "parole.bin", lx_encode("FORO"), &points));
    CHECK_EQUAL(lx_word_score(lx_encode("FORO")), points);
    CHECK_EQUAL(LX_ALREADY,
                lx_round_submit(&round, &dict, "parole.bin", lx_encode("FORO"), &points));
    CHECK_EQUAL(0, points);
    CHECK_EQUAL(LX_UNKNOWN,
                lx_round_submit(&round, &dict, "parole.bin", lx_encode("FUMPRO"), &points));
    CHECK_EQUAL(LX_SHORT, lx_round_submit(&round, &dict, "parole.bin", lx_encode("FO"), &points));
    CHECK_EQUAL(LX_OK, lx_round_submit(&round, &dict, "parole.bin", lx_encode("PROFUMO"), &points));
    CHECK_EQUAL(lx_word_score(lx_encode("PROFUMO")) + LX_SECRET_BONUS, points);
    CHECK(round.secret_found);
    CHECK_EQUAL(2, round.found_count);
    CHECK_EQUAL(lx_word_score(lx_encode("FORO")) + lx_word_score(lx_encode("PROFUMO")) +
                    LX_SECRET_BONUS,
                round.score);
}

static void rack_is_a_shuffle_of_the_secret(void)
{
    LxRound round;
    for (uint32_t seed = 0; seed < 50; seed++) {
        lx_round_begin(&round, lx_encode("PROFUMO"), seed);
        char sorted_rack[8];
        memcpy(sorted_rack, round.rack, 7);
        sorted_rack[7] = '\0';
        CHECK(strncmp(round.rack, "PROFUMO", 7) != 0);
        int counts[26] = {0};
        for (int i = 0; i < 7; i++) {
            counts[round.rack[i] - 'A']++;
            counts["PROFUMO"[i] - 'A']--;
        }
        for (int i = 0; i < 26; i++) {
            CHECK_EQUAL(0, counts[i]);
        }
    }
    LxRound again;
    lx_round_begin(&round, lx_encode("PROFUMO"), 1234);
    lx_round_begin(&again, lx_encode("PROFUMO"), 1234);
    CHECK(memcmp(round.rack, again.rack, 7) == 0);
}

static bool brute_formable(const char *rack, uint64_t key)
{
    int counts[26] = {0};
    for (int i = 0; i < 7; i++) {
        counts[rack[i] - 'A']++;
    }
    char text[9];
    int length = lx_decode(key, text);
    for (int i = 0; i < length; i++) {
        if (--counts[text[i] - 'A'] < 0) {
            return false;
        }
    }
    return length >= 3;
}

static void scan_finds_every_word_of_the_rack(void)
{
    open_game();
    LxDict dict;
    CHECK(lx_dict_open(&dict, "parole.bin"));
    uint32_t seeds = lx_seed_count("seeds.bin");
    CHECK(seeds > 1000);
    for (uint32_t s = 0; s < 6; s++) {
        uint64_t secret;
        CHECK(lx_seed_read("seeds.bin", s * 997 % seeds, &secret));
        LxRound round;
        lx_round_begin(&round, secret, s);
        int steps = 0;
        dict.reads = 0;
        while (!lx_round_scan_step(&round, &dict, "parole.bin", scan_buffer, sizeof scan_buffer)) {
            steps++;
        }
        CHECK(steps < 60);
        int expected = 0;
        for (uint32_t i = 0; i < record_count(); i++) {
            expected += brute_formable(round.rack, record_key(i));
        }
        CHECK_EQUAL(expected, round.answer_count);
        CHECK(!round.answers_capped);
        CHECK_EQUAL(7, round.longest);
        bool has_secret = false;
        for (int i = 0; i < round.answer_count; i++) {
            has_secret |= round.answers[i] == secret;
            CHECK(brute_formable(round.rack, round.answers[i]));
        }
        CHECK(has_secret);
    }
}

static void word_input_uses_each_tile_once(void)
{
    LxWord word = {0};
    CHECK(lx_word_add(&word, 2));
    CHECK(!lx_word_add(&word, 2));
    CHECK(lx_word_add(&word, 0));
    CHECK(!lx_word_add(&word, 7));
    CHECK(lx_word_uses(&word, 0));
    CHECK(!lx_word_uses(&word, 1));
    CHECK_EQUAL(lx_encode("OP"), lx_word_key(&word, "PROFUMO"));
    CHECK_EQUAL(1, lx_ring_step(&word, 0, 1));
    CHECK_EQUAL(6, lx_ring_step(&word, 0, -1));
    CHECK_EQUAL(3, lx_ring_step(&word, 1, 1));
    CHECK(lx_word_back(&word));
    CHECK(!lx_word_uses(&word, 0));
    CHECK(lx_word_back(&word));
    CHECK(!lx_word_back(&word));
    for (uint8_t i = 0; i < 7; i++) {
        CHECK(lx_word_add(&word, i));
    }
    CHECK_EQUAL(4, lx_ring_step(&word, 4, 1));
}

static void dates_round_trip(void)
{
    CHECK_EQUAL(0, lx_days_from_date(2000, 1, 1));
    uint32_t day = lx_days_from_date(2026, 12, 23);
    CHECK_EQUAL(4, day % 7);
    for (uint32_t d = 0; d < 20000; d += 37) {
        int y;
        int m;
        int dd;
        lx_date_from_days(d, &y, &m, &dd);
        CHECK_EQUAL(d, lx_days_from_date(y, m, dd));
    }
    CHECK(lx_daily_index(day, 7000) != lx_daily_index(day + 1, 7000));
    CHECK_EQUAL(lx_daily_index(day, 7000), lx_daily_index(day, 7000));
}

static void accents_render(void)
{
    CHECK(gs_text_width("à", GS_FONT_SMALL) > 0);
    CHECK(gs_text_width("è", GS_FONT_BIG) > 0);
    CHECK(gs_text_width("ì", GS_FONT_SMALL) > 0);
}

static void play_the_daily_secret_with_the_wheel(void)
{
    remove_save();
    open_game();
    gs_host_wheel(1);
    gs_host_frames(2);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(4);
    uint32_t day = lx_days_from_date(2026, 12, 23);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(140);
    uint64_t secret;
    CHECK(lx_seed_read("seeds.bin", lx_daily_index(day, lx_seed_count("seeds.bin")), &secret));
    LxRound round;
    lx_round_begin(&round, secret, day);
    char text[9];
    lx_decode(secret, text);
    LxWord word = {0};
    int selected = 0;
    uint32_t before = gs_host_stats().pixels;
    for (int i = 0; i < 7; i++) {
        int guard = 0;
        while (round.rack[selected] != text[i] || lx_word_uses(&word, (uint8_t)selected)) {
            selected = lx_ring_step(&word, selected, 1);
            gs_host_wheel(1);
            gs_host_frames(1);
            CHECK(++guard < 8);
        }
        gs_host_tap(GS_BTN_OK);
        gs_host_frames(1);
        CHECK(lx_word_add(&word, (uint8_t)selected));
    }
    CHECK(gs_host_stats().pixels > before);
    gs_host_wheel(1);
    gs_host_frames(1);
    CHECK(gs_host_stats().frame_pixels < GS_W * GS_H / 2);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(10);
    gs_host_tap(GS_BTN_DOWN);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(120 * 30);
    char path[600];
    path_in_card(path, sizeof path, "save.bin");
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    TestSave save = {0};
    CHECK_EQUAL(1, fread(&save, sizeof save, 1, file));
    fclose(file);
    CHECK_EQUAL(0x31474950, save.magic);
    CHECK_EQUAL(1, save.games);
    CHECK_EQUAL(day, save.last_day);
    CHECK_EQUAL(day, save.daily[0].day);
    CHECK_EQUAL(lx_word_score(secret) + LX_SECRET_BONUS, save.daily[0].score);
    CHECK_EQUAL(1, save.daily[0].words);
}

static void free_play_records_a_high_score(void)
{
    remove_save();
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(140);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(40);
    gs_host_frames(120 * 30 + 5);
    char path[600];
    path_in_card(path, sizeof path, "save.bin");
    struct stat info;
    CHECK(stat(path, &info) == 0);
    CHECK_EQUAL(sizeof(TestSave), info.st_size);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(4);
    gs_host_wheel(-1);
    gs_host_frames(2);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(4);
    CHECK(!gs_host_quit());
}

static void missing_dictionary_keeps_the_menu_safe(void)
{
    char saved[600];
    char moved[600];
    path_in_card(saved, sizeof saved, "parole.bin");
    path_in_card(moved, sizeof moved, "parole.off");
    CHECK_EQUAL(0, rename(saved, moved));
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(10);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(10);
    CHECK_EQUAL(0, rename(moved, saved));
}

static void power_pauses_then_quits(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(120);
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

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-parole-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    install_data();
    static const TestCase CASES[] = {
        TEST_CASE(keys_keep_dictionary_order),
        TEST_CASE(dictionary_lookup_streams_from_the_card),
        TEST_CASE(scoring_uses_our_values),
        TEST_CASE(submit_scores_once_and_pays_the_secret_bonus),
        TEST_CASE(rack_is_a_shuffle_of_the_secret),
        TEST_CASE(scan_finds_every_word_of_the_rack),
        TEST_CASE(word_input_uses_each_tile_once),
        TEST_CASE(dates_round_trip),
        TEST_CASE(accents_render),
        TEST_CASE(play_the_daily_secret_with_the_wheel),
        TEST_CASE(free_play_records_a_high_score),
        TEST_CASE(missing_dictionary_keeps_the_menu_safe),
        TEST_CASE(power_pauses_then_quits),
    };
    int result = test_run_all(CASES, TEST_CASE_COUNT(CASES));
    free(dictionary);
    return result;
}

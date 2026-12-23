#include <stdint.h>
#include <string.h>

#include "check.h"
#include "core/hash.h"
#include "core/lang.h"
#include "core/string_builder.h"

static const char MUSIC[] = "Music";
static const char OFF[] = "Off";
static const char NOT_IN_PACK[] = "Cover Flow";
static uint32_t pack[64];

static uint32_t key_of(const char *text)
{
    return hash_update(HASH_START, text, strlen(text));
}

static void build_pack(void)
{
    static const char *const ENGLISH[] = {"Music", "Off"};
    static const char *const ITALIAN[] = {"Musica", "No"};
    memset(pack, 0, sizeof pack);
    pack[0] = LANG_MAGIC;
    pack[4] = 2;
    int first = key_of(ENGLISH[0]) < key_of(ENGLISH[1]) ? 0 : 1;
    int order[2] = {first, 1 - first};
    uint16_t *offsets = (uint16_t *)(void *)&pack[7];
    char *bytes = (char *)pack;
    uint16_t at = 7 * 4 + 2 * 2;
    for (int index = 0; index < 2; index++) {
        pack[5 + index] = key_of(ENGLISH[order[index]]);
        offsets[index] = at;
        strcpy(bytes + at, ITALIAN[order[index]]);
        at = (uint16_t)(at + strlen(ITALIAN[order[index]]) + 1);
    }
    pack[1] = (uint32_t)(at + 3) / 4 * 4;
}

static void use_pack_for_this_file(void)
{
    uintptr_t low = (uintptr_t)MUSIC < (uintptr_t)OFF ? (uintptr_t)MUSIC : (uintptr_t)OFF;
    uintptr_t high = (uintptr_t)MUSIC > (uintptr_t)OFF ? (uintptr_t)MUSIC : (uintptr_t)OFF;
    if ((uintptr_t)NOT_IN_PACK < low) low = (uintptr_t)NOT_IN_PACK;
    if ((uintptr_t)NOT_IN_PACK > high) high = (uintptr_t)NOT_IN_PACK;
    lang_use(pack, low, high + 16);
}

static void without_a_pack_every_string_is_english(void)
{
    lang_use(NULL, 0, UINTPTR_MAX);
    CHECK(lang_text(MUSIC) == MUSIC);
    CHECK(lang_text(OFF) == OFF);
}

static void a_pack_translates_the_strings_it_holds(void)
{
    build_pack();
    use_pack_for_this_file();
    CHECK(strcmp("Musica", lang_text(MUSIC)) == 0);
    CHECK(strcmp("No", lang_text(OFF)) == 0);
    CHECK(lang_text(NOT_IN_PACK) == NOT_IN_PACK);
    lang_use(NULL, 0, UINTPTR_MAX);
}

static void text_outside_the_firmware_strings_is_never_translated(void)
{
    build_pack();
    use_pack_for_this_file();
    static char song_title[16];
    strcpy(song_title, "Music");
    const char *shown = lang_text(song_title);
    CHECK(shown == song_title);
    lang_use(NULL, 0, UINTPTR_MAX);
}

static void switching_back_to_english_restores_the_original(void)
{
    build_pack();
    use_pack_for_this_file();
    CHECK(strcmp("Musica", lang_text(MUSIC)) == 0);
    lang_use(NULL, 0, UINTPTR_MAX);
    CHECK(lang_text(MUSIC) == MUSIC);
}

static void composed_text_uses_the_translated_pieces(void)
{
    build_pack();
    use_pack_for_this_file();
    char buffer[32];
    StringBuilder builder = string_builder_make(buffer, sizeof buffer);
    string_builder_append(&builder, MUSIC);
    string_builder_append_char(&builder, ' ');
    string_builder_append(&builder, OFF);
    CHECK(strcmp("Musica No", buffer) == 0);
    lang_use(NULL, 0, UINTPTR_MAX);
}

static void a_well_formed_pack_is_accepted(void)
{
    build_pack();
    CHECK(lang_pack_valid(pack));
}

static void a_pack_with_a_bad_layout_is_refused(void)
{
    build_pack();
    pack[3] = 1;
    CHECK(!lang_pack_valid(pack));
    build_pack();
    pack[4] = 0x40000000u;
    CHECK(!lang_pack_valid(pack));
    build_pack();
    pack[1] = LANG_PACK_BYTES + 4;
    CHECK(!lang_pack_valid(pack));
    build_pack();
    pack[1] = LANG_HEADER_BYTES + 4;
    CHECK(!lang_pack_valid(pack));
    build_pack();
    ((uint16_t *)(void *)&pack[7])[1] = (uint16_t)pack[1];
    CHECK(!lang_pack_valid(pack));
    build_pack();
    ((uint16_t *)(void *)&pack[7])[0] = 8;
    CHECK(!lang_pack_valid(pack));
    build_pack();
    ((char *)pack)[pack[1] - 1] = 'x';
    CHECK(!lang_pack_valid(pack));
    build_pack();
    pack[0] = 0;
    CHECK(!lang_pack_valid(pack));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(without_a_pack_every_string_is_english),
        TEST_CASE(a_pack_translates_the_strings_it_holds),
        TEST_CASE(text_outside_the_firmware_strings_is_never_translated),
        TEST_CASE(switching_back_to_english_restores_the_original),
        TEST_CASE(composed_text_uses_the_translated_pieces),
        TEST_CASE(a_well_formed_pack_is_accepted),
        TEST_CASE(a_pack_with_a_bad_layout_is_refused),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

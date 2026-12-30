#include <string.h>

#include "app/app.h"
#include "app_internal.h"
#include "card_files.h"
#include "check.h"
#include "core/hash.h"
#include "core/lang.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "music_check.h"
#include "settings_store.h"

static uint32_t now;
static uint32_t pack[128];

static void advance(uint32_t milliseconds)
{
    now += milliseconds;
    fake_hal_set_milliseconds(now);
    app_step();
}

static void tap(Key key)
{
    fake_hal_queue_transition(key, true, now);
    fake_hal_queue_transition(key, false, now + 30);
    advance(40);
}

static void ok(void)
{
    tap(KEY_PLAY);
    advance(400);
}

static void wheel(int steps)
{
    for (int step = 0; step < (steps < 0 ? -steps : steps); step++) {
        tap(steps < 0 ? KEY_WHEEL_UP : KEY_WHEEL_DOWN);
    }
}

static void build_pack(void)
{
    static const char *const ENGLISH[] = {"Settings", "Music"};
    static const char *const ITALIAN[] = {"Impostazioni", "Musica"};
    uint32_t keys[2];
    for (int index = 0; index < 2; index++) {
        keys[index] = hash_update(HASH_START, ENGLISH[index], strlen(ENGLISH[index]));
    }
    int first = keys[0] < keys[1] ? 0 : 1;
    memset(pack, 0, sizeof pack);
    pack[0] = LANG_MAGIC;
    pack[4] = 2;
    uint16_t *offsets = (uint16_t *)(void *)&pack[7];
    char *bytes = (char *)pack;
    uint16_t at = 32;
    for (int slot = 0; slot < 2; slot++) {
        int index = slot == 0 ? first : 1 - first;
        pack[5 + slot] = keys[index];
        offsets[slot] = at;
        strcpy(bytes + at, ITALIAN[index]);
        at = (uint16_t)(at + strlen(ITALIAN[index]) + 1);
    }
}

static void boot_fresh(const void *language_pack)
{
    fake_hal_reset();
    fake_hal_set_lang_pack(language_pack);
    now = 1000;
    fake_hal_set_milliseconds(now);
    uint32_t size;
    const uint8_t *bytes = fixture_bytes(&size);
    fake_hal_add_file("/.echo/library.db", bytes, size);
    (void)card_files_prepare();
    music_check_note_firmware();
    app_start();
    advance(500);
}

static uint8_t saved_language(void)
{
    SettingsStore store;
    settings_store_load(&store);
    return store.settings.language;
}

static void the_first_start_asks_for_the_language(void)
{
    build_pack();
    boot_fresh(pack);
    CHECK(strcmp("Language", app_screen_title()) == 0);
    CHECK(strcmp("Settings", lang_text("Settings")) == 0);
}

static void back_on_the_first_start_stays_english_and_asks_again(void)
{
    build_pack();
    boot_fresh(pack);
    tap(KEY_BACK);
    advance(500);
    CHECK(strcmp("Language", app_screen_title()) != 0);
    tap(KEY_POWER);
    advance(100);
    CHECK_EQUAL(0, saved_language());
    CHECK(strcmp("Settings", lang_text("Settings")) == 0);
    app_start();
    advance(500);
    CHECK(strcmp("Language", app_screen_title()) == 0);
}

static void choosing_italiano_translates_at_once_and_after_a_restart(void)
{
    build_pack();
    boot_fresh(pack);
    wheel(1);
    ok();
    CHECK(strcmp("Language", app_screen_title()) != 0);
    CHECK(strcmp("Impostazioni", lang_text("Settings")) == 0);
    CHECK(strcmp("Musica", lang_text("Music")) == 0);
    CHECK_EQUAL(LANG_ITALIAN, saved_language());
    lang_use(NULL, 0, UINTPTR_MAX);
    app_start();
    advance(500);
    CHECK(strcmp("Language", app_screen_title()) != 0);
    CHECK(strcmp("Impostazioni", lang_text("Settings")) == 0);
}

static void without_the_pack_italiano_falls_back_to_english(void)
{
    boot_fresh(NULL);
    wheel(1);
    ok();
    CHECK_EQUAL(LANG_ITALIAN, saved_language());
    CHECK(strcmp("Settings", lang_text("Settings")) == 0);
}

static void settings_language_switches_back_to_english(void)
{
    build_pack();
    boot_fresh(pack);
    wheel(1);
    ok();
    CHECK(strcmp("Impostazioni", lang_text("Settings")) == 0);
    wheel(-8);
    wheel(4);
    ok();
    CHECK(strcmp("Settings", app_screen_title()) == 0);
    wheel(8);
    ok();
    CHECK(strcmp("Language", app_screen_title()) == 0);
    wheel(-1);
    ok();
    CHECK(strcmp("Settings", lang_text("Settings")) == 0);
    CHECK_EQUAL(LANG_ENGLISH, saved_language());
    lang_use(NULL, 0, UINTPTR_MAX);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(the_first_start_asks_for_the_language),
        TEST_CASE(back_on_the_first_start_stays_english_and_asks_again),
        TEST_CASE(choosing_italiano_translates_at_once_and_after_a_restart),
        TEST_CASE(without_the_pack_italiano_falls_back_to_english),
        TEST_CASE(settings_language_switches_back_to_english),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

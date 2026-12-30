#include "app/app.h"
#include "check.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "hal/storage.h"
#include "settings_store.h"

enum {
    START_MS = 1000,
    CYCLES = 50,
    DEVICE_SLOTS = 8
};

static const char TRACK_PATH[] = "/AC DC/Back In Black/1-01 - Hells Bells.flac";
static const uint8_t TRACK_BYTES[64] = {'f', 'L', 'a', 'C'};

static uint32_t now_ms;

static void start(void)
{
    SettingsStore chosen;
    settings_store_load(&chosen);
    if (chosen.settings.language == 0) {
        chosen.settings.language = 1;
        (void)settings_store_save(&chosen);
    }
    app_start();
}

static void start_with_library(bool empty_card)
{
    uint32_t size = 0;
    uint32_t covers_size = 0;
    const uint8_t *bytes = fixture_bytes(&size);
    const uint8_t *covers = fixture_covers_bytes(&covers_size);
    fake_hal_reset();
    fake_hal_add_file("/.echo/library.db", bytes, size);
    fake_hal_add_file("/.echo/covers.bin", covers, covers_size);
    fake_hal_add_file("/.echo/build.tmp", NULL, 16 * 1024 * 1024);
    fake_hal_add_file(TRACK_PATH, TRACK_BYTES, sizeof TRACK_BYTES);
    fake_hal_set_empty_card(empty_card);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    start();
}

static void step(void)
{
    now_ms += 10;
    fake_hal_set_milliseconds(now_ms);
    app_step();
}

static bool a_track_still_opens(void)
{
    HalFile track;
    bool opened = hal_file_open(&track, TRACK_PATH);
    hal_file_close(&track);
    return opened;
}

static void usb_session(void)
{
    start();
    app_request_rescan_if_music_changed();
    step();
}

static void music_check(void)
{
    app_request_rescan_if_music_changed();
    step();
}

static void rescan(void)
{
    app_request_rescan();
    step();
}

static void the_library_and_covers_stay_open_while_playing(void)
{
    start_with_library(false);
    CHECK_EQUAL(2, fake_hal_open_file_count());
    CHECK(a_track_still_opens());
}

static void usb_sessions_rescans_and_music_checks_do_not_use_up_file_slots(void)
{
    start_with_library(true);
    usb_session();
    music_check();
    rescan();
    int settled = fake_hal_open_file_count();
    CHECK(settled <= 2);
    for (int cycle = 0; cycle < CYCLES; cycle++) {
        usb_session();
        CHECK_EQUAL(settled, fake_hal_open_file_count());
        music_check();
        CHECK_EQUAL(settled, fake_hal_open_file_count());
        rescan();
        CHECK_EQUAL(settled, fake_hal_open_file_count());
        CHECK(a_track_still_opens());
    }
    CHECK(fake_hal_open_file_count() < DEVICE_SLOTS);
}

static void failed_rescans_keep_the_old_library_without_using_up_slots(void)
{
    start_with_library(false);
    for (int cycle = 0; cycle < CYCLES; cycle++) {
        rescan();
        CHECK_EQUAL(2, fake_hal_open_file_count());
        music_check();
        CHECK_EQUAL(2, fake_hal_open_file_count());
        CHECK(a_track_still_opens());
    }
}

static void restarting_the_app_reopens_without_using_up_slots(void)
{
    start_with_library(false);
    for (int cycle = 0; cycle < CYCLES; cycle++) {
        start();
        CHECK_EQUAL(2, fake_hal_open_file_count());
    }
    CHECK(a_track_still_opens());
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(the_library_and_covers_stay_open_while_playing),
        TEST_CASE(usb_sessions_rescans_and_music_checks_do_not_use_up_file_slots),
        TEST_CASE(failed_rescans_keep_the_old_library_without_using_up_slots),
        TEST_CASE(restarting_the_app_reopens_without_using_up_slots),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

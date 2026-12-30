#include <string.h>

#include "check.h"
#include "device/bt_log.h"

static uint8_t card[BT_LOG_FILE_BYTES];
static int writes;
static int attempts;
static bool refuse;
static bool card_full;
static BtLog log_state;

static bool write_card(uint32_t offset, const uint8_t *bytes, uint32_t length)
{
    attempts++;
    if (card_full) {
        bt_log_stop(&log_state);
        return false;
    }
    if (refuse || offset > sizeof card || length > sizeof card - offset) {
        return false;
    }
    memcpy(card + offset, bytes, length);
    writes++;
    return true;
}

static void start(uint32_t now_ms)
{
    memset(card, 0xAA, sizeof card);
    writes = 0;
    refuse = false;
    card_full = false;
    CHECK(bt_log_start(&log_state, write_card, now_ms));
}

static void add_text(const char *text, uint32_t now_ms)
{
    bt_log_add(&log_state, (const uint8_t *)text, (uint32_t)strlen(text), now_ms);
}

static void service(uint32_t now_ms, uint32_t last_byte_ms)
{
    if (bt_log_due(&log_state, now_ms, last_byte_ms)) {
        bt_log_flush(&log_state, write_card, now_ms);
    }
}

static void starting_zeroes_the_file_and_writes_a_boot_mark_at_once(void)
{
    start(100);
    CHECK_EQUAL(BT_LOG_PAGES + 1, writes);
    CHECK(memcmp(card, "BOOT\n", 5) == 0);
    for (uint32_t index = 5; index < sizeof card; index++) {
        CHECK_EQUAL(0, card[index]);
    }
    CHECK(!log_state.dirty);
}

static void a_short_session_is_written_after_a_second_of_quiet(void)
{
    start(0);
    add_text("CV15", 1000);
    service(1500, 1000);
    CHECK(memcmp(card, "BOOT\n", 6) == 0);
    service(2000, 1000);
    CHECK(memcmp(card, "BOOT\nCV15", 9) == 0);
    add_text("CC", 5000);
    add_text("CP", 5300);
    service(6000, 5300);
    CHECK(memcmp(card, "BOOT\nCV15", 10) == 0);
    service(6300, 5300);
    CHECK(memcmp(card, "BOOT\nCV15CCCP", 13) == 0);
    CHECK(!log_state.dirty);
}

static void status_polls_that_never_stop_do_not_hold_the_log_back(void)
{
    start(0);
    add_text("CC", 1000);
    for (uint32_t now = 1000; now < 2100; now += 5) {
        service(now, now - 5);
    }
    CHECK(memcmp(card, "BOOT\nCC", 7) != 0);
    for (uint32_t now = 2100; now < 2200; now += 30) {
        service(now, now - 30);
    }
    CHECK(memcmp(card, "BOOT\nCC", 7) == 0);
    add_text("CP", 3000);
    for (uint32_t now = 3000; now <= 3000 + BT_LOG_LONGEST_MS; now += 1) {
        service(now, now);
    }
    CHECK(memcmp(card, "BOOT\nCCCP", 9) == 0);
}

static void a_flush_before_usb_writes_what_is_pending(void)
{
    start(0);
    add_text("CA", 10);
    CHECK(!bt_log_due(&log_state, 20, 10));
    CHECK(bt_log_flush(&log_state, write_card, 20));
    CHECK(memcmp(card, "BOOT\nCA", 7) == 0);
    int before = writes;
    CHECK(bt_log_flush(&log_state, write_card, 30));
    CHECK_EQUAL(before, writes);
}

static void full_pages_move_on_until_the_file_is_full(void)
{
    start(0);
    uint8_t line[100];
    memset(line, 'x', sizeof line);
    uint32_t now = 10;
    for (int round = 0; round < 400; round++) {
        bt_log_add(&log_state, line, sizeof line, now);
        now += 2000;
        service(now, now - 2000);
    }
    CHECK_EQUAL(BT_LOG_PAGES, log_state.index);
    CHECK(memcmp(card, "BOOT\n", 5) == 0);
    CHECK_EQUAL('x', card[sizeof card - 1]);
    int before = writes;
    add_text("late", now);
    service(now + 2000, now);
    CHECK_EQUAL(before, writes);
    CHECK(!log_state.dirty);
}

static void a_failed_write_keeps_the_bytes_and_retries_later(void)
{
    start(0);
    add_text("CB", 100);
    refuse = true;
    service(1200, 100);
    CHECK(log_state.dirty);
    service(1300, 100);
    CHECK(log_state.dirty);
    refuse = false;
    service(1500, 100);
    CHECK(log_state.dirty);
    service(2300, 100);
    CHECK(!log_state.dirty);
    CHECK(memcmp(card, "BOOT\nCB", 7) == 0);
}

static void a_start_that_cannot_write_reports_it(void)
{
    refuse = true;
    CHECK(!bt_log_start(&log_state, write_card, 0));
    refuse = false;
    CHECK(log_state.dirty);
    service(1000, 0);
    CHECK(memcmp(card, "BOOT\n", 5) == 0);
}

static void a_full_card_stops_the_log_instead_of_retrying(void)
{
    memset(card, 0xAA, sizeof card);
    attempts = 0;
    card_full = true;
    CHECK(!bt_log_start(&log_state, write_card, 0));
    CHECK_EQUAL(1, attempts);
    for (uint32_t now = 1000; now < 60000; now += 100) {
        add_text("CC", now);
        service(now, now - 100);
    }
    CHECK_EQUAL(1, attempts);
    CHECK(bt_log_flush(&log_state, write_card, 60000));
    CHECK_EQUAL(1, attempts);
    card_full = false;
}

int main(void)
{
    const TestCase cases[] = {
        TEST_CASE(starting_zeroes_the_file_and_writes_a_boot_mark_at_once),
        TEST_CASE(a_short_session_is_written_after_a_second_of_quiet),
        TEST_CASE(status_polls_that_never_stop_do_not_hold_the_log_back),
        TEST_CASE(a_flush_before_usb_writes_what_is_pending),
        TEST_CASE(full_pages_move_on_until_the_file_is_full),
        TEST_CASE(a_failed_write_keeps_the_bytes_and_retries_later),
        TEST_CASE(a_start_that_cannot_write_reports_it),
        TEST_CASE(a_full_card_stops_the_log_instead_of_retrying),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

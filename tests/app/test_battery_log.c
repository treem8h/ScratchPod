#include <string.h>

#include "battery_log.h"
#include "check.h"
#include "fake_hal.h"
#include "hal/system.h"

static const uint8_t SWITCH[] = "on";

static BatteryLogState playing_dark(void)
{
    return (BatteryLogState){.screen_on = false, .playback = 1, .bluetooth = 2};
}

static const char *line_at(uint32_t index)
{
    uint32_t size = 0;
    const uint8_t *bytes = fake_hal_file_bytes(BATTERY_LOG_PATH, &size);
    return bytes != NULL && size >= (index + 1) * BATTERY_LOG_LINE_BYTES
               ? (const char *)bytes + index * BATTERY_LOG_LINE_BYTES
               : NULL;
}

static void without_the_switch_file_nothing_is_written(void)
{
    fake_hal_reset();
    fake_hal_set_reserve_result(HAL_RESERVE_CREATED);
    battery_log_start(0);
    CHECK(!battery_log_active());
    battery_log_update(0, playing_dark());
    CHECK_EQUAL(0, fake_hal_reserve_count());
}

static void with_the_switch_file_a_line_is_written_each_minute(void)
{
    fake_hal_reset();
    fake_hal_set_reserve_result(HAL_RESERVE_CREATED);
    fake_hal_add_file(BATTERY_LOG_SWITCH_PATH, SWITCH, sizeof SWITCH);
    fake_hal_set_battery((HalBattery){.known = true, .millivolts = 3987, .percent = 70});
    hal_system_set_clock_mhz(96);
    battery_log_start(0);
    CHECK(battery_log_active());
    battery_log_update(120000, playing_dark());
    battery_log_update(150000, playing_dark());
    const char *first = line_at(1);
    CHECK(first != NULL);
    CHECK(strncmp(first, "2 3987mV s0 p1 b2 c96 u0", 24) == 0);
    CHECK_EQUAL('\n', first[BATTERY_LOG_LINE_BYTES - 1]);
    CHECK(strncmp(line_at(0), "next 2 ", 7) == 0);
    battery_log_update(180000, (BatteryLogState){.screen_on = true});
    CHECK(strncmp(line_at(2), "3 3987mV s1 p0 b0 c96 u0", 24) == 0);
    CHECK(strncmp(line_at(0), "next 3 ", 7) == 0);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(without_the_switch_file_nothing_is_written),
        TEST_CASE(with_the_switch_file_a_line_is_written_each_minute),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

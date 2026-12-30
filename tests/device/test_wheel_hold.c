#include "check.h"
#include "device/wheel_hold.h"

static void turns_pass_through_while_live(void)
{
    WheelHold hold = {0};
    CHECK_EQUAL(5u, wheel_hold_read(&hold, 5, false));
    CHECK_EQUAL(9u, wheel_hold_read(&hold, 9, false));
}

static void turns_while_held_still_are_dropped_without_a_jump(void)
{
    WheelHold hold = {0};
    CHECK_EQUAL(10u, wheel_hold_read(&hold, 10, false));
    CHECK_EQUAL(10u, wheel_hold_read(&hold, 14, true));
    CHECK_EQUAL(10u, wheel_hold_read(&hold, 40, true));
    CHECK_EQUAL(10u, wheel_hold_read(&hold, 55, true));
    CHECK_EQUAL(12u, wheel_hold_read(&hold, 57, false));
    CHECK_EQUAL(11u, wheel_hold_read(&hold, 56, false));
}

static void the_counter_wrapping_while_held_is_dropped_too(void)
{
    WheelHold hold = {0};
    CHECK_EQUAL(0xFFFFFFF0u, wheel_hold_read(&hold, 0xFFFFFFF0u, false));
    CHECK_EQUAL(0xFFFFFFF0u, wheel_hold_read(&hold, 0x10u, true));
    CHECK_EQUAL(0xFFFFFFF3u, wheel_hold_read(&hold, 0x13u, false));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(turns_pass_through_while_live),
        TEST_CASE(turns_while_held_still_are_dropped_without_a_jump),
        TEST_CASE(the_counter_wrapping_while_held_is_dropped_too),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

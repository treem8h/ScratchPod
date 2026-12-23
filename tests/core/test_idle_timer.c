#include "check.h"
#include "core/idle_timer.h"

static void the_timer_fires_once_after_the_limit(void)
{
    IdleTimer timer = {0};
    CHECK(!idle_timer_due(&timer, true, 0, 1000, 300000));
    CHECK(!idle_timer_due(&timer, true, 0, 300999, 300000));
    CHECK(idle_timer_due(&timer, true, 0, 301000, 300000));
    CHECK(!idle_timer_due(&timer, true, 0, 301001, 300000));
}

static void leaving_the_idle_state_starts_the_count_again(void)
{
    IdleTimer timer = {0};
    CHECK(!idle_timer_due(&timer, true, 0, 1000, 300000));
    CHECK(!idle_timer_due(&timer, false, 0, 200000, 300000));
    CHECK(!idle_timer_due(&timer, true, 0, 250000, 300000));
    CHECK(!idle_timer_due(&timer, true, 0, 549999, 300000));
    CHECK(idle_timer_due(&timer, true, 0, 550000, 300000));
}

static void activity_pushes_the_limit_back(void)
{
    IdleTimer timer = {0};
    CHECK(!idle_timer_due(&timer, true, 0, 1000, 300000));
    CHECK(!idle_timer_due(&timer, true, 120000, 120000, 300000));
    CHECK(!idle_timer_due(&timer, true, 120000, 419999, 300000));
    CHECK(idle_timer_due(&timer, true, 120000, 420000, 300000));
}

static void a_zero_limit_never_fires(void)
{
    IdleTimer timer = {0};
    CHECK(!idle_timer_due(&timer, true, 0, 1000, 0));
    CHECK(!idle_timer_due(&timer, true, 0, 99000000, 0));
}

static void the_count_survives_the_clock_wrap(void)
{
    IdleTimer timer = {0};
    uint32_t start = UINT32_MAX - 1000;
    CHECK(!idle_timer_due(&timer, true, start, start, 5000));
    CHECK(!idle_timer_due(&timer, true, start, start + 4999, 5000));
    CHECK(idle_timer_due(&timer, true, start, start + 5000, 5000));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(the_timer_fires_once_after_the_limit),
        TEST_CASE(leaving_the_idle_state_starts_the_count_again),
        TEST_CASE(activity_pushes_the_limit_back),
        TEST_CASE(a_zero_limit_never_fires),
        TEST_CASE(the_count_survives_the_clock_wrap),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

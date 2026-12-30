#include <string.h>

#include "check.h"
#include "default_theme.h"
#include "screens/stopwatch_screen.h"

enum {
    START_MS = 1000
};

static StopwatchScreen stopwatch;
static const KeyEvent OK = {KEY_PLAY, KEY_GESTURE_PRESS};
static const KeyEvent DOWN = {KEY_WHEEL_DOWN, KEY_GESTURE_PRESS};
static const KeyEvent UP = {KEY_WHEEL_UP, KEY_GESTURE_PRESS};

static Screen *open_stopwatch(void)
{
    Screen *screen = stopwatch_screen_init(&stopwatch, &DEFAULT_THEME);
    screen->enter(screen->context, START_MS);
    return screen;
}

static bool shows(Screen *screen, uint32_t now_ms, const char *text)
{
    screen->update(screen->context, now_ms);
    return strcmp(text, stopwatch_screen_text(&stopwatch)) == 0;
}

static void the_stopwatch_waits_for_ok_and_shows_tenths(void)
{
    Screen *screen = open_stopwatch();
    CHECK(shows(screen, START_MS + 5000, "0:00.0"));
    screen->handle_key(screen->context, OK, START_MS + 5000);
    CHECK(stopwatch.running);
    CHECK(shows(screen, START_MS + 5000 + 7999, "0:07.9"));
    CHECK(shows(screen, START_MS + 5000 + 61250, "1:01.2"));
    CHECK(shows(screen, START_MS + 5000 + 3723400, "1:02:03.4"));
}

static void ok_pauses_and_resumes_without_losing_time(void)
{
    Screen *screen = open_stopwatch();
    screen->handle_key(screen->context, OK, START_MS);
    screen->handle_key(screen->context, OK, START_MS + 2500);
    CHECK(!stopwatch.running);
    CHECK(shows(screen, START_MS + 9000, "0:02.5"));
    screen->handle_key(screen->context, OK, START_MS + 9000);
    CHECK(shows(screen, START_MS + 10000, "0:03.5"));
}

static void the_second_button_takes_laps_while_running_and_resets_when_paused(void)
{
    Screen *screen = open_stopwatch();
    screen->handle_key(screen->context, OK, START_MS);
    screen->handle_key(screen->context, DOWN, START_MS);
    CHECK_EQUAL(1, stopwatch.selected);
    screen->handle_key(screen->context, OK, START_MS + 3000);
    CHECK(strcmp("Lap 1   0:03.0", stopwatch.lap) == 0);
    screen->handle_key(screen->context, OK, START_MS + 4500);
    CHECK(strcmp("Lap 2   0:01.5", stopwatch.lap) == 0);
    CHECK(stopwatch.running);
    screen->handle_key(screen->context, UP, START_MS + 5000);
    screen->handle_key(screen->context, OK, START_MS + 5000);
    CHECK(!stopwatch.running);
    screen->handle_key(screen->context, DOWN, START_MS + 6000);
    screen->handle_key(screen->context, OK, START_MS + 6000);
    CHECK(shows(screen, START_MS + 9000, "0:00.0"));
    CHECK_EQUAL(0, stopwatch.laps);
    CHECK_EQUAL(0, stopwatch.lap[0]);
    CHECK(screen == &stopwatch.screen);
}

static void leaving_and_coming_back_keeps_it_running(void)
{
    Screen *screen = open_stopwatch();
    screen->handle_key(screen->context, OK, START_MS);
    CHECK_EQUAL(SCREEN_ACTION_POP,
                screen->handle_key(screen->context, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, START_MS + 100).type);
    screen->enter(screen->context, START_MS + 60000);
    CHECK(stopwatch.running);
    CHECK(shows(screen, START_MS + 60000, "1:00.0"));
}

static void the_stopwatch_takes_ok_at_once_and_stays_open_on_wake(void)
{
    Screen *screen = open_stopwatch();
    CHECK(screen->stays_on_wake);
    CHECK_EQUAL(SCREEN_DOUBLE_OK_NONE, screen->double_ok);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(the_stopwatch_waits_for_ok_and_shows_tenths),
        TEST_CASE(ok_pauses_and_resumes_without_losing_time),
        TEST_CASE(the_second_button_takes_laps_while_running_and_resets_when_paused),
        TEST_CASE(leaving_and_coming_back_keeps_it_running),
        TEST_CASE(the_stopwatch_takes_ok_at_once_and_stays_open_on_wake),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

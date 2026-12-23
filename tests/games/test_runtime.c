#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "check.h"
#include "gs_host.h"
#include "hello.h"

static char card[256];

static const char LONG_TEXT[] = "MMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMM";

static void open_host(void)
{
    gs_host_open(&hello_game, "hello", card);
    gs_host_frames(4);
}

static void text_running_off_a_box_stays_in_the_buffer(void)
{
    open_host();
    CHECK(gs_begin(0, 0, GS_W, GS_BOX_PIXELS / GS_W, GS_RGB(0, 0, 0)));
    int w = gs_text(0, 0, LONG_TEXT, GS_FONT_BIG_2X, GS_RGB(255, 255, 255), GS_NONE);
    CHECK(w > 3 * GS_W);
    gs_text(-2 * GS_W, 2, LONG_TEXT, GS_FONT_BIG_3X, GS_RGB(255, 0, 0), GS_NONE);
    gs_end();
    int lit = 0;
    for (int x = 0; x < GS_W; x++) {
        lit += gs_host_pixel(x, 10) != GS_RGB(0, 0, 0);
    }
    CHECK(lit > 0);
}

static void text_running_off_the_screen_stays_in_the_buffer(void)
{
    open_host();
    gs_text(GS_W - 30, 100, LONG_TEXT, GS_FONT_BIG_3X, GS_RGB(255, 255, 255), GS_RGB(0, 0, 0));
    gs_text(10, GS_H - 8, LONG_TEXT, GS_FONT_BIG_3X, GS_RGB(255, 255, 255), GS_RGB(0, 0, 0));
    int lit = 0;
    for (int x = GS_W - 30; x < GS_W; x++) {
        for (int y = 100; y < 100 + gs_text_height(GS_FONT_BIG_3X); y++) {
            lit += gs_host_pixel(x, y) != GS_RGB(0, 0, 0);
        }
    }
    CHECK(lit > 0);
}

static void the_open_box_is_the_buffer(void)
{
    open_host();
    int x = 0, y = 0, w = 0, h = 0;
    CHECK(!gs_box_area(&x, &y, &w, &h));
    CHECK(gs_begin(GS_W - 20, 50, 40, 10, GS_NONE));
    CHECK(gs_box_area(&x, &y, &w, &h));
    CHECK_EQUAL(GS_W - 20, x);
    CHECK_EQUAL(50, y);
    CHECK_EQUAL(20, w);
    CHECK_EQUAL(10, h);
    GsColor *box = gs_buffer();
    for (int i = 0; i < w * h; i++) {
        box[i] = GS_RGB(0, 0, 255);
    }
    box[3 * w + 5] = GS_RGB(255, 0, 0);
    gs_fill(x + 10, y + 1, 1, 1, GS_RGB(0, 255, 0));
    gs_end();
    CHECK(!gs_box_area(&x, &y, &w, &h));
    CHECK_EQUAL(GS_RGB(0, 0, 255), gs_host_pixel(GS_W - 20, 50));
    CHECK_EQUAL(GS_RGB(255, 0, 0), gs_host_pixel(GS_W - 15, 53));
    CHECK_EQUAL(GS_RGB(0, 255, 0), gs_host_pixel(GS_W - 10, 51));
}

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-runtime-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    static const TestCase CASES[] = {
        TEST_CASE(text_running_off_a_box_stays_in_the_buffer),
        TEST_CASE(text_running_off_the_screen_stays_in_the_buffer),
        TEST_CASE(the_open_box_is_the_buffer),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

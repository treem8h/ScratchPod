#include "check.h"
#include "ui/header.h"
#include "ui_test_canvas.h"
#include "ui_test_theme.h"

static void the_header_is_a_silver_gloss_from_white_down(void)
{
    Canvas canvas = ui_test_canvas();
    header_draw(&canvas, &TEST_THEME, "");
    Color top = canvas_pixel_at(&canvas, 0, 0);
    Color bottom = canvas_pixel_at(&canvas, 0, TEST_HEADER_HEIGHT - 2);
    CHECK(((top >> 5) & 63) > ((bottom >> 5) & 63));
    CHECK(((top >> 5) & 63) > 50);
}

static void a_dark_line_separates_the_header_from_the_content(void)
{
    Canvas canvas = ui_test_canvas();
    header_draw(&canvas, &TEST_THEME, "");
    Rect divider = {0, TEST_HEADER_HEIGHT - 1, TEST_SCREEN_WIDTH, 1};
    CHECK(ui_test_area_has_only(&canvas, divider, COLOR_RGB(115, 114, 119)));
}

static void the_title_starts_at_the_left_like_the_ipod(void)
{
    Canvas canvas = ui_test_canvas();
    header_draw(&canvas, &TEST_THEME, "A");
    Rect left_half = {0, 0, TEST_SCREEN_WIDTH / 2, TEST_HEADER_HEIGHT};
    Rect right_half = {TEST_SCREEN_WIDTH / 2, 0, TEST_SCREEN_WIDTH / 2, TEST_HEADER_HEIGHT};
    CHECK(ui_test_area_has_color(&canvas, left_half, TEST_THEME.colors.header_text));
    CHECK(!ui_test_area_has_color(&canvas, right_half, TEST_THEME.colors.header_text));
}

static void a_long_title_stays_clear_of_the_status_icons(void)
{
    Canvas canvas = ui_test_canvas();
    header_draw(&canvas, &TEST_THEME, "ABABABABABABAB");
    Rect right = {TEST_SCREEN_WIDTH - TEST_HEADER_INSET, 0, TEST_HEADER_INSET, TEST_HEADER_HEIGHT};
    CHECK(!ui_test_area_has_color(&canvas, right, TEST_THEME.colors.header_text));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(the_header_is_a_silver_gloss_from_white_down),
        TEST_CASE(a_dark_line_separates_the_header_from_the_content),
        TEST_CASE(the_title_starts_at_the_left_like_the_ipod),
        TEST_CASE(a_long_title_stays_clear_of_the_status_icons),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

#include "check.h"
#include "ui/toast.h"
#include "ui_test_canvas.h"
#include "ui_test_theme.h"

#include <stdbool.h>

enum {
    NOW_MS = 1000
};

static void a_new_toast_is_hidden(void)
{
    Toast toast = {0};
    CHECK(!toast.visible);
}

static void a_shown_toast_lasts_its_duration(void)
{
    Toast toast = {0};
    toast_show(&toast, "A", NOW_MS);
    toast_update(&toast, NOW_MS + TOAST_DURATION_MS - 1);
    CHECK(toast.visible);
    toast_update(&toast, NOW_MS + TOAST_DURATION_MS);
    CHECK(!toast.visible);
}

static Color screen_pixels[240 * 320];

static Theme big_theme(void)
{
    Theme theme = TEST_THEME;
    theme.metrics.screen_width = 240;
    theme.metrics.screen_height = 320;
    return theme;
}

static Canvas white_screen(void)
{
    for (int i = 0; i < 240 * 320; i++) {
        screen_pixels[i] = 0xFFFF;
    }
    return canvas_make(screen_pixels, (Rect){0, 0, 240, 320});
}

static bool area_has(Rect area, bool dark)
{
    for (int y = area.y; y < area.y + area.height; y++) {
        for (int x = area.x; x < area.x + area.width; x++) {
            Color c = screen_pixels[y * 240 + x];
            if (dark ? (c >> 11) < 10 : c == 0xFFFF) {
                return true;
            }
        }
    }
    return false;
}

static void a_visible_toast_paints_a_centred_hud(void)
{
    Theme theme = big_theme();
    Toast toast = {0};
    toast_show_icon(&toast, "Connect Headphones", TOAST_ICON_HEADPHONES, NOW_MS);
    Canvas canvas = white_screen();
    toast_draw(&toast, &canvas, &theme);
    Rect area = toast_area(&toast, &theme);
    CHECK_EQUAL(150, area.width);
    CHECK_EQUAL(120, area.height);
    CHECK_EQUAL((240 - 150) / 2, area.x);
    CHECK_EQUAL((320 - 120) / 2, area.y);
    Rect inner = {area.x + 12, area.y + 12, area.width - 24, area.height - 24};
    CHECK(area_has(inner, true));
    CHECK(area_has(inner, false));
    CHECK(!area_has((Rect){0, 0, 240, area.y}, true));
}

static void long_text_widens_the_hud_but_keeps_a_margin(void)
{
    Theme theme = big_theme();
    Toast toast = {0};
    toast_show(&toast,
               "AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA "
               "AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA AAAAAAAAAA",
               NOW_MS);
    Rect area = toast_area(&toast, &theme);
    CHECK(area.width > 150);
    CHECK(area.width <= 240 - 24);
    CHECK(area.x >= 12);
    CHECK(area.y > 0 && area.y + area.height < 320);
}

static void a_hidden_toast_paints_nothing(void)
{
    Toast toast = {0};
    toast_show(&toast, "AB", NOW_MS);
    toast_update(&toast, NOW_MS + TOAST_DURATION_MS);
    Canvas canvas = ui_test_canvas();
    Rect screen = {0, 0, TEST_SCREEN_WIDTH, TEST_SCREEN_HEIGHT};
    toast_draw(&toast, &canvas, &TEST_THEME);
    CHECK(!ui_test_area_has_color(&canvas, screen, TEST_THEME.colors.header_background));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_new_toast_is_hidden),
        TEST_CASE(a_shown_toast_lasts_its_duration),
        TEST_CASE(a_visible_toast_paints_a_centred_hud),
        TEST_CASE(long_text_widens_the_hud_but_keeps_a_margin),
        TEST_CASE(a_hidden_toast_paints_nothing),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

#include "check.h"
#include "ui/header.h"
#include "ui/status_bar.h"
#include "ui_test_theme.h"

enum {
    WIDTH = 240,
    HEIGHT = 24,
    HALF_BATTERY = 50,
    LOW_BATTERY = 10
};

static Color pixels[WIDTH * HEIGHT];

static Theme status_theme(void)
{
    Theme theme = TEST_THEME;
    theme.metrics.screen_width = WIDTH;
    theme.metrics.screen_height = 320;
    theme.metrics.header_height = HEIGHT;
    theme.metrics.status_icon_size = 10;
    theme.metrics.padding = 10;
    return theme;
}

static Canvas draw_status(StatusBarState state)
{
    Theme theme = status_theme();
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, WIDTH, HEIGHT});
    header_draw(&canvas, &theme, "");
    status_bar_draw(&canvas, &theme, state);
    return canvas;
}

static bool has_color(const Canvas *canvas, Rect area, Color color)
{
    for (int y = area.y; y < area.y + area.height; y++) {
        for (int x = area.x; x < area.x + area.width; x++) {
            if (canvas_pixel_at(canvas, x, y) == color) {
                return true;
            }
        }
    }
    return false;
}

static uint32_t area_sum(const Canvas *canvas, Rect area)
{
    uint32_t sum = 0;
    for (int y = area.y; y < area.y + area.height; y++) {
        for (int x = area.x; x < area.x + area.width; x++) {
            sum = sum * 31u + canvas_pixel_at(canvas, x, y);
        }
    }
    return sum;
}

static const Rect BATTERY = {WIDTH - 39, 5, 26, 13};
static const Rect PLAY = {WIDTH - 61, 4, 15, 14};

static StatusBarState battery_at(uint8_t percent, bool charging)
{
    return (StatusBarState){.battery_known = true, .battery_percent = percent,
                            .charging = charging};
}

static void the_ipod_battery_sits_at_the_right(void)
{
    Canvas canvas = draw_status(battery_at(HALF_BATTERY, false));
    CHECK(has_color(&canvas, BATTERY, COLOR_RGB(118, 130, 104)));
    uint32_t known = area_sum(&canvas, BATTERY);
    canvas = draw_status((StatusBarState){0});
    CHECK(!has_color(&canvas, BATTERY, COLOR_RGB(118, 130, 104)));
    CHECK(area_sum(&canvas, BATTERY) != known);
}

static void a_low_battery_is_red_and_charging_is_not(void)
{
    Theme theme = status_theme();
    Canvas canvas = draw_status(battery_at(LOW_BATTERY, false));
    CHECK(has_color(&canvas, BATTERY, theme.colors.danger));
    canvas = draw_status(battery_at(LOW_BATTERY, true));
    CHECK(!has_color(&canvas, BATTERY, theme.colors.danger));
}

static void the_play_and_pause_glyphs_sit_left_of_the_battery(void)
{
    Canvas canvas = draw_status((StatusBarState){0});
    uint32_t idle = area_sum(&canvas, PLAY);
    canvas = draw_status((StatusBarState){.playback = STATUS_PLAYBACK_PLAYING});
    uint32_t playing = area_sum(&canvas, PLAY);
    canvas = draw_status((StatusBarState){.playback = STATUS_PLAYBACK_PAUSED});
    uint32_t paused = area_sum(&canvas, PLAY);
    CHECK(playing != idle);
    CHECK(paused != idle);
    CHECK(paused != playing);
}

static void the_fill_follows_the_charge(void)
{
    CHECK_EQUAL(0, status_bar_battery_fill_width(0, 16));
    CHECK_EQUAL(1, status_bar_battery_fill_width(1, 16));
    CHECK_EQUAL(8, status_bar_battery_fill_width(HALF_BATTERY, 16));
    CHECK_EQUAL(16, status_bar_battery_fill_width(100, 16));
    CHECK_EQUAL(16, status_bar_battery_fill_width(250, 16));
}

static int tint(const Canvas *canvas, Rect area)
{
    int most = -64;
    for (int y = area.y; y < area.y + area.height; y++) {
        for (int x = area.x; x < area.x + area.width; x++) {
            Color c = canvas_pixel_at(canvas, x, y);
            int blue = (c & 31) * 2;
            int red = (c >> 11) * 2;
            most = blue - red > most ? blue - red : most;
        }
    }
    return most;
}

static bool differs(const Canvas *with, Rect area)
{
    StatusBarState off = {0};
    static Color plain[WIDTH * HEIGHT];
    Canvas reference = canvas_make(plain, (Rect){0, 0, WIDTH, HEIGHT});
    Theme theme = status_theme();
    header_draw(&reference, &theme, "");
    status_bar_draw(&reference, &theme, off);
    for (int y = area.y; y < area.y + area.height; y++) {
        for (int x = area.x; x < area.x + area.width; x++) {
            if (canvas_pixel_at(with, x, y) != canvas_pixel_at(&reference, x, y)) {
                return true;
            }
        }
    }
    return false;
}

static void bluetooth_is_hidden_off_grey_disconnected_and_glossy_blue_connected(void)
{
    Rect icon = {WIDTH - 61 - 4 - 10, 4, 10, 14};
    StatusBarState state = {0};
    Canvas canvas = draw_status(state);
    CHECK(!differs(&canvas, icon));
    state.bluetooth_on = true;
    canvas = draw_status(state);
    CHECK(differs(&canvas, icon));
    CHECK(tint(&canvas, icon) < 12);
    state.now_ms = 500;
    canvas = draw_status(state);
    CHECK(differs(&canvas, icon));
    state.bluetooth_connected = true;
    canvas = draw_status(state);
    CHECK(tint(&canvas, icon) > 30);
    state.bluetooth_on = false;
    canvas = draw_status(state);
    CHECK(!differs(&canvas, icon));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(the_ipod_battery_sits_at_the_right),
        TEST_CASE(a_low_battery_is_red_and_charging_is_not),
        TEST_CASE(the_play_and_pause_glyphs_sit_left_of_the_battery),
        TEST_CASE(the_fill_follows_the_charge),
        TEST_CASE(bluetooth_is_hidden_off_grey_disconnected_and_glossy_blue_connected),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

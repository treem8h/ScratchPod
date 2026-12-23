#include "ui/status_bar.h"

#include "core/string_builder.h"
#include "gfx/text.h"
#include "ui/glyphs.h"
#include "ui/icons.h"
#include "ui/label.h"

enum {
    BORDER = 1,
    FILL_INSET = 2,
    FULL_PERCENT = 100,
    IPOD_BATTERY_WIDTH = 26,
    IPOD_BATTERY_HEIGHT = 13,
    IPOD_BATTERY_INSET = 13 + IPOD_BATTERY_WIDTH,
    IPOD_BATTERY_Y = 5,
    IPOD_PLAY_INSET = IPOD_BATTERY_INSET + 7 + 15,
    IPOD_PLAY_Y = 4
};

static int icon_top(const Theme *theme)
{
    return (theme->metrics.header_height - theme->metrics.status_icon_size) / 2 + 1;
}

Rect status_bar_playback_area(const Theme *theme)
{
    int size = theme->metrics.status_icon_size;
    return (Rect){theme->metrics.padding, icon_top(theme), size, size};
}

Rect status_bar_bluetooth_area(const Theme *theme)
{
    Rect playback = status_bar_playback_area(theme);
    return (Rect){playback.x + playback.width + 4, playback.y,
                  playback.width, playback.height};
}

int status_bar_battery_fill_width(uint8_t percent, int inner_width)
{
    int clamped = percent < FULL_PERCENT ? percent : FULL_PERCENT;
    int width = clamped * inner_width / FULL_PERCENT;
    return clamped > 0 && width == 0 ? 1 : width;
}

static void draw_outline(Canvas *canvas, Rect body, Color color)
{
    canvas_fill_rect(canvas, (Rect){body.x, body.y, body.width, BORDER}, color);
    canvas_fill_rect(canvas, (Rect){body.x, body.y + body.height - BORDER, body.width, BORDER},
                     color);
    canvas_fill_rect(canvas, (Rect){body.x, body.y, BORDER, body.height}, color);
    canvas_fill_rect(canvas, (Rect){body.x + body.width - BORDER, body.y, BORDER, body.height},
                     color);
}

static void draw_ipod_battery(Canvas *canvas, const Theme *theme, StatusBarState state)
{
    static const struct {
        uint8_t rows;
        Color from;
        Color to;
    } BANDS[] = {
        {3, COLOR_RGB(170, 208, 150), COLOR_RGB(213, 254, 184)},
        {3, COLOR_RGB(198, 245, 167), COLOR_RGB(159, 226, 118)},
        {3, COLOR_RGB(109, 174, 70), COLOR_RGB(79, 138, 41)},
        {2, COLOR_RGB(84, 141, 49), COLOR_RGB(85, 125, 59)},
    };
    Rect body = {theme->metrics.screen_width - IPOD_BATTERY_INSET, IPOD_BATTERY_Y, IPOD_BATTERY_WIDTH, IPOD_BATTERY_HEIGHT};
    Rect inner = {body.x + 1, body.y + 1, body.width - 2, body.height - 2};
    Color edge = COLOR_RGB(118, 130, 104);
    canvas_fill_rect(canvas, inner, COLOR_RGB(230, 234, 228));
    draw_outline(canvas, body, edge);
    canvas_fill_rect(canvas, (Rect){body.x + body.width, body.y + 3, 2, body.height - 6},
                     COLOR_RGB(138, 143, 139));
    inner.width = status_bar_battery_fill_width(state.battery_percent, inner.width);
    if (!state.charging && state.battery_percent <= STATUS_BAR_LOW_BATTERY_PERCENT) {
        canvas_fill_rect(canvas, inner, theme->colors.danger);
    } else {
        for (unsigned band = 0; band < sizeof BANDS / sizeof BANDS[0]; band++) {
            canvas_fill_gradient(canvas, (Rect){inner.x, inner.y, inner.width, BANDS[band].rows},
                                 BANDS[band].from, BANDS[band].to);
            inner.y += BANDS[band].rows;
        }
    }
    if (state.charging) {
        icon_draw_bolt(canvas, (Rect){body.x + 10, body.y + 1, 6, body.height - 2}, edge);
    }
}

void status_bar_draw(Canvas *canvas, const Theme *theme, StatusBarState state)
{
    int play_x = theme->metrics.screen_width - IPOD_PLAY_INSET;
    if (state.playback != STATUS_PLAYBACK_NONE) {
        glyph_draw(canvas,
                   state.playback == STATUS_PLAYBACK_PLAYING ? &GLYPH_STATUS_PLAY
                                                             : &GLYPH_STATUS_PAUSE,
                   (Point){play_x, IPOD_PLAY_Y}, COLOR_RGB(40, 110, 158), COLOR_RGB(68, 196, 244),
                   COLOR_RGB(58, 126, 170));
    }
    if (state.bluetooth_on) {
        bool blue = state.bluetooth_connected;
        glyph_draw(canvas, &GLYPH_STATUS_BLUETOOTH, (Point){play_x - 4 - GLYPH_STATUS_BLUETOOTH.width, IPOD_PLAY_Y},
                   blue ? COLOR_RGB(40, 110, 158) : COLOR_RGB(110, 112, 116),
                   blue ? COLOR_RGB(68, 196, 244) : COLOR_RGB(178, 180, 184),
                   blue ? COLOR_RGB(58, 126, 170) : COLOR_RGB(128, 130, 134));
    }
    if (state.battery_known) {
        draw_ipod_battery(canvas, theme, state);
    }
}

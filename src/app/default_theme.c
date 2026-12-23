#include "default_theme.h"

#include "fonts/fonts.h"
#include "hal/display.h"

Theme APP_THEME;

void app_theme_reset(void)
{
    APP_THEME = DEFAULT_THEME;
}

const Theme DEFAULT_THEME = {
    .colors =
        {
            .background = COLOR_RGB(247, 248, 250),
            .text = COLOR_RGB(16, 22, 28),
            .text_secondary = COLOR_RGB(68, 76, 86),
            .text_tertiary = COLOR_RGB(94, 102, 112),
            .selection_background = COLOR_RGB(0, 112, 207),
            .selection_top = COLOR_RGB(63, 189, 249),
            .selection_shine = COLOR_RGB(141, 220, 255),
            .selection_text = COLOR_RGB(255, 255, 255),
            .header_background = COLOR_RGB(159, 168, 179),
            .header_top = COLOR_RGB(246, 248, 251),
            .header_text = COLOR_RGB(29, 37, 47),
            .divider = COLOR_RGB(173, 181, 191),
            .scrollbar_thumb = COLOR_RGB(114, 131, 151),
            .danger = COLOR_RGB(194, 37, 33),
            .success = COLOR_RGB(39, 149, 72),
            .chevron = COLOR_RGB(95, 109, 128),
        },
    .fonts =
        {
            .title = &FONT_INTER_SEMIBOLD_16,
            .body = &FONT_INTER_SEMIBOLD_16,
            .small = &FONT_INTER_REGULAR_12,
        },
    .metrics =
        {
            .screen_width = HAL_DISPLAY_WIDTH,
            .screen_height = HAL_DISPLAY_HEIGHT,
            .header_height = 24,
            .header_inset = 68,
            .row_height = 24,
            .padding = 10,
            .scrollbar_width = 3,
            .scrollbar_inset = 2,
            .detail_gap = 8,
            .status_icon_size = 10,
        },
    .marquee = {.pause_ms = 1200, .speed_px_per_s = 40, .gap_px = 32},
};

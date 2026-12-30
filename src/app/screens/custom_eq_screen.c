#include "screens/custom_eq_screen.h"

#include "core/string_builder.h"
#include "screens/now_playing_screen.h"
#include "ui/glyphs.h"
#include "ui/header.h"
#include "ui/label.h"

enum {
    SLIDER_WIDTH = 17,
    GLOSS_BANDS = 5,
    DB_PIXELS = 6,
    TRACK_HEIGHT = (EQ_GAIN_MAX - EQ_GAIN_MIN) * DB_PIXELS + 1,
    VALUE_GAP = 18,
    TRACK_OFFSET = 30,
    LABEL_GAP = 6,
    TEXT_HEIGHT = 14,
    RESET_OFFSET = 36,
    HINT_OFFSET = 18
};

static void save_and_apply(CustomEqScreen *screen)
{
    settings_store_apply_eq(&screen->store->settings);
    settings_store_save(screen->store);
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    (void)now_ms;
    CustomEqScreen *screen = context;
    Settings *settings = &screen->store->settings;
    bool step = event.gesture == KEY_GESTURE_PRESS || event.gesture == KEY_GESTURE_REPEAT;
    bool wheel = event.key == KEY_WHEEL_DOWN || event.key == KEY_WHEEL_UP;
    if (wheel && step && screen->selected < EQ_BAND_COUNT) {
        int8_t *gain = &settings->eq_gains[screen->selected];
        int next = *gain + (event.key == KEY_WHEEL_DOWN ? 1 : -1);
        if (next >= EQ_GAIN_MIN && next <= EQ_GAIN_MAX) {
            *gain = (int8_t)next;
            settings_store_apply_eq(settings);
        }
    } else if (event.key == KEY_PLAY && event.gesture == KEY_GESTURE_PRESS) {
        if (screen->selected == CUSTOM_EQ_RESET) {
            for (int band = 0; band < EQ_BAND_COUNT; band++) settings->eq_gains[band] = 0;
            save_and_apply(screen);
        }
        screen->selected = (screen->selected + 1) % CUSTOM_EQ_ITEM_COUNT;
    } else if (event.key == KEY_BACK && event.gesture == KEY_GESTURE_PRESS) {
        save_and_apply(screen);
        return screen_action_pop();
    }
    return screen_action_none();
}

static void enter(void *context, uint32_t now_ms)
{
    (void)now_ms;
    CustomEqScreen *screen = context;
    screen->selected = 0;
}

static void draw_gloss(Canvas *canvas, int x, int top, int bottom, int part)
{
    int column = 0;
    for (int band = 0; band < GLOSS_BANDS; band++) {
        const BarBand *b = &IPOD_BAR_BANDS[part][band];
        for (int step = 0; step < b->rows; step++, column++) {
            canvas_fill_rect(canvas, (Rect){x + column, top, 1, bottom - top},
                             color_between(b->from, b->to, step, b->rows - 1));
        }
    }
}

static void draw_text(Canvas *canvas, TextStyle style, Rect box, const char *text)
{
    label_draw(canvas, style, (Label){.area = label_centered_area(style.font, box, text), .text = text});
}

static void draw_band(const CustomEqScreen *screen, Canvas *canvas, int band, int top)
{
    const Theme *theme = screen->theme;
    int column = theme->metrics.screen_width / EQ_BAND_COUNT;
    int center = column * band + column / 2;
    int x = center - SLIDER_WIDTH / 2;
    int zero = top + TRACK_HEIGHT / 2;
    int gain = screen->store->settings.eq_gains[band];
    int level = zero - gain * DB_PIXELS;
    bool selected = band == screen->selected;

    draw_gloss(canvas, x, top, top + TRACK_HEIGHT, 0);
    if (gain > 0) {
        draw_gloss(canvas, x, level, zero, 1);
    } else if (gain < 0) {
        draw_gloss(canvas, x, zero + 1, level + 1, 1);
    }
    canvas_fill_rect(canvas, (Rect){x - 3, zero, SLIDER_WIDTH + 6, 1}, theme->colors.text_tertiary);
    if (selected) {
        glyph_draw(canvas, &GLYPH_SCRUBBER, (Point){center - 5, level - 5}, COLOR_RGB(80, 88, 100),
                   COLOR_RGB(52, 58, 68), COLOR_RGB(24, 28, 36));
    }

    char value[6];
    StringBuilder b = string_builder_make(value, sizeof value);
    if (gain != 0) string_builder_append_char(&b, gain > 0 ? '+' : '-');
    string_builder_append_unsigned(&b, (uint32_t)(gain < 0 ? -gain : gain));
    TextStyle style = {.font = theme->fonts.small,
                       .color = selected ? theme->colors.selection_background
                                         : theme->colors.text_secondary};
    draw_text(canvas, style, (Rect){center - column / 2, top - VALUE_GAP, column, TEXT_HEIGHT}, value);
    draw_text(canvas, style,
              (Rect){center - column / 2, top + TRACK_HEIGHT + LABEL_GAP, column, TEXT_HEIGHT},
              eq_band_name(band));
}

static void draw_reset(const CustomEqScreen *screen, Canvas *canvas, int y)
{
    const Theme *theme = screen->theme;
    const ThemeColors *colors = &theme->colors;
    Rect row = {0, y, theme->metrics.screen_width, theme->metrics.row_height};
    bool selected = screen->selected == CUSTOM_EQ_RESET;
    if (selected) {
        canvas_fill_rect(canvas, (Rect){row.x, row.y, row.width, 1}, colors->selection_shine);
        canvas_fill_gradient(canvas, (Rect){row.x, row.y + 1, row.width, row.height - 1},
                             colors->selection_top, colors->selection_background);
    } else {
        canvas_fill_rect(canvas, (Rect){row.x, row.y, row.width, 1}, colors->divider);
        canvas_fill_rect(canvas, (Rect){row.x, row.y + row.height, row.width, 1}, colors->divider);
    }
    TextStyle style = {.font = theme->fonts.body,
                       .color = selected ? colors->selection_text : colors->text};
    Rect area = {theme->metrics.padding, row.y, row.width - 2 * theme->metrics.padding, row.height};
    label_draw(canvas, style, (Label){.area = area, .text = "Reset"});
}

static void draw(void *context, Canvas *canvas)
{
    CustomEqScreen *screen = context;
    const Theme *theme = screen->theme;
    canvas_fill_rect(canvas, theme_content_area(theme), theme->colors.background);
    header_draw(canvas, theme, screen->screen.title);
    int top = theme->metrics.header_height + TRACK_OFFSET;
    for (int band = 0; band < EQ_BAND_COUNT; band++) {
        draw_band(screen, canvas, band, top);
    }
    int reset_y = top + TRACK_HEIGHT + RESET_OFFSET;
    draw_reset(screen, canvas, reset_y);
    TextStyle hint = {.font = theme->fonts.small, .color = theme->colors.text_tertiary};
    Rect hint_box = {0, reset_y + theme->metrics.row_height + HINT_OFFSET,
                     theme->metrics.screen_width, TEXT_HEIGHT};
    draw_text(canvas, hint, hint_box,
              screen->selected == CUSTOM_EQ_RESET ? "OK sets every band to 0"
                                                  : "Turn to adjust, OK for next");
}

Screen *custom_eq_screen_init(CustomEqScreen *custom_screen, SettingsStore *store,
                              const Theme *theme)
{
    custom_screen->store = store;
    custom_screen->theme = theme;
    custom_screen->selected = 0;
    custom_screen->screen = (Screen){
        .title = "Custom",
        .context = custom_screen,
        .double_ok = SCREEN_DOUBLE_OK_NONE,
        .stays_on_wake = true,
        .enter = enter,
        .handle_key = handle_key,
        .draw = draw,
    };
    return &custom_screen->screen;
}

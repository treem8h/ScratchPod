#include "screens/equalizer_screen.h"

#include <stddef.h>

#include "ui/header.h"
#include "ui/list_navigation.h"

static const char CHECK_MARK[] = "\xE2\x9C\x93";

int equalizer_current_row(const Settings *settings)
{
    if (!settings->eq_enabled) {
        return EQ_ROW_OFF;
    }
    return settings->eq_preset < EQ_PRESET_COUNT ? settings->eq_preset + 1 : EQ_ROW_CUSTOM;
}

static int row_count(const void *context)
{
    (void)context;
    return EQ_ROW_COUNT;
}

static const char *row_label(const void *context, int index)
{
    (void)context;
    if (index == EQ_ROW_OFF) {
        return "Off";
    }
    return eq_preset(index == EQ_ROW_CUSTOM ? EQ_PRESET_CUSTOM : index - 1)->name;
}

static const char *row_mark(const void *context, int index)
{
    const EqualizerScreen *screen = context;
    return equalizer_current_row(&screen->store->settings) == index ? CHECK_MARK : NULL;
}

static bool row_opens(const void *context, int index)
{
    (void)context;
    return index == EQ_ROW_CUSTOM;
}

static void start_custom(Settings *settings)
{
    if (!settings->eq_custom_set) {
        for (int band = 0; band < EQ_BAND_COUNT; band++) {
            settings->eq_gains[band] =
                settings->eq_enabled ? settings_eq_gains(settings)[band] : 0;
        }
        settings->eq_custom_set = true;
    }
    settings->eq_preset = EQ_PRESET_CUSTOM;
}

static ScreenAction select_row(void *context, int index)
{
    EqualizerScreen *screen = context;
    Settings *settings = &screen->store->settings;
    if (index == EQ_ROW_CUSTOM) {
        start_custom(settings);
    } else if (index != EQ_ROW_OFF) {
        settings->eq_preset = (uint8_t)(index - 1);
    }
    settings->eq_enabled = index != EQ_ROW_OFF;
    settings_store_apply_eq(settings);
    settings_store_save(screen->store);
    if (index == EQ_ROW_CUSTOM) {
        return screen_action_push(
            custom_eq_screen_init(&screen->custom_eq, screen->store, screen->theme));
    }
    return screen_action_pop();
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    EqualizerScreen *screen = context;
    screen->now_ms = now_ms;
    ListSelection selection = {.select = select_row, .hold = NULL, .context = screen};
    return list_navigation_handle(&screen->list, event, now_ms, selection);
}

static void enter(void *context, uint32_t now_ms)
{
    EqualizerScreen *screen = context;
    screen->now_ms = now_ms;
    list_view_select(&screen->list, equalizer_current_row(&screen->store->settings), now_ms);
}

static void update(void *context, uint32_t now_ms)
{
    EqualizerScreen *screen = context;
    screen->now_ms = now_ms;
}

static void draw(void *context, Canvas *canvas)
{
    EqualizerScreen *screen = context;
    const Theme *theme = screen->theme;
    header_draw(canvas, theme, screen->screen.title);
    list_view_draw(&screen->list, canvas, theme_content_area(theme), screen->now_ms);
}

Screen *equalizer_screen_init(EqualizerScreen *eq_screen, SettingsStore *store,
                              const Theme *theme)
{
    eq_screen->store = store;
    eq_screen->theme = theme;
    eq_screen->now_ms = 0;
    eq_screen->model = (ListModel){
        .context = eq_screen,
        .count = row_count,
        .label = row_label,
        .detail = row_mark,
        .opens = row_opens,
    };
    list_view_init(&eq_screen->list, &eq_screen->model, theme, 0);
    eq_screen->screen = (Screen){
        .title = "EQ",
        .context = eq_screen,
        .stays_on_wake = true,
        .enter = enter,
        .handle_key = handle_key,
        .update = update,
        .draw = draw,
    };
    return &eq_screen->screen;
}

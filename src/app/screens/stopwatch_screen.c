#include "stopwatch_screen.h"

#include "core/format.h"
#include "core/string_builder.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/navigation.h"

enum {
    TIME_TOP = 70,
    LAP_TOP = 118,
    BUTTON_TOP = 200,
    BUTTON_HEIGHT = 36,
    LINE_HEIGHT = 24
};

static uint32_t elapsed(const StopwatchScreen *stopwatch, uint32_t now_ms)
{
    return stopwatch->total_ms + (stopwatch->running ? now_ms - stopwatch->started_ms : 0);
}

static void format_time(uint32_t ms, char *text, uint32_t capacity)
{
    format_duration(ms, text, capacity - 2);
    uint32_t length = 0;
    while (text[length] != '\0') length++;
    text[length] = '.';
    text[length + 1] = (char)('0' + ms / 100 % 10);
    text[length + 2] = '\0';
}

static void refresh(StopwatchScreen *stopwatch, uint32_t now_ms)
{
    format_time(elapsed(stopwatch, now_ms), stopwatch->text, sizeof stopwatch->text);
}

static void enter(void *context, uint32_t now_ms)
{
    refresh(context, now_ms);
}

static void press(StopwatchScreen *stopwatch, uint32_t now_ms)
{
    uint32_t total = elapsed(stopwatch, now_ms);
    if (stopwatch->selected == 0) {
        stopwatch->total_ms = total;
        stopwatch->started_ms = now_ms;
        stopwatch->running = !stopwatch->running;
    } else if (stopwatch->running) {
        stopwatch->laps++;
        StringBuilder builder = string_builder_make(stopwatch->lap, sizeof stopwatch->lap);
        string_builder_append(&builder, "Lap ");
        string_builder_append_unsigned(&builder, stopwatch->laps);
        string_builder_append(&builder, "   ");
        format_time(total - stopwatch->lap_ms, stopwatch->text, sizeof stopwatch->text);
        string_builder_append(&builder, stopwatch->text);
        stopwatch->lap_ms = total;
    } else {
        *stopwatch = (StopwatchScreen){.screen = stopwatch->screen, .theme = stopwatch->theme};
    }
    refresh(stopwatch, now_ms);
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    StopwatchScreen *stopwatch = context;
    Navigation navigation = navigation_from_key(event);
    if (navigation.intent == NAVIGATION_NEXT || navigation.intent == NAVIGATION_PREVIOUS) {
        stopwatch->selected = navigation.intent == NAVIGATION_NEXT;
        return screen_action_none();
    }
    if (navigation.intent == NAVIGATION_SELECT) {
        press(stopwatch, now_ms);
        return screen_action_none();
    }
    return navigation_exit_action(event);
}

static void update(void *context, uint32_t now_ms)
{
    refresh(context, now_ms);
}

static void draw_centered(Canvas *canvas, TextStyle style, Rect area, const char *text)
{
    label_draw(canvas, style,
               (Label){.area = label_centered_area(style.font, area, text), .text = text});
}

static void draw(void *context, Canvas *canvas)
{
    const StopwatchScreen *stopwatch = context;
    const Theme *theme = stopwatch->theme;
    Rect content = theme_content_area(theme);
    header_draw(canvas, theme, stopwatch->screen.title);
    TextStyle time = {.font = theme->fonts.title, .color = theme->colors.text};
    draw_centered(canvas, time, (Rect){content.x, TIME_TOP, content.width, LINE_HEIGHT},
                  stopwatch->text);
    TextStyle lap = {.font = theme->fonts.body, .color = theme->colors.text_secondary};
    draw_centered(canvas, lap, (Rect){content.x, LAP_TOP, content.width, LINE_HEIGHT}, stopwatch->lap);
    int pad = theme->metrics.padding;
    int width = (content.width - 3 * pad) / 2;
    const char *labels[2] = {stopwatch->running ? "Pause" : "Start", stopwatch->running ? "Lap" : "Reset"};
    for (int button = 0; button < 2; button++) {
        bool chosen = stopwatch->selected == button;
        Rect area = {content.x + pad + button * (width + pad), BUTTON_TOP, width, BUTTON_HEIGHT};
        canvas_fill_rect(canvas, area, chosen ? theme->colors.selection_background : theme->colors.divider);
        TextStyle style = {.font = theme->fonts.body,
                           .color = chosen ? theme->colors.selection_text : theme->colors.text};
        draw_centered(canvas, style, area, labels[button]);
    }
}

Screen *stopwatch_screen_init(StopwatchScreen *stopwatch, const Theme *theme)
{
    *stopwatch = (StopwatchScreen){.theme = theme};
    stopwatch->screen = (Screen){
        .title = "Stopwatch",
        .stays_on_wake = true,
        .double_ok = SCREEN_DOUBLE_OK_NONE,
        .context = stopwatch,
        .enter = enter,
        .handle_key = handle_key,
        .update = update,
        .draw = draw,
    };
    return &stopwatch->screen;
}

const char *stopwatch_screen_text(const StopwatchScreen *stopwatch)
{
    return stopwatch->text;
}

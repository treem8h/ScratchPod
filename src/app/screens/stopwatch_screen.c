#include "stopwatch_screen.h"

#include "core/format.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/navigation.h"

enum {
    TIME_TOP = 50,
    LINE_HEIGHT = 24
};

static void refresh(StopwatchScreen *stopwatch, uint32_t now_ms)
{
    format_duration(now_ms - stopwatch->started_ms, stopwatch->text, sizeof stopwatch->text);
}

static void enter(void *context, uint32_t now_ms)
{
    StopwatchScreen *stopwatch = context;
    stopwatch->started_ms = now_ms;
    refresh(stopwatch, now_ms);
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    (void)context;
    (void)now_ms;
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
}

Screen *stopwatch_screen_init(StopwatchScreen *stopwatch, const Theme *theme)
{
    *stopwatch = (StopwatchScreen){.theme = theme};
    stopwatch->screen = (Screen){
        .title = "Stopwatch",
        .stays_on_wake = true,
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

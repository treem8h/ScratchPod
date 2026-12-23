#include "clock_screen.h"

#include "core/string_builder.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/navigation.h"

enum {
    MS_PER_MINUTE = 60000,
    MS_PER_DAY = 86400000,
    FACE_X = 120,
    FACE_Y = 132,
    FACE_RADIUS = 80,
    RIM = 4,
    DIGITS_TOP = 228,
    HINT_TOP = 262,
    SINE_ONE = 127
};

static const int8_t SINE[16] = {0, 13, 26, 39, 52, 63, 75, 85, 94, 103, 110, 116, 121, 124, 126, 127};

static struct {
    bool set;
    uint32_t day_ms;
    uint32_t at_ms;
    uint32_t last_minute;
} state;

void clock_set(uint32_t now_ms, uint32_t minute_of_day)
{
    state.set = true;
    state.day_ms = minute_of_day % SETTINGS_MINUTES_PER_DAY * MS_PER_MINUTE;
    state.at_ms = now_ms;
    state.last_minute = minute_of_day;
}

bool clock_time_of_day(uint32_t now_ms, uint32_t *ms_of_day)
{
    *ms_of_day = (uint32_t)(((uint64_t)state.day_ms + (now_ms - state.at_ms)) % MS_PER_DAY);
    return state.set;
}

bool clock_alarm_armed(const Settings *settings)
{
    return state.set && settings->alarm_on;
}

bool clock_alarm_due(const Settings *settings, uint32_t now_ms)
{
    uint32_t ms = 0;
    if (!clock_time_of_day(now_ms, &ms) || ms / MS_PER_MINUTE == state.last_minute) {
        return false;
    }
    state.last_minute = ms / MS_PER_MINUTE;
    return settings->alarm_on && state.last_minute == settings->alarm_minute;
}

static int sine(int step)
{
    step = (step % 60 + 60) % 60;
    int value = SINE[step <= 15 ? step : step <= 30 ? 30 - step : step <= 45 ? step - 30 : 60 - step];
    return step > 30 ? -value : value;
}

static void disk(Canvas *canvas, int radius, Color color)
{
    int dx = radius;
    for (int dy = 0; dy <= radius; dy++) {
        while (dx * dx + dy * dy > radius * radius) {
            dx--;
        }
        canvas_fill_rect(canvas, (Rect){FACE_X - dx, FACE_Y - dy, 2 * dx + 1, 1}, color);
        canvas_fill_rect(canvas, (Rect){FACE_X - dx, FACE_Y + dy, 2 * dx + 1, 1}, color);
    }
}

static void hand(Canvas *canvas, int step, int from, int length, int width, Color color)
{
    for (int at = from; at <= length; at++) {
        int x = FACE_X + at * sine(step) / SINE_ONE;
        int y = FACE_Y - at * sine(step + 15) / SINE_ONE;
        canvas_fill_rect(canvas, (Rect){x - width / 2, y - width / 2, width, width}, color);
    }
}

static void draw_face(Canvas *canvas, uint32_t ms)
{
    Color dark = COLOR_RGB(30, 32, 36);
    disk(canvas, FACE_RADIUS, COLOR_RGB(170, 176, 186));
    disk(canvas, FACE_RADIUS - RIM, COLOR_RGB(255, 255, 255));
    for (int step = 0; step < 60; step += 5) {
        hand(canvas, step, FACE_RADIUS - 14, FACE_RADIUS - 8, step % 15 == 0 ? 4 : 2, dark);
    }
    uint32_t seconds = ms / 1000;
    hand(canvas, (int)(seconds / 720 % 60), 0, FACE_RADIUS - 34, 5, dark);
    hand(canvas, (int)(seconds / 60 % 60), 0, FACE_RADIUS - 16, 3, dark);
    hand(canvas, (int)(seconds % 60), 0, FACE_RADIUS - 12, 1, COLOR_RGB(214, 40, 40));
    canvas_fill_rect(canvas, (Rect){FACE_X - 3, FACE_Y - 3, 7, 7}, dark);
}

static void append_two(StringBuilder *builder, uint32_t value)
{
    string_builder_append_char(builder, (char)('0' + value / 10));
    string_builder_append_char(builder, (char)('0' + value % 10));
}

static void draw_centered(Canvas *canvas, TextStyle style, int top, const char *text)
{
    label_draw(canvas, style, (Label){label_centered_area(style.font, (Rect){0, top, 240, 24}, text), text});
}

static void draw(void *context, Canvas *canvas)
{
    const ClockScreen *clock = context;
    const Theme *theme = clock->theme;
    canvas_fill_rect(canvas, theme_content_area(theme), COLOR_RGB(255, 255, 255));
    header_draw(canvas, theme, clock->screen.title);
    uint32_t ms = 0;
    bool known = clock_time_of_day(clock->now_ms, &ms);
    uint32_t minute = clock->field != 0 ? clock->edit : clock->alarm ? clock->settings->settings.alarm_minute
                                                                    : ms / MS_PER_MINUTE;
    if (!clock->alarm) {
        draw_face(canvas, clock->field != 0 ? clock->edit * (uint32_t)MS_PER_MINUTE : ms);
    }
    char text[24];
    StringBuilder builder = string_builder_make(text, sizeof text);
    append_two(&builder, minute / 60);
    string_builder_append_char(&builder, ':');
    append_two(&builder, minute % 60);
    TextStyle style = {.font = theme->fonts.title, .color = theme->colors.text};
    int top = clock->alarm ? 110 : DIGITS_TOP;
    if (clock->field != 0) {
        int width = text_width(style.font, "00");
        int left = (240 - text_width(style.font, text)) / 2 + (clock->field == 2 ? text_width(style.font, "00:") : 0);
        canvas_fill_gradient(canvas, (Rect){left - 3, top, width + 6, 24}, theme->colors.selection_top,
                             theme->colors.selection_background);
    }
    if (known || clock->alarm || clock->field != 0) {
        draw_centered(canvas, style, top, text);
    }
    const char *hint = clock->field != 0 ? "Wheel: Change | OK: Next"
                       : clock->alarm   ? (clock->settings->settings.alarm_on ? "Alarm On | Wheel: Off" : "Alarm Off | Wheel: On")
                       : known          ? "OK: Set Time"
                                        : "Press OK to set the time";
    TextStyle small = {.font = theme->fonts.small, .color = theme->colors.text_secondary};
    draw_centered(canvas, small, clock->alarm ? 150 : HINT_TOP, hint);
    if (clock->alarm && clock->field == 0) {
        draw_centered(canvas, small, 172, known ? "OK: Set Alarm" : "Set the Clock first");
    }
}

static void save(ClockScreen *clock)
{
    (void)settings_store_save(clock->settings);
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    ClockScreen *clock = context;
    clock->now_ms = now_ms;
    Settings *settings = &clock->settings->settings;
    Navigation navigation = navigation_from_key(event);
    int direction = navigation.intent == NAVIGATION_NEXT ? 1 : navigation.intent == NAVIGATION_PREVIOUS ? -1 : 0;
    if (direction != 0 && clock->field != 0) {
        int edit = clock->edit;
        edit = clock->field == 1 ? (edit + SETTINGS_MINUTES_PER_DAY + direction * 60) % SETTINGS_MINUTES_PER_DAY
                                 : edit - edit % 60 + (edit % 60 + 60 + direction) % 60;
        clock->edit = (uint16_t)edit;
        return screen_action_none();
    }
    if (direction != 0 && clock->alarm) {
        settings->alarm_on = !settings->alarm_on;
        save(clock);
        return screen_action_none();
    }
    if (navigation.intent == NAVIGATION_BACK && clock->field != 0) {
        clock->field = 0;
        return screen_action_none();
    }
    if (navigation.intent != NAVIGATION_SELECT) {
        return navigation_exit_action(event);
    }
    uint32_t ms = 0;
    if (clock->field == 0) {
        bool known = clock_time_of_day(now_ms, &ms);
        clock->edit = (uint16_t)(clock->alarm ? settings->alarm_minute : known ? ms / MS_PER_MINUTE : 720);
    }
    clock->field = (uint8_t)((clock->field + 1) % 3);
    if (clock->field == 0 && clock->alarm) {
        settings->alarm_minute = clock->edit;
        settings->alarm_on = true;
        save(clock);
    } else if (clock->field == 0) {
        clock_set(now_ms, clock->edit);
    }
    return screen_action_none();
}

static void update(void *context, uint32_t now_ms)
{
    ClockScreen *clock = context;
    clock->now_ms = now_ms;
}

static void enter(void *context, uint32_t now_ms)
{
    ClockScreen *clock = context;
    clock->field = 0;
    clock->now_ms = now_ms;
}

Screen *clock_screen_init(ClockScreen *clock, const Theme *theme, SettingsStore *settings, bool alarm)
{
    *clock = (ClockScreen){.theme = theme, .settings = settings, .alarm = alarm};
    clock->screen = (Screen){.title = alarm ? "Alarm" : "Clock", .context = clock, .stays_on_wake = true,
                             .enter = enter, .handle_key = handle_key, .update = update, .draw = draw};
    return &clock->screen;
}

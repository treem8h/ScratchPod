#include "ui/message_screen.h"

#include <stddef.h>

#include "ui/header.h"
#include "ui/label.h"
#include "ui/navigation.h"
#include "ui/toast.h"

enum {
    HUD_SIZE = 32
};

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    (void)context;
    (void)now_ms;
    return navigation_exit_action(event);
}

static void update(void *context, uint32_t now_ms)
{
    (void)context;
    (void)now_ms;
}

enum {
    DISC = 76,
    ICON_TOP = 40,
    BATTERY_WIDTH = 108,
    BATTERY_HEIGHT = 52
};

static void glossy_disc(Canvas *canvas, int left, int top, Color light, Color dark)
{
    for (int y = 0; y < DISC; y++) {
        Color row = color_blend(light, dark, (uint8_t)(y * COLOR_ALPHA_OPAQUE / DISC));
        int dy = 2 * y + 1 - DISC;
        for (int x = 0; x < DISC; x++) {
            int dx = 2 * x + 1 - DISC;
            int inside = DISC * DISC - dx * dx - dy * dy;
            if (inside > 0) {
                int alpha = inside >= 4 * DISC ? COLOR_ALPHA_OPAQUE : inside * COLOR_ALPHA_OPAQUE / (4 * DISC);
                canvas_blend_pixel(canvas, (Point){left + x, top + y}, row, (uint8_t)alpha);
            }
        }
    }
}

static void draw_battery(Canvas *canvas, int left, int top, uint8_t level, uint8_t phase)
{
    Color edge = COLOR_RGB(118, 130, 104);
    canvas_fill_rect(canvas, (Rect){left, top, BATTERY_WIDTH, BATTERY_HEIGHT}, edge);
    canvas_fill_rect(canvas, (Rect){left + 3, top + 3, BATTERY_WIDTH - 6, BATTERY_HEIGHT - 6}, COLOR_RGB(232, 236, 230));
    canvas_fill_rect(canvas, (Rect){left + BATTERY_WIDTH, top + 15, 7, BATTERY_HEIGHT - 30}, COLOR_RGB(138, 143, 139));
    int inner = BATTERY_WIDTH - 12;
    int fill = level >= 100 ? inner : inner * level / 100 + inner * (phase % 4) / 16;
    fill = fill > inner ? inner : fill;
    canvas_fill_gradient(canvas, (Rect){left + 6, top + 6, fill, BATTERY_HEIGHT - 12}, COLOR_RGB(190, 246, 150),
                         COLOR_RGB(70, 132, 36));
}

static void draw_icon(const MessageConfig *config, Canvas *canvas, int center, int top)
{
    static const Color COLORS[][2] = {{COLOR_RGB(255, 120, 110), COLOR_RGB(170, 20, 20)},
                                      {COLOR_RGB(150, 230, 120), COLOR_RGB(40, 130, 30)},
                                      {COLOR_RGB(110, 200, 250), COLOR_RGB(20, 90, 170)}};
    if (config->icon == MESSAGE_ICON_BATTERY) {
        draw_battery(canvas, center - BATTERY_WIDTH / 2, top + (DISC - BATTERY_HEIGHT) / 2, config->level, config->phase);
        return;
    }
    const Color *pair = COLORS[config->icon - MESSAGE_ICON_BUSY];
    int left = center - DISC / 2;
    glossy_disc(canvas, left, top, pair[0], pair[1]);
    Color white = COLOR_RGB(255, 255, 255);
    if (config->icon == MESSAGE_ICON_BUSY) {
        canvas_fill_rect(canvas, (Rect){left + 16, top + DISC / 2 - 6, DISC - 32, 12}, white);
        return;
    }
    toast_draw_glyph(canvas, config->icon == MESSAGE_ICON_DONE ? TOAST_ICON_CHECK : TOAST_ICON_HEADPHONES,
                     left + (DISC - HUD_SIZE) / 2, top + (DISC - HUD_SIZE) / 2, white);
}

static void draw(void *context, Canvas *canvas)
{
    const MessageScreen *message = context;
    const Theme *theme = message->config.theme;
    Rect content = theme_content_area(theme);
    TextStyle style = {.font = theme->fonts.body, .color = theme->colors.text_secondary};
    canvas_fill_rect(canvas, content, theme->colors.background);
    if (message->config.icon != MESSAGE_ICON_NONE) {
        header_draw(canvas, theme, "");
        int top = content.y + ICON_TOP;
        draw_icon(&message->config, canvas, content.x + content.width / 2, top);
        TextStyle title = {.font = theme->fonts.body, .color = theme->colors.text};
        int line = font_line_height(title.font);
        Rect row = {content.x, top + DISC + 18, content.width, line};
        label_draw(canvas, title, (Label){label_centered_area(title.font, row, message->config.title),
                                          message->config.title});
        label_draw_wrapped_centered(canvas, style,
                                    (Rect){content.x + theme->metrics.padding, row.y + line + 4,
                                           content.width - 2 * theme->metrics.padding, 2 * line},
                                    message->config.message);
        return;
    }
    header_draw(canvas, theme, message->config.title);
    Rect area = {content.x + theme->metrics.padding, content.y,
                 content.width - 2 * theme->metrics.padding, content.height};
    if (message->config.centered) {
        label_draw_wrapped_centered(canvas, style, area, message->config.message);
    } else {
        label_draw_wrapped(canvas, style, area, message->config.message);
    }
}

Screen *message_screen_init(MessageScreen *message, MessageConfig config)
{
    *message = (MessageScreen){.config = config};
    message->screen = (Screen){
        .calm = true,
        .title = config.title,
        .context = message,
        .enter = NULL,
        .handle_key = handle_key,
        .update = update,
        .draw = draw,
    };
    return &message->screen;
}

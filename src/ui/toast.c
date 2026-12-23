#include "ui/toast.h"

#include "core/deadline.h"
#include "hud_glyphs.h"
#include "ui/label.h"

enum {
    HUD_WIDTH = 150,
    HUD_HEIGHT = 120,
    HUD_TEXT_HEIGHT = 64,
    HUD_MARGIN = 12,
    HUD_PAD = 12,
    HUD_MAX_LINES = 3,
    HUD_RADIUS = 12,
    HUD_ALPHA = 13,
    HUD_GRAY = 0x33,
    SUB = 4,
    SUBS = SUB * SUB,
    ICON_TOP = 18,
    TEXT_GAP = 10
};

void toast_show_icon(Toast *toast, const char *text, ToastIcon icon, uint32_t now_ms)
{
    *toast = (Toast){.text = text, .until_ms = now_ms + TOAST_DURATION_MS, .visible = true, .icon = icon};
}

void toast_show(Toast *toast, const char *text, uint32_t now_ms)
{
    toast_show_icon(toast, text, TOAST_ICON_NONE, now_ms);
}

void toast_update(Toast *toast, uint32_t now_ms)
{
    if (toast->visible && deadline_reached(now_ms, toast->until_ms)) {
        toast->visible = false;
    }
}

static int text_box_width(const Toast *toast, const Theme *theme)
{
    int widest = theme->metrics.screen_width - 2 * HUD_MARGIN;
    int wanted = text_width(theme->fonts.body, toast->text) + 2 * HUD_PAD;
    int width = wanted < HUD_WIDTH ? HUD_WIDTH : wanted;
    return width > widest ? widest : width;
}

static int text_height(const Toast *toast, const Theme *theme, int width)
{
    int line = font_line_height(theme->fonts.body);
    int height = label_wrapped_height(theme->fonts.body, toast->text, width - 2 * HUD_PAD);
    return height > HUD_MAX_LINES * line ? HUD_MAX_LINES * line : height;
}

Rect toast_area(const Toast *toast, const Theme *theme)
{
    const ThemeMetrics *metrics = &theme->metrics;
    int width = text_box_width(toast, theme);
    int lines = text_height(toast, theme, width);
    int height = toast->icon != TOAST_ICON_NONE ? ICON_TOP + HUD_GLYPH_SIZE + TEXT_GAP + lines + HUD_PAD
                                                : lines + 2 * HUD_PAD;
    int least = toast->icon != TOAST_ICON_NONE ? HUD_HEIGHT : HUD_TEXT_HEIGHT;
    height = height < least ? least : height;
    return (Rect){(metrics->screen_width - width) / 2, (metrics->screen_height - height) / 2, width, height};
}

static int rounded_coverage(int x, int y, int width, int height)
{
    int cx = x < HUD_RADIUS ? HUD_RADIUS : x >= width - HUD_RADIUS ? width - HUD_RADIUS - 1 : x;
    int cy = y < HUD_RADIUS ? HUD_RADIUS : y >= height - HUD_RADIUS ? height - HUD_RADIUS - 1 : y;
    int dx = 2 * (x - cx) + (x > cx) - (x < cx);
    int dy = 2 * (y - cy) + (y > cy) - (y < cy);
    int inside = 4 * HUD_RADIUS * HUD_RADIUS - dx * dx - dy * dy;
    return inside <= 0 ? 0 : inside >= 8 * HUD_RADIUS ? SUBS : inside * SUBS / (8 * HUD_RADIUS);
}

static int glyph_bit(const uint32_t *rows, int x, int y)
{
    if (x < 0 || y < 0 || x >= HUD_GLYPH_SIZE || y >= HUD_GLYPH_SIZE) {
        return 0;
    }
    return (int)((rows[y] >> x) & 1u);
}

void toast_draw_glyph(Canvas *canvas, ToastIcon icon, int left, int top, Color color)
{
    const uint32_t *rows = HUD_GLYPHS[icon - 1];
    for (int y = 0; y < HUD_GLYPH_SIZE; y++) {
        for (int x = 0; x < HUD_GLYPH_SIZE; x++) {
            int weight = 2 * (glyph_bit(rows, x - 1, y) + glyph_bit(rows, x + 1, y) + glyph_bit(rows, x, y - 1) +
                              glyph_bit(rows, x, y + 1));
            weight += glyph_bit(rows, x - 1, y - 1) + glyph_bit(rows, x + 1, y - 1) +
                      glyph_bit(rows, x - 1, y + 1) + glyph_bit(rows, x + 1, y + 1);
            weight = glyph_bit(rows, x, y) ? 20 : weight;
            if (weight > 0) {
                canvas_blend_pixel(canvas, (Point){left + x, top + y}, color, (uint8_t)(weight * COLOR_ALPHA_OPAQUE / 20));
            }
        }
    }
}

void toast_draw(const Toast *toast, Canvas *canvas, const Theme *theme)
{
    if (!toast->visible) {
        return;
    }
    Rect area = toast_area(toast, theme);
    Rect clip = canvas->clip;
    if (area.y + area.height <= clip.y || area.y >= clip.y + clip.height) {
        return;
    }
    Color gray = color_from_rgb(HUD_GRAY, HUD_GRAY, HUD_GRAY);
    for (int y = 0; y < area.height; y++) {
        if (area.y + y < clip.y || area.y + y >= clip.y + clip.height) {
            continue;
        }
        for (int x = 0; x < area.width; x++) {
            int coverage = rounded_coverage(x, y, area.width, area.height);
            canvas_blend_pixel(canvas, (Point){area.x + x, area.y + y}, gray, (uint8_t)(HUD_ALPHA * coverage / SUBS));
        }
    }
    Color white = color_from_rgb(255, 255, 255);
    int text_top = area.y + HUD_PAD;
    int width = area.width - 2 * HUD_PAD;
    int lines = text_height(toast, theme, area.width);
    if (toast->icon != TOAST_ICON_NONE) {
        toast_draw_glyph(canvas, toast->icon, area.x + (area.width - HUD_GLYPH_SIZE) / 2, area.y + ICON_TOP, white);
        text_top = area.y + ICON_TOP + HUD_GLYPH_SIZE + TEXT_GAP;
    } else {
        text_top = area.y + (area.height - lines) / 2;
    }
    TextStyle style = {.font = theme->fonts.body, .color = white};
    label_draw_wrapped_centered(canvas, style, (Rect){area.x + HUD_PAD, text_top, width, lines}, toast->text);
}

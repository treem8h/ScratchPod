#include "ui/header.h"

#include "ui/label.h"

enum {
    DIVIDER_HEIGHT = 1,
    TITLE_OFFSET_Y = 1
};

void header_draw(Canvas *canvas, const Theme *theme, const char *title)
{
    Rect area = theme_header_area(theme);
    Rect divider = {area.x, area.y + area.height - DIVIDER_HEIGHT, area.width, DIVIDER_HEIGHT};
    int inset = theme->metrics.header_inset > theme->metrics.padding ? theme->metrics.header_inset
                                                                     : theme->metrics.padding;
    Rect title_bounds = {area.x + theme->metrics.padding, area.y,
                         area.width - theme->metrics.padding - inset, area.height - DIVIDER_HEIGHT};
    TextStyle style = {.font = theme->fonts.title, .color = theme->colors.header_text};
    Rect body = {area.x, area.y, area.width, area.height - DIVIDER_HEIGHT};
    Rect title_area = label_centered_area(style.font, title_bounds, title);
    title_area.x = title_bounds.x;
    title_area.y += TITLE_OFFSET_Y;
    Canvas clipped = canvas_clipped(canvas, body);
    int half = body.height / 2;
    canvas_fill_gradient(canvas, (Rect){body.x, body.y, body.width, half},
                         COLOR_RGB(252, 252, 252), COLOR_RGB(218, 221, 224));
    canvas_fill_gradient(canvas, (Rect){body.x, body.y + half, body.width, body.height - half},
                         COLOR_RGB(209, 214, 217), COLOR_RGB(150, 150, 155));
    canvas_fill_rect(canvas, divider, COLOR_RGB(115, 114, 119));
    Label shadow = {.area = title_area, .text = title};
    shadow.area.y++;
    label_draw(&clipped, (TextStyle){style.font, COLOR_RGB(248, 249, 250)}, shadow);
    label_draw(&clipped, style, (Label){.area = title_area, .text = title});
}

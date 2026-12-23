#include "ui/glyphs.h"

void glyph_draw(Canvas *canvas, const GlyphMask *glyph, Point at, Color top, Color middle,
                Color bottom)
{
    int last = glyph->height > 1 ? glyph->height - 1 : 1;
    for (int row = 0; row < glyph->height; row++) {
        int step = row * 2 * COLOR_ALPHA_OPAQUE / last;
        Color color = step <= COLOR_ALPHA_OPAQUE
                          ? color_blend(top, middle, (uint8_t)step)
                          : color_blend(middle, bottom, (uint8_t)(step - COLOR_ALPHA_OPAQUE));
        for (int col = 0; col < glyph->width; col++) {
            int index = row * glyph->width + col;
            uint8_t pair = glyph->alpha[index / 2];
            uint8_t alpha = (uint8_t)(index % 2 ? pair & 0x0F : pair >> 4);
            if (alpha != 0) {
                canvas_blend_pixel(canvas, (Point){at.x + col, at.y + row}, color, alpha);
            }
        }
    }
}

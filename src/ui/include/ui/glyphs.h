#pragma once

#include <stdint.h>

#include "gfx/canvas.h"

typedef struct GlyphMask {
    uint8_t width;
    uint8_t height;
    const uint8_t *alpha;
} GlyphMask;

extern const GlyphMask GLYPH_PLAY;
extern const GlyphMask GLYPH_PAUSE;
extern const GlyphMask GLYPH_NEXT;
extern const GlyphMask GLYPH_PREVIOUS;
extern const GlyphMask GLYPH_SPEAKER;
extern const GlyphMask GLYPH_SHUFFLE;
extern const GlyphMask GLYPH_REPEAT;
extern const GlyphMask GLYPH_REPEAT_ONE;
extern const GlyphMask GLYPH_MODE_SHUFFLE;
extern const GlyphMask GLYPH_MODE_REPEAT;
extern const GlyphMask GLYPH_MODE_REPEAT_ONE;
extern const GlyphMask GLYPH_BAR_LEFT;
extern const GlyphMask GLYPH_BAR_RIGHT;
extern const GlyphMask GLYPH_SCRUBBER;
extern const GlyphMask GLYPH_STATUS_PLAY;
extern const GlyphMask GLYPH_STATUS_BLUETOOTH;
extern const GlyphMask GLYPH_STATUS_PAUSE;
extern const GlyphMask GLYPH_VOLUME_LOW;
extern const GlyphMask GLYPH_VOLUME_HIGH;

void glyph_draw(Canvas *canvas, const GlyphMask *glyph, Point at, Color top, Color middle,
                Color bottom);

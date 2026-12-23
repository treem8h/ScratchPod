#include "gfx/image.h"

#include <stdbool.h>

typedef struct Column {
    int x;
    int offset;
    int top;
    int height;
} Column;

static int max_of(int first, int second)
{
    return first > second ? first : second;
}

static int min_of(int first, int second)
{
    return first < second ? first : second;
}

static int interpolate(int from, int to, int offset, int span)
{
    return from + (to - from) * offset / span;
}

static Column column_at(Quad quad, int x)
{
    int offset = x - quad.left;
    return (Column){
        .x = x,
        .offset = offset,
        .top = interpolate(quad.left_top, quad.right_top, offset, quad.width),
        .height = interpolate(quad.left_height, quad.right_height, offset, quad.width),
    };
}

static Color *pixel_address(Canvas *canvas, int x, int y)
{
    Rect bounds = canvas->bounds;
    return &canvas->pixels[(y - bounds.y) * bounds.width + (x - bounds.x)];
}

enum {
    STEP_SHIFT = 16
};

typedef struct Sampler {
    const Color *column;
    uint32_t position;
    uint32_t step;
} Sampler;

static Sampler sampler_at(const Column *column, const Image *image, int quad_width, int skip)
{
    uint32_t height = (uint32_t)column->height;
    uint32_t step = (((uint32_t)image->height << STEP_SHIFT) + height - 1) / height;
    return (Sampler){
        .column = &image->pixels[column->offset * image->width / quad_width],
        .position = step * (uint32_t)skip,
        .step = step,
    };
}

static inline Color color_lerp(Color c1, Color c2, uint32_t w2)
{
    uint32_t w1 = 256u - w2;
    uint32_t r = (((c1 >> 11) * w1 + (c2 >> 11) * w2) + 128u) >> 8;
    uint32_t g = ((((c1 >> 5) & 0x3Fu) * w1 + ((c2 >> 5) & 0x3Fu) * w2) + 128u) >> 8;
    uint32_t b = (((c1 & 0x1Fu) * w1 + (c2 & 0x1Fu) * w2) + 128u) >> 8;
    return (Color)((r << 11) | (g << 5) | b);
}

static inline Color color_bilinear(const Image *image, uint32_t x0, uint32_t x1, uint32_t x_frac,
                                   uint32_t y0, uint32_t y1, uint32_t y_frac)
{
    const Color *row0 = &image->pixels[y0 * (uint32_t)image->width];
    const Color *row1 = &image->pixels[y1 * (uint32_t)image->width];
    Color p00 = row0[x0];
    Color p10 = row0[x1];
    Color p01 = row1[x0];
    Color p11 = row1[x1];
    if (x_frac == 0 && y_frac == 0) {
        return p00;
    }
    if (x_frac == 0) {
        return color_lerp(p00, p01, y_frac);
    }
    Color top = color_lerp(p00, p10, x_frac);
    Color bot = color_lerp(p01, p11, x_frac);
    return color_lerp(top, bot, y_frac);
}

static void draw_column(Canvas *canvas, Column column, const Image *image, int quad_width)
{
    Rect clip = canvas->clip;
    int first = max_of(column.top, clip.y);
    int last = min_of(column.top + column.height, clip.y + clip.height);
    if (first >= last) {
        return;
    }
    int stride = canvas->bounds.width;
    int width = image->width;
    Sampler sampler = sampler_at(&column, image, quad_width, first - column.top);
    Color *target = pixel_address(canvas, column.x, first);
    if (width < 32 || (quad_width == width && column.height == image->height)) {
        for (int count = last - first; count > 0; count--) {
            *target = sampler.column[(int)(sampler.position >> STEP_SHIFT) * width];
            target += stride;
            sampler.position += sampler.step;
        }
        return;
    }
    uint32_t x_num = (uint32_t)column.offset * (uint32_t)width;
    uint32_t x0 = x_num / (uint32_t)quad_width;
    uint32_t x_frac = ((x_num % (uint32_t)quad_width) << 8) / (uint32_t)quad_width;
    if (x0 >= (uint32_t)width) x0 = (uint32_t)width - 1;
    uint32_t x1 = (x0 + 1 < (uint32_t)width) ? x0 + 1 : x0;
    for (int count = last - first; count > 0; count--) {
        uint32_t y0 = sampler.position >> STEP_SHIFT;
        if (y0 >= (uint32_t)image->height) y0 = (uint32_t)image->height - 1;
        uint32_t y1 = (y0 + 1 < (uint32_t)image->height) ? y0 + 1 : y0;
        uint32_t y_frac = (sampler.position >> (STEP_SHIFT - 8)) & 0xFF;
        *target = color_bilinear(image, x0, x1, x_frac, y0, y1, y_frac);
        target += stride;
        sampler.position += sampler.step;
    }
}

static unsigned light_at(QuadLight light, Column column, int quad_width)
{
    return (unsigned)interpolate(light.left, light.right, column.offset, quad_width);
}

static void draw_lit_column(Canvas *canvas, Column column, const Image *image, int quad_width,
                            unsigned light)
{
    Rect clip = canvas->clip;
    int first = max_of(column.top, clip.y);
    int last = min_of(column.top + column.height, clip.y + clip.height);
    if (first >= last) {
        return;
    }
    int stride = canvas->bounds.width;
    int width = image->width;
    Sampler sampler = sampler_at(&column, image, quad_width, first - column.top);
    Color *target = pixel_address(canvas, column.x, first);
    if (width < 32 || (quad_width == width && column.height == image->height)) {
        for (int count = last - first; count > 0; count--) {
            *target = color_scale(sampler.column[(int)(sampler.position >> STEP_SHIFT) * width], light);
            target += stride;
            sampler.position += sampler.step;
        }
        return;
    }
    uint32_t x_num = (uint32_t)column.offset * (uint32_t)width;
    uint32_t x0 = x_num / (uint32_t)quad_width;
    uint32_t x_frac = ((x_num % (uint32_t)quad_width) << 8) / (uint32_t)quad_width;
    if (x0 >= (uint32_t)width) x0 = (uint32_t)width - 1;
    uint32_t x1 = (x0 + 1 < (uint32_t)width) ? x0 + 1 : x0;
    for (int count = last - first; count > 0; count--) {
        uint32_t y0 = sampler.position >> STEP_SHIFT;
        if (y0 >= (uint32_t)image->height) y0 = (uint32_t)image->height - 1;
        uint32_t y1 = (y0 + 1 < (uint32_t)image->height) ? y0 + 1 : y0;
        uint32_t y_frac = (sampler.position >> (STEP_SHIFT - 8)) & 0xFF;
        Color c = color_bilinear(image, x0, x1, x_frac, y0, y1, y_frac);
        *target = color_scale(c, light);
        target += stride;
        sampler.position += sampler.step;
    }
}

static void draw_reflected_column(Canvas *canvas, Column column, const Image *image, int quad_width,
                                  unsigned light, int rows)
{
    Rect clip = canvas->clip;
    int top = column.top + column.height;
    int first = max_of(top, clip.y);
    int last = min_of(top + rows, clip.y + clip.height);
    if (first >= last) {
        return;
    }
    int skip = first - top;
    int stride = canvas->bounds.width;
    int width = image->width;
    int last_row = image->height - 1;
    Sampler sampler = sampler_at(&column, image, quad_width, skip);
    uint32_t fade_step = ((uint32_t)light << COLOR_LIGHT_SHIFT) / (uint32_t)rows;
    uint32_t faded = ((uint32_t)light << COLOR_LIGHT_SHIFT) - fade_step * (uint32_t)skip;
    Color *target = pixel_address(canvas, column.x, first);
    for (int count = last - first; count > 0; count--) {
        int row = max_of(last_row - (int)(sampler.position >> STEP_SHIFT), 0);
        *target = color_scale(sampler.column[row * width], faded >> COLOR_LIGHT_SHIFT);
        target += stride;
        sampler.position += sampler.step;
        faded -= fade_step;
    }
}

static void fill_column(Canvas *canvas, Column column, Color color)
{
    Rect clip = canvas->clip;
    int first = max_of(column.top, clip.y);
    int last = min_of(column.top + column.height, clip.y + clip.height);
    for (int y = first; y < last; y++) {
        *pixel_address(canvas, column.x, y) = color;
    }
}

static bool quad_visible(const Canvas *canvas, Quad quad, int *first, int *last)
{
    Rect clip = canvas->clip;
    *first = max_of(quad.left, clip.x);
    *last = min_of(quad.left + quad.width, clip.x + clip.width);
    return quad.width > 0 && *first < *last;
}

void image_draw_quad(Canvas *canvas, Image image, Quad quad)
{
    int first = 0;
    int last = 0;
    if (image.width <= 0 || image.height <= 0 || !quad_visible(canvas, quad, &first, &last)) {
        return;
    }
    for (int x = first; x < last; x++) {
        Column column = column_at(quad, x);
        if (column.height > 0) {
            draw_column(canvas, column, &image, quad.width);
        }
    }
}

void image_draw_quad_lit(Canvas *canvas, Image image, Quad quad, QuadLight light)
{
    if (light.left >= COLOR_LIGHT_FULL && light.right >= COLOR_LIGHT_FULL) {
        image_draw_quad(canvas, image, quad);
        return;
    }
    int first = 0;
    int last = 0;
    if (image.width <= 0 || image.height <= 0 || !quad_visible(canvas, quad, &first, &last)) {
        return;
    }
    for (int x = first; x < last; x++) {
        Column column = column_at(quad, x);
        if (column.height > 0) {
            draw_lit_column(canvas, column, &image, quad.width,
                            light_at(light, column, quad.width));
        }
    }
}

void image_draw_quad_lit_fast(Canvas *canvas, Image image, Quad quad, QuadLight light)
{
    int first = 0;
    int last = 0;
    if (image.width <= 0 || image.height <= 0 || !quad_visible(canvas, quad, &first, &last)) {
        return;
    }
    for (int x = first; x < last; x++) {
        Column column = column_at(quad, x);
        int top = max_of(column.top, canvas->clip.y);
        int bottom = min_of(column.top + column.height, canvas->clip.y + canvas->clip.height);
        if (column.height <= 0 || top >= bottom) {
            continue;
        }
        Sampler sampler = sampler_at(&column, &image, quad.width, top - column.top);
        unsigned level = light_at(light, column, quad.width);
        Color *target = pixel_address(canvas, x, top);
        for (int y = top; y < bottom; y++) {
            Color pixel = sampler.column[(int)(sampler.position >> STEP_SHIFT) * image.width];
            *target = level >= COLOR_LIGHT_FULL ? pixel : color_scale(pixel, level);
            target += canvas->bounds.width;
            sampler.position += sampler.step;
        }
    }
}

void image_draw_reflection(Canvas *canvas, Image image, Quad quad, QuadLight light, int rows)
{
    int first = 0;
    int last = 0;
    if (rows <= 0 || image.width <= 0 || image.height <= 0 ||
        !quad_visible(canvas, quad, &first, &last)) {
        return;
    }
    for (int x = first; x < last; x++) {
        Column column = column_at(quad, x);
        if (column.height > 0) {
            draw_reflected_column(canvas, column, &image, quad.width,
                                  light_at(light, column, quad.width), rows);
        }
    }
}

void image_fill_quad(Canvas *canvas, Quad quad, Color color)
{
    int first = 0;
    int last = 0;
    if (!quad_visible(canvas, quad, &first, &last)) {
        return;
    }
    for (int x = first; x < last; x++) {
        Column column = column_at(quad, x);
        if (column.height > 0) {
            fill_column(canvas, column, color);
        }
    }
}

enum {
    TILT_SHIFT = 8,
    TILT_ONE = 1 << TILT_SHIFT,
    TILT_HALF = TILT_ONE / 2,
    TILT_REFLECTION = 140,
    TILT_FLOW_REFLECTION = 102,
    FAST_SHIFT = 16,
    FAST_MAX_ROWS = 64
};

static Color tilt_sample(const Image *image, uint32_t u, uint32_t v)
{
    uint32_t last_x = (uint32_t)image->width - 1;
    uint32_t last_y = (uint32_t)image->height - 1;
    uint32_t x0 = u >> TILT_SHIFT;
    uint32_t y0 = v >> TILT_SHIFT;
    x0 = x0 < last_x ? x0 : last_x;
    y0 = y0 < last_y ? y0 : last_y;
    return color_bilinear(image, x0, x0 < last_x ? x0 + 1 : x0, u & (TILT_ONE - 1), y0,
                          y0 < last_y ? y0 + 1 : y0, v & (TILT_ONE - 1));
}

static uint32_t tilt_texel(int32_t position)
{
    return position > TILT_HALF ? (uint32_t)(position - TILT_HALF) : 0u;
}

static uint32_t reflection_weight(int32_t fade, int32_t span, uint32_t alpha, bool curved)
{
    int32_t kept = curved ? fade * (2 * span - fade) / span : fade;
    return alpha * (uint32_t)kept / (uint32_t)span;
}

static bool tilt_misses_clip(const Canvas *canvas, Quad quad, int rows)
{
    int top = min_of(quad.left_top, quad.right_top);
    int bottom = max_of(quad.left_top + quad.left_height, quad.right_top + quad.right_height);
    return bottom + rows + 1 <= canvas->clip.y || top >= canvas->clip.y + canvas->clip.height;
}

static void draw_tilted(Canvas *canvas, Image image, Quad quad, Color background, int rows,
                        uint32_t alpha, bool curved)
{
    int first = 0;
    int last = 0;
    if (image.width <= 1 || image.height <= 1 || tilt_misses_clip(canvas, quad, rows) ||
        !quad_visible(canvas, quad, &first, &last)) {
        return;
    }
    Rect clip = canvas->clip;
    int32_t span = quad.width * 2;
    for (int x = first; x < last; x++) {
        int32_t offset = (x - quad.left) * 2 + 1;
        int32_t top = quad.left_top * TILT_ONE +
                      (quad.right_top - quad.left_top) * TILT_ONE * offset / span;
        int32_t height = quad.left_height * TILT_ONE +
                         (quad.right_height - quad.left_height) * TILT_ONE * offset / span;
        int32_t bottom = top + height;
        int32_t weight = quad.left_height * (span - offset) + quad.right_height * offset;
        uint32_t u = tilt_texel((int32_t)((uint32_t)(offset * quad.right_height * image.width)
                                          << TILT_SHIFT) / weight);
        uint32_t step = ((uint32_t)image.height << (2 * TILT_SHIFT)) / (uint32_t)height;
        int y_end = (bottom + rows * TILT_ONE) / TILT_ONE + 1;
        int y = max_of(top / TILT_ONE, clip.y);
        y_end = min_of(y_end, clip.y + clip.height);
        uint32_t last_row = (uint32_t)(image.height - 1) << TILT_SHIFT;
        Color edge = color_lerp(background, tilt_sample(&image, u, last_row), alpha);
        for (; y < y_end; y++) {
            int32_t center = y * TILT_ONE + TILT_HALF;
            Color color;
            if (center < bottom) {
                uint32_t v = tilt_texel((int32_t)((uint32_t)(center - top) * step >> TILT_SHIFT));
                color = tilt_sample(&image, u, v);
                int32_t cover = TILT_ONE;
                if (y == top / TILT_ONE) {
                    cover = TILT_ONE - (top & (TILT_ONE - 1));
                    color = color_lerp(background, color, (uint32_t)cover);
                } else if (y == bottom / TILT_ONE) {
                    color = color_lerp(edge, color, (uint32_t)(bottom & (TILT_ONE - 1)));
                }
            } else {
                int32_t below = center - bottom;
                int32_t fade = rows * TILT_ONE - below;
                if (fade <= 0) {
                    color = background;
                } else {
                    uint32_t mirrored = (uint32_t)below * step >> TILT_SHIFT;
                    uint32_t full = (uint32_t)image.height << TILT_SHIFT;
                    uint32_t v = tilt_texel((int32_t)(mirrored < full ? full - mirrored : 0u));
                    color = color_lerp(background, tilt_sample(&image, u, v),
                                       reflection_weight(fade, rows * TILT_ONE, alpha, curved));
                }
            }
            *pixel_address(canvas, x, y) = color;
        }
    }
}

void image_draw_tilted(Canvas *canvas, Image image, Quad quad, Color background, int rows)
{
    draw_tilted(canvas, image, quad, background, rows, TILT_REFLECTION, false);
}

void image_draw_flow_cover(Canvas *canvas, Image image, Quad quad, Color background, int rows)
{
    draw_tilted(canvas, image, quad, background, rows, TILT_FLOW_REFLECTION, true);
}

void image_draw_flow_cover_fast(Canvas *canvas, Image image, Quad quad, Color background, int rows)
{
    int first = 0;
    int last = 0;
    if (image.width <= 1 || image.height <= 1 || rows > FAST_MAX_ROWS ||
        tilt_misses_clip(canvas, quad, rows) || !quad_visible(canvas, quad, &first, &last)) {
        return;
    }
    uint8_t weights[FAST_MAX_ROWS];
    int32_t fade_span = rows * TILT_ONE;
    for (int row = 0; row < rows; row++) {
        weights[row] = (uint8_t)reflection_weight(fade_span - row * TILT_ONE - TILT_HALF, fade_span,
                                                  TILT_FLOW_REFLECTION, true);
    }
    Rect clip = canvas->clip;
    int clip_end = clip.y + clip.height;
    int stride = canvas->bounds.width;
    uint32_t last_row = (uint32_t)image.height - 1;
    int32_t span = quad.width * 2;
    for (int x = first; x < last; x++) {
        int32_t offset = (x - quad.left) * 2 + 1;
        int top = quad.left_top + (quad.right_top - quad.left_top) * offset / span;
        int height = quad.left_height + (quad.right_height - quad.left_height) * offset / span;
        if (height <= 0) {
            continue;
        }
        int32_t weight = quad.left_height * (span - offset) + quad.right_height * offset;
        uint32_t u = (uint32_t)(offset * quad.right_height * image.width / weight);
        uint32_t last_column = (uint32_t)image.width - 1;
        const Color *column = image.pixels + (u < last_column ? u : last_column);
        uint32_t step = ((uint32_t)image.height << FAST_SHIFT) / (uint32_t)height;
        int bottom = top + height;
        int y = max_of(top, clip.y);
        int end = min_of(bottom, clip_end);
        uint32_t v = (uint32_t)(y - top) * step + step / 2;
        Color *target = pixel_address(canvas, x, y);
        for (; y < end; y++) {
            *target = column[(v >> FAST_SHIFT) * (uint32_t)image.width];
            target += stride;
            v += step;
        }
        y = max_of(bottom, clip.y);
        end = min_of(bottom + rows, clip_end);
        v = (uint32_t)(y - bottom) * step + step / 2;
        target = pixel_address(canvas, x, y);
        for (; y < end; y++) {
            uint32_t row = v >> FAST_SHIFT;
            row = row < last_row ? last_row - row : 0;
            Color mirrored = column[row * (uint32_t)image.width];
            *target = color_lerp(background, mirrored, weights[y - bottom]);
            target += stride;
            v += step;
        }
    }
}

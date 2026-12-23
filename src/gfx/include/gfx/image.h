#pragma once

#include "gfx/canvas.h"

typedef struct Image {
    const Color *pixels;
    int width;
    int height;
} Image;

typedef struct Quad {
    int left;
    int width;
    int left_top;
    int left_height;
    int right_top;
    int right_height;
} Quad;

typedef struct QuadLight {
    uint16_t left;
    uint16_t right;
} QuadLight;

void image_draw_quad(Canvas *canvas, Image image, Quad quad);
void image_draw_quad_lit(Canvas *canvas, Image image, Quad quad, QuadLight light);
/* Nearest-neighbour sampling for animated artwork on software-rendered displays. */
void image_draw_quad_lit_fast(Canvas *canvas, Image image, Quad quad, QuadLight light);
void image_draw_reflection(Canvas *canvas, Image image, Quad quad, QuadLight light, int rows);
void image_fill_quad(Canvas *canvas, Quad quad, Color color);
void image_draw_tilted(Canvas *canvas, Image image, Quad quad, Color background, int rows);
void image_draw_flow_cover(Canvas *canvas, Image image, Quad quad, Color background, int rows);
void image_draw_flow_cover_fast(Canvas *canvas, Image image, Quad quad, Color background, int rows);

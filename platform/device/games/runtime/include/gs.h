#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    GS_ABI = 1,
    GS_W = 240,
    GS_H = 320,
    GS_BOX_PIXELS = 4096,
    GS_DEFAULT_FPS = 30,
    GS_HOLD_MS = 500,
    GS_SAMPLE_RATE = 44100,
    GS_VOICES = 4,
    GS_NAME_MAX = 24
};

enum {
    GS_BTN_OK = 1,
    GS_BTN_UP = 2,
    GS_BTN_DOWN = 4
};

enum {
    GS_FONT_SMALL = 0,
    GS_FONT_BIG = 1,
    GS_FONT_SMALL_2X = 2,
    GS_FONT_BIG_2X = 3,
    GS_FONT_BIG_3X = 5
};

enum {
    GS_WAVE_SQUARE = 0,
    GS_WAVE_TRIANGLE = 1,
    GS_WAVE_NOISE = 2
};

typedef uint16_t GsColor;

#define GS_RGB(red, green, blue)                                                                   \
    ((GsColor)((((red) & 0xF8) << 8) | (((green) & 0xFC) << 3) | ((blue) >> 3)))
#define GS_NONE (-1)

typedef struct GsInput {
    int32_t wheel;
    uint8_t down;
    uint8_t pressed;
    uint8_t released;
    uint8_t held;
    uint32_t frame;
} GsInput;

typedef struct GsSprite {
    uint16_t w;
    uint16_t h;
    const GsColor *pixels;
    const uint8_t *mask;
} GsSprite;

typedef struct GsGame {
    uint16_t fps;
    GsColor background;
    void (*start)(void);
    void (*frame)(const GsInput *input);
    void (*redraw)(void);
    void (*leave)(void);
    bool (*power)(void);
    int32_t (*sample)(void);
    void (*slide)(void *canvas);
} GsGame;

void gs_clear(GsColor color);
void gs_fill(int x, int y, int w, int h, GsColor color);
void gs_pixel(int x, int y, GsColor color);
void gs_line(int x0, int y0, int x1, int y1, GsColor color);
void gs_circle(int cx, int cy, int r, GsColor color);
void gs_disc(int cx, int cy, int r, GsColor color);
void gs_sprite(const GsSprite *sprite, int x, int y);
void gs_blit(int x, int y, int w, int h, const GsColor *pixels);
int gs_text(int x, int y, const char *text, int font, GsColor color, int32_t bg);
int gs_text_width(const char *text, int font);
int gs_text_height(int font);
int gs_text_center(int y, const char *text, int font, GsColor color, int32_t bg);
bool gs_begin(int x, int y, int w, int h, int32_t bg);
void gs_end(void);
GsColor *gs_buffer(void);
bool gs_box_area(int *x, int *y, int *w, int *h);

void gs_blip(uint16_t hertz, uint16_t ms, uint8_t wave, int16_t slide, uint8_t volume);
void gs_sound_enable(bool on);
bool gs_sound_enabled(void);

uint32_t gs_ms(void);
uint32_t gs_frame(void);
uint32_t gs_rand(void);
uint32_t gs_rand_below(uint32_t limit);
void gs_seed(uint32_t seed);

uint32_t gs_file_size(const char *name);
bool gs_read(const char *name, uint32_t offset, void *buffer, uint32_t length);
bool gs_write(const char *name, const void *bytes, uint32_t length);
bool gs_read_path(const char *path, uint32_t offset, void *buffer, uint32_t length);

void gs_pause(void);
bool gs_paused(void);
void gs_quit(void);
void gs_redraw(void);
const char *gs_id(void);
bool gs_italian(void);
const char *gs_tr(const char *english, const char *italian);

#include <stddef.h>

#include "hello.h"

enum {
    PADDLE_W = 44,
    PADDLE_H = 8,
    PADDLE_Y = 284,
    PADDLE_STEP = 6,
    BALL_R = 6,
    HUD_H = 24,
    FLOOR_Y = 300,
    LIVES = 3,
    SAVE_MAGIC = 0x4F4C4548
};

typedef enum Mode {
    MODE_TITLE,
    MODE_PLAY,
    MODE_OVER
} Mode;

typedef struct Save {
    uint32_t magic;
    uint32_t best;
} Save;

typedef struct Hello {
    Mode mode;
    int paddle_x;
    int drawn_paddle_x;
    int ball_x;
    int ball_y;
    int drawn_ball_x;
    int drawn_ball_y;
    int speed;
    int lives;
    uint32_t score;
    uint32_t best;
    uint8_t color;
    bool save_dirty;
} Hello;

static const GsColor BACKGROUND = GS_RGB(16, 20, 40);
static const GsColor INK = GS_RGB(255, 255, 255);
static const GsColor DIM = GS_RGB(150, 160, 190);
static const GsColor COLORS[4] = {GS_RGB(255, 200, 40), GS_RGB(80, 220, 120), GS_RGB(90, 170, 255),
                                  GS_RGB(255, 90, 140)};

#define R GS_RGB(255, 60, 90)
static const GsColor HEART_PIXELS[8 * 8] = {
    0, R, R, 0, 0, R, R, 0, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R,
    0, R, R, R, R, R, R, 0, 0, 0, R, R, R, R, 0, 0, 0, 0, 0, R, R, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
#undef R
static const uint8_t HEART_MASK[8] = {0x66, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C, 0x18, 0x00};
static const GsSprite HEART = {8, 8, HEART_PIXELS, HEART_MASK};

static Hello hello;

static void write_number(char *text, const char *label, uint32_t value)
{
    char digits[11];
    int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0);
    while (*label != '\0') {
        *text++ = *label++;
    }
    while (count > 0) {
        *text++ = digits[--count];
    }
    *text = '\0';
}

static void draw_hud(void)
{
    char text[24];
    gs_fill(0, 0, GS_W, HUD_H, BACKGROUND);
    write_number(text, "Score ", hello.score);
    gs_text(8, 4, text, GS_FONT_SMALL, INK, BACKGROUND);
    for (int i = 0; i < hello.lives; i++) {
        gs_sprite(&HEART, GS_W - 16 - i * 12, 8);
    }
    gs_line(0, HUD_H - 1, GS_W - 1, HUD_H - 1, DIM);
}

static void draw_paddle(void)
{
    int left = hello.paddle_x < hello.drawn_paddle_x ? hello.paddle_x : hello.drawn_paddle_x;
    int right = hello.paddle_x > hello.drawn_paddle_x ? hello.paddle_x : hello.drawn_paddle_x;
    if (gs_begin(left, PADDLE_Y, right - left + PADDLE_W, PADDLE_H, BACKGROUND)) {
        gs_fill(hello.paddle_x, PADDLE_Y, PADDLE_W, PADDLE_H, COLORS[hello.color]);
        gs_end();
    }
    hello.drawn_paddle_x = hello.paddle_x;
}

static void ball_box(int x0, int y0, int x1, int y1)
{
    int left = (x0 < x1 ? x0 : x1) - BALL_R;
    int top = (y0 < y1 ? y0 : y1) - BALL_R;
    int w = (x0 < x1 ? x1 - x0 : x0 - x1) + 2 * BALL_R + 1;
    int h = (y0 < y1 ? y1 - y0 : y0 - y1) + 2 * BALL_R + 1;
    if (top < HUD_H) {
        h -= HUD_H - top;
        top = HUD_H;
    }
    if (gs_begin(left, top, w, h, BACKGROUND)) {
        if (hello.mode == MODE_PLAY) {
            gs_disc(hello.ball_x, hello.ball_y, BALL_R, INK);
        }
        gs_fill(hello.drawn_paddle_x, PADDLE_Y, PADDLE_W, PADDLE_H, COLORS[hello.color]);
        gs_line(0, FLOOR_Y, GS_W - 1, FLOOR_Y, DIM);
        gs_end();
    }
}

static void draw_ball(void)
{
    ball_box(hello.drawn_ball_x, hello.drawn_ball_y, hello.ball_x, hello.ball_y);
    hello.drawn_ball_x = hello.ball_x;
    hello.drawn_ball_y = hello.ball_y;
}

static void new_ball(void)
{
    int x = hello.drawn_ball_x;
    int y = hello.drawn_ball_y;
    hello.ball_x = -100;
    hello.ball_y = -100;
    ball_box(x, y, x, y);
    hello.ball_x = BALL_R + (int)gs_rand_below(GS_W - 2 * BALL_R);
    hello.ball_y = HUD_H + BALL_R;
}

static void draw_title(void)
{
    char text[24];
    gs_clear(BACKGROUND);
    gs_circle(GS_W / 2, 120, 60, COLORS[hello.color]);
    gs_text_center(100, "Hello Game", GS_FONT_BIG, INK, BACKGROUND);
    gs_text_center(220, "Turn the wheel to move", GS_FONT_SMALL, DIM, BACKGROUND);
    gs_text_center(238, "OK: start", GS_FONT_SMALL, INK, BACKGROUND);
    write_number(text, "Best ", hello.best);
    gs_text_center(270, text, GS_FONT_SMALL, DIM, BACKGROUND);
}

static void redraw(void)
{
    if (hello.mode == MODE_TITLE) {
        draw_title();
        return;
    }
    gs_clear(BACKGROUND);
    draw_hud();
    gs_line(0, FLOOR_Y, GS_W - 1, FLOOR_Y, DIM);
    hello.drawn_paddle_x = hello.paddle_x;
    hello.drawn_ball_x = hello.ball_x;
    hello.drawn_ball_y = hello.ball_y;
    draw_paddle();
    if (hello.mode == MODE_PLAY) {
        draw_ball();
    } else {
        gs_text_center(140, "Game over", GS_FONT_BIG_2X, INK, BACKGROUND);
        gs_text_center(200, "OK: title", GS_FONT_SMALL, DIM, BACKGROUND);
    }
}

static void save_best(void)
{
    Save save = {SAVE_MAGIC, hello.best};
    if (hello.save_dirty && gs_write("save.bin", &save, sizeof save)) {
        hello.save_dirty = false;
    }
}

static void start(void)
{
    hello = (Hello){.mode = MODE_TITLE, .paddle_x = (GS_W - PADDLE_W) / 2};
    Save save;
    if (gs_read("save.bin", 0, &save, sizeof save) && save.magic == SAVE_MAGIC) {
        hello.best = save.best;
    }
}

static void begin_play(void)
{
    hello.mode = MODE_PLAY;
    hello.score = 0;
    hello.lives = LIVES;
    hello.speed = 2;
    new_ball();
    gs_blip(660, 80, GS_WAVE_TRIANGLE, 40, 70);
    gs_redraw();
}

static void play(const GsInput *input)
{
    hello.paddle_x += input->wheel * PADDLE_STEP;
    hello.paddle_x = hello.paddle_x < 0 ? 0 : hello.paddle_x > GS_W - PADDLE_W ? GS_W - PADDLE_W : hello.paddle_x;
    if ((input->pressed & (GS_BTN_UP | GS_BTN_DOWN)) != 0) {
        hello.color = (uint8_t)((hello.color + ((input->pressed & GS_BTN_UP) != 0 ? 1 : 3)) % 4);
        hello.drawn_paddle_x = hello.paddle_x;
        gs_blip(990, 30, GS_WAVE_SQUARE, 0, 40);
    }
    hello.ball_y += hello.speed + ((input->down & GS_BTN_OK) != 0 ? 3 : 0);
    bool caught = hello.ball_y + BALL_R >= PADDLE_Y && hello.ball_y - BALL_R < PADDLE_Y + PADDLE_H &&
                  hello.ball_x >= hello.paddle_x - BALL_R && hello.ball_x <= hello.paddle_x + PADDLE_W + BALL_R;
    if (caught) {
        hello.score++;
        hello.speed = 2 + (int)(hello.score / 5u);
        gs_blip((uint16_t)(520 + hello.score * 20u), 90, GS_WAVE_TRIANGLE, 30, 80);
        new_ball();
        draw_hud();
    } else if (hello.ball_y - BALL_R > FLOOR_Y) {
        hello.lives--;
        gs_blip(160, 300, GS_WAVE_SQUARE, -20, 80);
        new_ball();
        draw_hud();
        if (hello.lives == 0) {
            hello.mode = MODE_OVER;
            if (hello.score > hello.best) {
                hello.best = hello.score;
                hello.save_dirty = true;
            }
            save_best();
            gs_redraw();
            return;
        }
    }
    draw_ball();
    draw_paddle();
}

static void frame(const GsInput *input)
{
    if ((input->held & GS_BTN_UP) != 0) {
        gs_sound_enable(!gs_sound_enabled());
    }
    switch (hello.mode) {
    case MODE_TITLE:
        if ((input->pressed & GS_BTN_OK) != 0) {
            begin_play();
        } else if (input->wheel != 0) {
            hello.color = (uint8_t)((hello.color + 4 + (input->wheel > 0 ? 1 : 3)) % 4);
            gs_circle(GS_W / 2, 120, 60, COLORS[hello.color]);
        }
        break;
    case MODE_PLAY:
        play(input);
        break;
    case MODE_OVER:
        if ((input->pressed & GS_BTN_OK) != 0) {
            hello.mode = MODE_TITLE;
            gs_redraw();
        }
        break;
    }
}

const GsGame hello_game = {.fps = 30,
                           .background = GS_RGB(16, 20, 40),
                           .start = start,
                           .frame = frame,
                           .redraw = redraw,
                           .leave = save_best};

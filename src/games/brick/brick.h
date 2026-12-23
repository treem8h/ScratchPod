#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gs.h"

enum {
    BRICK_COLS = 8,
    BRICK_ROWS = 16,
    BRICK_W = 28,
    BRICK_H = 12,
    GRID_X = 8,
    GRID_Y = 40,
    FIELD_LEFT = 8,
    FIELD_RIGHT = 232,
    FIELD_TOP = 28,
    HUD_H = 20,
    PADDLE_Y = 296,
    PADDLE_H = 8,
    PADDLE_NORMAL_W = 32,
    PADDLE_WIDE_W = 48,
    BALL_SIZE = 6,
    MAX_BALLS = 6,
    MAX_CAPSULES = 4,
    MAX_SHOTS = 6,
    MAX_FX = 8,
    LEVEL_COUNT = 20,
    START_LIVES = 3,
    MAX_LIVES = 6,
    SAVE_BYTES = 32,
    BRICK_SAVE_MAGIC = 0x314B5242,
    BG_BYTES = 10240
};

typedef enum BrickKind {
    KIND_NONE,
    KIND_SPEAKER,
    KIND_TAPE,
    KIND_CRATE,
    KIND_HARD,
    KIND_METAL
} BrickKind;

typedef enum PowerType {
    POWER_WIDE,
    POWER_MULTI,
    POWER_SLOW,
    POWER_LASER,
    POWER_STICKY,
    POWER_LIFE,
    POWER_COUNT
} PowerType;

typedef enum PaddleMode {
    PADDLE_NORMAL,
    PADDLE_WIDE,
    PADDLE_LASER,
    PADDLE_STICKY
} PaddleMode;

typedef enum BrickMode {
    MODE_TITLE,
    MODE_SERVE,
    MODE_RUN,
    MODE_CLEAR,
    MODE_LOST,
    MODE_OVER,
    MODE_WIN
} BrickMode;

typedef struct Box {
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
} Box;

typedef struct Cell {
    uint8_t kind;
    uint8_t colour;
    uint8_t hits;
} Cell;

typedef struct Ball {
    int32_t x;
    int32_t y;
    int8_t angle;
    int8_t ydir;
    bool live;
    bool stuck;
    int16_t stick;
    Box drawn;
} Ball;

typedef struct Capsule {
    int32_t y;
    int16_t x;
    uint8_t type;
    bool live;
    Box drawn;
} Capsule;

typedef struct Shot {
    int16_t x;
    int16_t y;
    bool live;
    Box drawn;
} Shot;

typedef struct Fx {
    int16_t x;
    int16_t y;
    uint8_t art;
    uint8_t colour;
    uint8_t age;
    bool live;
    bool flash;
} Fx;

typedef struct Save {
    uint32_t magic;
    uint32_t best;
    uint8_t unlocked;
    uint8_t muted;
    uint8_t best_level;
    uint8_t spare[21];
} Save;

typedef struct Brick {
    BrickMode mode;
    Cell cells[BRICK_ROWS][BRICK_COLS];
    Ball balls[MAX_BALLS];
    Capsule capsules[MAX_CAPSULES];
    Shot shots[MAX_SHOTS];
    Fx fx[MAX_FX];
    int paddle_x;
    int paddle_w;
    PaddleMode paddle_mode;
    Box paddle_drawn;
    int paddle_flash;
    int wheel_rate;
    int level;
    int selected;
    int unlocked;
    int lives;
    uint32_t score;
    uint32_t best;
    int best_level;
    int remaining;
    int speed;
    int base_speed;
    int timer;
    int stall;
    int stick_timer;
    int shot_cooldown;
    int banner;
    int banner_timer;
    int theme;
    bool bg_ok;
    bool save_dirty;
    bool new_best;
    bool hud_dirty;
} Brick;

extern Brick brick;
extern const GsGame brick_game;

extern const char *const BRICK_LEVEL_NAMES[LEVEL_COUNT];
extern const char *const BRICK_LEVEL_NAMES_IT[LEVEL_COUNT];
extern const char *const BRICK_LEVELS[LEVEL_COUNT];

void brick_begin(int level);
void brick_clear_grid(void);
void brick_set_cell(int col, int row, char code);
void brick_drop_capsule(PowerType type, int x, int y);
int brick_ball_vx(const Ball *ball);
int brick_ball_vy(const Ball *ball);

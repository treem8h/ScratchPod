#pragma once

#include "gs.h"

extern const GsGame snake_game;

enum {
    SNAKE_COLS = 29,
    SNAKE_ROWS = 36,
    SNAKE_CELL = 8,
    SNAKE_FIELD_X = 4,
    SNAKE_FIELD_Y = 24,
    SNAKE_MODES = 4,
    SNAKE_SAVE_SIZE = 32
};

typedef enum SnakeMode {
    SNAKE_CLASSIC,
    SNAKE_WRAP,
    SNAKE_MAZE,
    SNAKE_BEAT
} SnakeMode;

typedef enum SnakeScreen {
    SNAKE_TITLE,
    SNAKE_READY,
    SNAKE_RUN,
    SNAKE_DYING,
    SNAKE_CLEAR,
    SNAKE_OVER
} SnakeScreen;

typedef enum SnakeKind {
    SNAKE_EMPTY,
    SNAKE_WALL,
    SNAKE_BODY,
    SNAKE_NOTE,
    SNAKE_GOLD,
    SNAKE_PILL
} SnakeKind;

typedef struct SnakeProbe {
    SnakeScreen screen;
    SnakeMode mode;
    int dir;
    int length;
    int head_col;
    int head_row;
    int tail_col;
    int tail_row;
    int stage;
    int pending_turns;
    uint32_t score;
    uint32_t best[SNAKE_MODES];
} SnakeProbe;

SnakeProbe snake_probe(void);
SnakeKind snake_cell(int col, int row);
void snake_put(int col, int row, SnakeKind kind);

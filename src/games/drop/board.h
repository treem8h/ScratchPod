#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    DROP_COLS = 7,
    DROP_ROWS = 17,
    DROP_CELL = 16,
    DROP_EMPTY = 0,
    DROP_COLOURS = 6,
    DROP_BEAT = 7
};

typedef struct DropBoard {
    uint8_t cell[DROP_ROWS][DROP_COLS];
} DropBoard;

typedef uint8_t DropMarks[DROP_ROWS][DROP_COLS];

typedef struct DropPiece {
    uint8_t size;
    uint8_t turn;
    uint8_t cells[3];
    int8_t col;
    int16_t y;
} DropPiece;

int drop_mark_matches(const DropBoard *board, DropMarks marks);
int drop_mark_beats(const DropBoard *board, DropMarks marks);
int drop_clear_marked(DropBoard *board, DropMarks marks);
bool drop_fall_step(DropBoard *board);
int drop_settle(DropBoard *board);

void drop_piece_offset(const DropPiece *piece, int index, int *dx, int *dy);
bool drop_piece_fits(const DropBoard *board, const DropPiece *piece, int col, int y);
int drop_piece_landing(const DropBoard *board, const DropPiece *piece);
bool drop_piece_rotate(const DropBoard *board, DropPiece *piece);
bool drop_piece_lock(DropBoard *board, const DropPiece *piece);

#pragma once

#include "board.h"
#include "gs.h"

enum {
    DROP_MODE_TITLE = 0,
    DROP_MODE_PLAY = 1,
    DROP_MODE_OVER = 2
};

enum {
    DROP_PHASE_FALL = 0,
    DROP_PHASE_FLASH = 1,
    DROP_PHASE_POP = 2,
    DROP_PHASE_DROP = 3,
    DROP_PHASE_DEAD = 4
};

enum {
    DROP_CLASSIC = 0,
    DROP_COUNTDOWN = 1,
    DROP_GAME_MODES = 2,
    DROP_COUNTDOWN_FRAMES = 2 * 60 * 30,
    DROP_SAVE_MAGIC = 0x504F5244,
    DROP_SAVE_BYTES = 32
};

typedef struct DropSave {
    uint32_t magic;
    uint16_t version;
    uint16_t games;
    uint32_t best[DROP_GAME_MODES];
    uint16_t best_level[DROP_GAME_MODES];
    uint16_t best_chain[DROP_GAME_MODES];
    uint32_t reserved[2];
} DropSave;

typedef struct DropInfo {
    int mode;
    int phase;
    int game_mode;
    uint32_t score;
    uint32_t best[DROP_GAME_MODES];
    int level;
    int chain;
    int max_chain;
    int cleared;
    int time_left;
    bool new_best;
} DropInfo;

extern const GsGame drop_game;

DropInfo drop_info(void);
DropBoard *drop_board(void);
DropPiece *drop_current(void);
DropPiece *drop_next(void);

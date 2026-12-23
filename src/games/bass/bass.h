#pragma once

#include "gs.h"

typedef enum BassMode {
    BASS_TITLE,
    BASS_PLAY,
    BASS_MARCH,
    BASS_DYING,
    BASS_OVER
} BassMode;

typedef struct BassPeek {
    BassMode mode;
    int wave;
    int lives;
    int bombs;
    int heat;
    bool overheated;
    int shield;
    int shield_cool;
    uint32_t score;
    uint32_t best;
    int multiplier;
    int left;
    int right;
    int planes;
    int paras;
    int shots;
    bool boss;
    int boss_hp;
    int angle;
} BassPeek;

extern const GsGame bass_game;

void bass_peek(BassPeek *out);
void bass_debug_wave(int wave);

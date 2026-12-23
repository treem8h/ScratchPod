#pragma once

#include <stdint.h>

#include "core/random.h"
#include "library/library.h"
#include "player.h"
#include "ui/screen.h"
#include "ui/theme.h"

enum {
    QUIZ_CHOICES = 5,
    QUIZ_ROUNDS = 10,
    QUIZ_ROUND_MS = 10000,
    QUIZ_NONE = 0xFF,
    QUIZ_LATE = 0xFE
};

typedef struct QuizScreen {
    Screen screen;
    const Library *library;
    Player *player;
    const Theme *theme;
    Random random;
    uint16_t tracks[QUIZ_CHOICES];
    uint8_t answer;
    uint8_t selected;
    uint8_t picked;
    uint8_t round;
    uint16_t score;
    uint32_t started_ms;
    uint32_t picked_ms;
    uint32_t now_ms;
    PlayerSnapshot before;
    bool borrowed;
} QuizScreen;

Screen *quiz_screen_init(QuizScreen *quiz, const Library *library, Player *player, const Theme *theme);
uint32_t quiz_points(uint32_t elapsed_ms);

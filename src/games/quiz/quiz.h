#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gs.h"

enum {
    QUIZ_CATEGORIES = 6,
    QUIZ_MAX_PLAYERS = 4,
    QUIZ_MAX_QUESTIONS = 1024,
    QUIZ_SEEN_BYTES = QUIZ_MAX_QUESTIONS / 8,
    QUIZ_RECORD_MAX = 255,
    QUIZ_TIME_FRAMES = 600,
    QUIZ_SOLO_LIVES = 3,
    QUIZ_RAPID_QUESTIONS = 10,
    QUIZ_ALL_SLICES = 0x3F,
    QUIZ_SLICE_BONUS = 250,
    QUIZ_MAX_LINES = 8
};

enum {
    QUIZ_LEVEL_NORMAL = 0,
    QUIZ_LEVEL_SLICE = 1,
    QUIZ_LEVEL_ANY = 2
};

typedef enum QuizScreen {
    QUIZ_MENU,
    QUIZ_PLAYERS,
    QUIZ_HANDOFF,
    QUIZ_SPIN,
    QUIZ_QUESTION,
    QUIZ_REVEAL,
    QUIZ_END,
    QUIZ_NO_DATA
} QuizScreen;

typedef enum QuizMode {
    QUIZ_SOLO,
    QUIZ_PARTY,
    QUIZ_RAPID
} QuizMode;

typedef enum QuizNext {
    QUIZ_NEXT_SPIN,
    QUIZ_NEXT_SLICE,
    QUIZ_NEXT_TURN,
    QUIZ_NEXT_RAPID,
    QUIZ_NEXT_END
} QuizNext;

typedef struct QuizPlayer {
    uint32_t score;
    uint8_t slices;
    uint8_t right;
    uint8_t asked;
} QuizPlayer;

typedef struct QuizSave {
    uint32_t magic;
    uint16_t version;
    uint16_t count;
    uint32_t bank;
    uint32_t best_solo;
    uint32_t best_rapid;
    uint32_t games;
    uint8_t sound_off;
    uint8_t reserved[3];
    uint8_t seen[QUIZ_SEEN_BYTES];
} QuizSave;

typedef struct QuizState {
    QuizScreen screen;
    QuizMode mode;
    QuizNext next;
    int cursor;
    int players;
    int turn;
    int lives;
    QuizPlayer player[QUIZ_MAX_PLAYERS];
    int category;
    int question;
    int difficulty;
    bool slice_question;
    uint8_t order[4];
    int selected;
    int chosen;
    bool right;
    uint32_t gained;
    int timer;
    int timer_w;
    GsColor timer_color;
    int asked;
    int angle;
    int speed;
    int needle_angle;
    bool spinning;
    int settle;
    bool stopped;
    bool new_record;
    int winner;
    uint16_t count;
    uint32_t bank;
    uint32_t meta_offset;
    uint32_t index_offset;
    uint16_t cat_first[QUIZ_CATEGORIES];
    uint16_t cat_count[QUIZ_CATEGORIES];
    uint8_t meta[QUIZ_MAX_QUESTIONS];
    char record[QUIZ_RECORD_MAX + 1];
    const char *text[5];
    QuizSave save;
    bool save_dirty;
} QuizState;

extern const GsGame quiz_game;

QuizState *quiz_state(void);
int quiz_pick(int category, int level);
bool quiz_load(int index);
uint32_t quiz_points(int difficulty, int frames_left);
int quiz_wrap(const char *text, int font, int width, uint8_t *starts, uint8_t *lengths, int max_lines);
int quiz_seen_count(void);
int quiz_correct_slot(void);

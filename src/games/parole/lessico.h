#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gs.h"

enum {
    LX_RACK = 7,
    LX_MIN = 3,
    LX_RECORD = 5,
    LX_MAX_ANSWERS = 160,
    LX_MAX_FOUND = 160,
    LX_SECRET_BONUS = 30,
    LX_SCAN_BYTES = 4000
};

typedef enum LxResult {
    LX_OK,
    LX_SHORT,
    LX_ALREADY,
    LX_UNKNOWN,
    LX_NO_DICTIONARY
} LxResult;

typedef struct LxDict {
    bool ready;
    uint32_t count;
    uint32_t base;
    uint32_t starts[27];
    uint32_t reads;
} LxDict;

typedef struct LxWord {
    uint8_t tiles[LX_RACK];
    uint8_t length;
} LxWord;

typedef struct LxScan {
    uint8_t letter;
    uint32_t next;
    bool done;
} LxScan;

typedef struct LxRound {
    char rack[LX_RACK];
    uint64_t secret;
    uint64_t answers[LX_MAX_ANSWERS];
    uint16_t answer_count;
    bool answers_capped;
    uint64_t found[LX_MAX_FOUND];
    uint16_t found_count;
    uint32_t score;
    bool secret_found;
    uint8_t longest;
    LxScan scan;
} LxRound;

uint64_t lx_encode(const char *word);
int lx_decode(uint64_t key, char *text);
int lx_key_length(uint64_t key);
uint64_t lx_key_from_record(const uint8_t *record);

int lx_letter_value(char letter);
uint32_t lx_word_score(uint64_t key);

bool lx_dict_open(LxDict *dict, const char *name);
LxResult lx_dict_find(LxDict *dict, const char *name, uint64_t key);

uint32_t lx_seed_count(const char *name);
bool lx_seed_read(const char *name, uint32_t index, uint64_t *key);
uint32_t lx_daily_index(uint32_t day, uint32_t count);

void lx_round_begin(LxRound *round, uint64_t secret, uint32_t shuffle_seed);
bool lx_round_scan_step(LxRound *round, LxDict *dict, const char *name, uint8_t *buffer,
                        uint32_t capacity);
LxResult lx_round_submit(LxRound *round, LxDict *dict, const char *name, uint64_t key,
                         uint32_t *points);
bool lx_round_has_found(const LxRound *round, uint64_t key);

bool lx_word_add(LxWord *word, uint8_t tile);
bool lx_word_back(LxWord *word);
bool lx_word_uses(const LxWord *word, uint8_t tile);
uint64_t lx_word_key(const LxWord *word, const char *rack);
int lx_ring_step(const LxWord *word, int selected, int direction);

uint32_t lx_days_from_date(int year, int month, int day);
void lx_date_from_days(uint32_t days, int *year, int *month, int *day);

#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    K_STOCK = 0,
    K_WASTE = 1,
    K_FOUND = 2,
    K_TAB = 6,
    K_PILES = 13,
    K_PILE_MAX = 24,
    K_HISTORY = 240,
    K_UP = 0x80
};

enum {
    K_HEARTS = 0,
    K_DIAMONDS = 1,
    K_CLUBS = 2,
    K_SPADES = 3
};

enum {
    KM_FLIP = 1,
    KM_DRAW = 2,
    KM_RECYCLE = 4
};

typedef struct KMove {
    uint8_t from;
    uint8_t to;
    uint8_t count;
    uint8_t flags;
} KMove;

typedef struct KBoard {
    uint8_t n[K_PILES];
    uint8_t c[K_PILES][K_PILE_MAX];
} KBoard;

typedef struct KGame {
    KBoard b;
    uint8_t draw;
    uint8_t history_len;
    uint16_t moves;
    KMove history[K_HISTORY];
} KGame;

static inline uint8_t k_card(int rank, int suit, bool up)
{
    return (uint8_t)(rank | (suit << 4) | (up ? K_UP : 0));
}
static inline int k_rank(uint8_t card)
{
    return card & 0x0F;
}
static inline int k_suit(uint8_t card)
{
    return (card >> 4) & 3;
}
static inline bool k_red(uint8_t card)
{
    return k_suit(card) < K_CLUBS;
}
static inline bool k_up(uint8_t card)
{
    return (card & K_UP) != 0;
}
static inline bool k_is_tableau(int pile)
{
    return pile >= K_TAB && pile < K_PILES;
}
static inline bool k_is_foundation(int pile)
{
    return pile >= K_FOUND && pile < K_TAB;
}
static inline uint8_t k_top(const KBoard *b, int pile)
{
    return b->n[pile] > 0 ? b->c[pile][b->n[pile] - 1] : 0;
}

void k_deal(KGame *game, uint8_t draw, uint32_t seed);
int k_run(const KBoard *b, int pile);
bool k_can_drop(const KBoard *b, int from, int count, int to);
bool k_move(KGame *game, int from, int count, int to, KMove *done);
bool k_draw(KGame *game, KMove *done);
bool k_undo(KGame *game, KMove *undone);
bool k_won(const KBoard *b);
int k_foundation_for(const KBoard *b, int pile);
bool k_next_home(const KBoard *b, int *from);
bool k_all_up(const KBoard *b);
bool k_auto_finishes(const KGame *game);
bool k_valid(const KGame *game);

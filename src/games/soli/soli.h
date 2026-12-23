#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gs.h"
#include "klondike.h"

extern const GsGame soli_game;

const KGame *soli_state(void);
void soli_cursor(int *pile, int *depth, bool *holding);
bool soli_won(void);
bool soli_autoplay(void);
uint32_t soli_wins(void);
void soli_set_game(const KGame *game);

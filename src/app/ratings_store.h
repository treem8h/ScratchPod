#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "library/library.h"

enum {
    RATINGS_SLOTS = 1024,
    RATINGS_FILE_BYTES = RATINGS_SLOTS * 4,
    RATINGS_MAX = 5
};

extern const char RATINGS_STORE_PATH[];

uint32_t ratings_track_key(const Library *library, uint16_t track);
uint8_t ratings_store_get(uint32_t key);
bool ratings_store_set(uint32_t key, uint8_t stars);
void ratings_index_reset(void);
void ratings_index_note(const Library *library, uint16_t track, uint8_t stars);

#pragma once

#include "game/gc.h"

enum {
    GC_FLAG_LAND = 1,
    GC_FLAG_CHECK = 2,
    GC_FLAG_COMBO = 4
};

enum {
    GC_FX_POP,
    GC_FX_SCORE,
    GC_FX_BLAST,
    GC_FX_WORD
};

enum {
    GC_WORD_GAP = 5,
    GC_WORD_COMBO = 4
};

GcBox gc_disc_box(uint32_t drawn);
int gc_track_run(const GcTrack *track, int index, int *low);
void gc_fx_add(uint8_t kind, int x, int y, uint8_t color, int32_t value);
char *gc_number(char *text, uint32_t value, int digits);
bool gc_bg_valid(void);
void gc_bg_changed(void);
uint8_t *gc_sprite_store(uint32_t *capacity);
void gc_sprite_index(int id, uint32_t offset);
void gc_sprite_forget(void);
uint8_t gc_level_total(void);

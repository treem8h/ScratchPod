#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hal/input.h"

enum {
    HAL_SCRATCH_NAME_CAPACITY = 24,
    HAL_SCRATCH_PEAKS = 64,
    HAL_SCRATCH_ANGLES = 64,
    HAL_GAMES_MEMORY_BYTES = 2304
};

typedef struct HalScratchStatus {
    uint8_t loaded;
    uint8_t slot;
    bool enabled;
    bool open;
    bool motor;
    bool held;
    uint8_t level;
    uint8_t angle;
    uint8_t cursor;
    uint32_t load_ms;
    const uint8_t *peaks;
    char name[HAL_SCRATCH_NAME_CAPACITY];
} HalScratchStatus;

typedef enum HalScratchProblem {
    HAL_SCRATCH_READY,
    HAL_SCRATCH_MISSING,
    HAL_SCRATCH_DAMAGED,
    HAL_SCRATCH_OTHER_BUILD
} HalScratchProblem;

typedef struct HalScratchModule {
    void *(*open)(const void *theme, void *settings);
    void (*raw)(HalKeyTransition transition);
    bool (*take_exit)(void);
} HalScratchModule;

const HalScratchModule *hal_scratch_module(HalScratchProblem *problem);
const HalScratchModule *hal_game_module(const char *path, HalScratchProblem *problem);
void *hal_games_memory(void);

uint8_t hal_scratch_load(void);
void hal_scratch_enable(bool enabled);
void hal_scratch_next_sample(void);
void hal_scratch_cue(void);
void hal_scratch_cut(bool open);
void hal_scratch_set_level(uint8_t percent);
void hal_scratch_set_motor(bool on);
void hal_scratch_hold_wheel(bool held);
void hal_scratch_set_live(bool live);
HalScratchStatus hal_scratch_status(void);

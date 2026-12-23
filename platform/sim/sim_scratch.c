#include "hal/audio.h"
#include "hal/scratch.h"

#include <stddef.h>

void hal_audio_click(void)
{
}

void hal_audio_set_gapless(bool gapless)
{
    (void)gapless;
}

void hal_audio_set_scratch_bed(bool on)
{
    (void)on;
}

const HalScratchModule *hal_scratch_module(HalScratchProblem *problem)
{
    *problem = HAL_SCRATCH_MISSING;
    return NULL;
}

const HalScratchModule *hal_game_module(const char *path, HalScratchProblem *problem)
{
    (void)path;
    *problem = HAL_SCRATCH_MISSING;
    return NULL;
}

void *hal_games_memory(void)
{
    static uint64_t memory[1024];
    return memory;
}

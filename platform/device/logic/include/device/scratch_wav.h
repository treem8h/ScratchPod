#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef bool (*ScratchWavRead)(void *context, uint32_t offset, void *buffer, uint32_t length);

typedef struct ScratchWav {
    uint32_t data_offset;
    uint32_t data_bytes;
    uint32_t rate;
    uint16_t channels;
} ScratchWav;

bool scratch_wav_parse(ScratchWavRead read, void *context, uint32_t size, ScratchWav *wav);

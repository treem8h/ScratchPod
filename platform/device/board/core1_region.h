#pragma once

#include <stdint.h>

#include "device/core1_control.h"
#include "device/core1_stream.h"
#include "registers.h"

#define CORE1_IDLE_TICKS 50000u
#define CORE1_SYSTICK_WAKE 0x7u

_Static_assert(CORE1_STREAM_SAMPLES +
                       sizeof(int32_t[STREAM_SLOTS][FLAC_MAX_CHANNELS][FLAC_MAX_BLOCK]) <=
                   CORE1_STREAM_RING,
               "the core 1 output slots must end below the input ring");
_Static_assert(CORE1_STREAM_CONTROL + sizeof(StreamControl) <=
                   CORE1_SHARED_BASE + CORE1_SHARED_BYTES,
               "the stream control block must fit in the shared block");

static inline StreamRegion core1_region(void)
{
    return (StreamRegion){
        .control = (volatile StreamControl *)(uintptr_t)CORE1_STREAM_CONTROL,
        .samples = (int32_t (*)[FLAC_MAX_CHANNELS][FLAC_MAX_BLOCK])(uintptr_t)CORE1_STREAM_SAMPLES,
        .ring = (volatile uint8_t *)(uintptr_t)CORE1_STREAM_RING,
        .ring_bytes = CORE1_STREAM_RING_BYTES,
    };
}

static inline void core1_stream_run(Core1Stream *stream)
{
#ifdef NEOPOD_CORE1_IDLE_WFI
    register_write(SYSTICK_CTRL, 0);
    register_write(SYSTICK_RELOAD, CORE1_IDLE_TICKS - 1u);
    register_write(SYSTICK_CURRENT, 0);
    register_write(SCB_ICSR, SCB_ICSR_PENDSTCLR);
    register_write(SYSTICK_CTRL, CORE1_SYSTICK_WAKE);
#endif
    for (;;) {
        bool worked = core1_stream_step(stream);
#ifdef NEOPOD_CORE1_IDLE_WFI
        if (!worked) {
            __asm__ volatile("dsb\n\twfi" ::: "memory");
            register_write(SCB_ICSR, SCB_ICSR_PENDSTCLR);
        }
#else
        (void)worked;
#endif
    }
}

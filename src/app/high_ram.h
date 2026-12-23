#pragma once

#if defined(__ARM_EABI__)
#define HIGH_RAM __attribute__((section(".high_ram")))
#else
#define HIGH_RAM
#endif

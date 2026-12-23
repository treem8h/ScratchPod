#pragma once

#include <stddef.h>

#include "gs.h"
#include "hal/scratch.h"

enum {
    GS_TITLE_CAPACITY = 20,
    GS_ID_CAPACITY = 12
};

typedef struct GsModuleInfo {
    HalScratchModule entry;
    uint16_t abi;
    uint16_t version;
    char title[GS_TITLE_CAPACITY];
    char id[GS_ID_CAPACITY];
    const GsGame *game;
} GsModuleInfo;

_Static_assert(offsetof(GsModuleInfo, abi) == 0x0C, "the ABI word sits at file offset 0x1C");
_Static_assert(offsetof(GsModuleInfo, title) == 0x10, "the title sits at file offset 0x20");
_Static_assert(offsetof(GsModuleInfo, game) == 0x30, "the game table sits at file offset 0x40");

extern const GsModuleInfo GS_MODULE_INFO;

void *gs_module_open(const void *theme, void *settings);
void gs_module_raw(HalKeyTransition transition);
bool gs_module_take_exit(void);

#define GS_MODULE(ID, TITLE, VERSION, GAME)                                                         \
    const GsModuleInfo GS_MODULE_INFO __attribute__((section(".rodata.GAME_MODULE_ENTRY"), used)) = \
        {{gs_module_open, gs_module_raw, gs_module_take_exit}, GS_ABI, (VERSION), TITLE, ID, &(GAME)}

#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    LANG_MAGIC = 0x474E414C,
    LANG_HEADER_BYTES = 16,
    LANG_PACK_BYTES = 7168,
    LANG_ENGLISH = 1,
    LANG_ITALIAN = 2
};

bool lang_pack_valid(const void *pack);
void lang_use(const void *pack, uintptr_t low, uintptr_t high);
const char *lang_text(const char *text);

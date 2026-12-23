#include "core/lang.h"

#include "core/hash.h"

static const uint32_t *lang_pack;
static uintptr_t lang_low;
static uintptr_t lang_high;

bool lang_pack_valid(const void *pack)
{
    const uint32_t *words = pack;
    uint32_t size = words[1];
    uint32_t count = words[LANG_HEADER_BYTES / 4];
    uint32_t texts = LANG_HEADER_BYTES + 4;
    if (words[0] != LANG_MAGIC || words[3] != 0 || size > LANG_PACK_BYTES || size <= texts ||
        count > (size - texts) / 6 || ((const uint8_t *)pack)[size - 1] != 0) {
        return false;
    }
    texts += count * 6;
    const uint16_t *offsets = (const uint16_t *)(const void *)(words + LANG_HEADER_BYTES / 4 + 1 + count);
    for (uint32_t index = 0; index < count; index++) {
        if (offsets[index] < texts || offsets[index] >= size) {
            return false;
        }
    }
    return true;
}

void lang_use(const void *pack, uintptr_t low, uintptr_t high)
{
    lang_pack = pack;
    lang_low = low;
    lang_high = high;
}

const char *lang_text(const char *text)
{
    const uint32_t *pack = lang_pack;
    uintptr_t at = (uintptr_t)text;
    if (pack == 0 || at < lang_low || at >= lang_high) {
        return text;
    }
    uint32_t key = HASH_START;
    for (const unsigned char *cursor = (const unsigned char *)text; *cursor != 0; cursor++) {
        key = (key ^ *cursor) * HASH_PRIME;
    }
    uint32_t count = pack[LANG_HEADER_BYTES / 4];
    const uint32_t *keys = pack + LANG_HEADER_BYTES / 4 + 1;
    uint32_t low = 0;
    uint32_t high = count;
    while (low < high) {
        uint32_t middle = (low + high) / 2;
        if (keys[middle] < key) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if (low < count && keys[low] == key) {
        return (const char *)pack + ((const uint16_t *)(const void *)(keys + count))[low];
    }
    return text;
}

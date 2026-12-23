#include <stddef.h>

#include "gc_internal.h"

enum {
    MAGIC = 0x31414347u,
    TAG_SPRITES = 0x54525053u,
    TAG_LEVELS = 0x4C56454Cu,
    TAG_BG = 0x00004742u,
    MAX_CHUNKS = 24,
    TITLE_DIGITS = 0x4954u
};

_Static_assert(offsetof(GcLevel, points) == 28, "level records are 28 header bytes");
_Static_assert(sizeof(GcLevel) == 28 + GC_MAX_PATHS * GC_MAX_CONTROL * 4, "level record size");

static uint32_t le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

static bool read_at(uint32_t offset, void *buffer, uint32_t length)
{
    return gc.have_assets && offset + length <= gc.assets.size &&
           gc.assets.read(gc.assets.context, offset, buffer, length);
}

static bool load_sprites(uint32_t offset, uint32_t size)
{
    uint8_t head[2 + GC_SPRITES * 2];
    uint32_t capacity = 0;
    uint8_t *store = gc_sprite_store(&capacity);
    if (size < sizeof head || size - sizeof head > capacity || !read_at(offset, head, sizeof head) ||
        head[0] != GC_SPRITES || !read_at(offset + sizeof head, store, size - sizeof head)) {
        return false;
    }
    uint32_t blob = size - (uint32_t)sizeof head;
    for (int i = 0; i < GC_SPRITES; i++) {
        uint32_t at = (uint32_t)head[2 + i * 2] | (uint32_t)head[3 + i * 2] << 8;
        if (at + 34 > blob || (at & 1u) != 0) {
            return false;
        }
        uint32_t w = store[at];
        uint32_t h = store[at + 1];
        if (w == 0 || h == 0 || w > 64 || h > 64 || at + 34 + (w + 1) / 2 * h > blob) {
            return false;
        }
    }
    for (int i = 0; i < GC_SPRITES; i++) {
        gc_sprite_index(i, (uint32_t)head[2 + i * 2] | (uint32_t)head[3 + i * 2] << 8);
    }
    return true;
}

bool gc_use_assets(GcReader reader)
{
    gc.assets = reader;
    gc.have_assets = true;
    gc.asset_levels = 0;
    for (int i = 0; i <= GC_BUILTIN_LEVELS; i++) {
        gc.bg_offsets[i] = 0;
    }
    uint8_t head[8];
    if (!read_at(0, head, sizeof head) || le32(head) != MAGIC || le32(head + 4) > MAX_CHUNKS) {
        gc.have_assets = false;
        return false;
    }
    uint32_t count = le32(head + 4);
    bool sprites = false;
    for (uint32_t i = 0; i < count; i++) {
        uint8_t entry[12];
        if (!read_at(8 + i * 12, entry, sizeof entry)) {
            break;
        }
        uint32_t tag = le32(entry);
        uint32_t offset = le32(entry + 4);
        uint32_t size = le32(entry + 8);
        if (tag == TAG_SPRITES) {
            sprites = load_sprites(offset, size);
        } else if (tag == TAG_LEVELS) {
            uint8_t levels[4];
            if (read_at(offset, levels, 4) && le32(levels) <= 255 &&
                4 + le32(levels) * sizeof(GcLevel) <= size) {
                gc.level_offset = offset + 4;
                gc.asset_levels = (uint8_t)le32(levels);
            }
        } else if ((tag & 0xFFFFu) == TAG_BG && size <= GC_BG_BYTES) {
            uint32_t digits = tag >> 16;
            int index = (int)(digits >> 8 & 0xFF) - '0' + ((int)(digits & 0xFF) - '0') * 10;
            index = digits == TITLE_DIGITS ? GC_BUILTIN_LEVELS : index;
            if (index >= 0 && index <= GC_BUILTIN_LEVELS) {
                gc.bg_offsets[index] = offset;
                gc.bg_sizes[index] = (uint16_t)size;
            }
        }
    }
    if (!sprites) {
        gc_make_sprites();
    }
    return true;
}

bool gc_asset_level(uint8_t index, GcLevel *level)
{
    if (gc.asset_levels == 0 || index >= gc.asset_levels ||
        !read_at(gc.level_offset + index * (uint32_t)sizeof(GcLevel), level, sizeof(GcLevel))) {
        return false;
    }
    bool ok = level->paths >= 1 && level->paths <= GC_MAX_PATHS && level->colors >= 2 &&
              level->colors <= GC_COLORS && level->discs > 0 && level->speed > 0;
    for (int p = 0; ok && p < level->paths; p++) {
        ok = level->counts[p] >= 2 && level->counts[p] <= GC_MAX_CONTROL;
    }
    level->name[GC_NAME - 1] = '\0';
    return ok;
}

bool gc_load_background(uint8_t level)
{
    uint32_t offset = level <= GC_BUILTIN_LEVELS ? gc.bg_offsets[level] : 0;
    if (offset == 0 || !read_at(offset, gc_bg, gc.bg_sizes[level])) {
        return false;
    }
    gc_bg_changed();
    if (!gc_bg_valid()) {
        return false;
    }
    gc.bg_artist = true;
    return true;
}

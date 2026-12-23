#include "ratings_store.h"

#include "hal/storage.h"
#include "player.h"
#include "playback/spoken.h"

enum {
    CHUNK_SLOTS = 64,
    STARS_MASK = 7,
    KEY_MARK = 8
};

const char RATINGS_STORE_PATH[] = "/.echo/ratings.bin";

uint32_t ratings_track_key(const Library *library, uint16_t track)
{
    LibraryTrack record;
    char path[PLAYER_PATH_CAPACITY];
    if (!library_read_track(library, track, &record) ||
        !library_read_string(library, record.path, path, sizeof path)) {
        return 0;
    }
    return (spoken_track_key(path) & ~(uint32_t)STARS_MASK) | KEY_MARK;
}

static int32_t find(uint32_t key, uint32_t *value, int32_t *empty)
{
    HalFile file;
    uint32_t words[CHUNK_SLOTS];
    *empty = -1;
    if (key == 0 || !hal_file_open(&file, RATINGS_STORE_PATH)) {
        return -1;
    }
    uint32_t slots = file.size / 4 < RATINGS_SLOTS ? file.size / 4 : RATINGS_SLOTS;
    int32_t found = -1;
    for (uint32_t base = 0; base < slots && found < 0; base += CHUNK_SLOTS) {
        uint32_t count = slots - base < CHUNK_SLOTS ? slots - base : CHUNK_SLOTS;
        if (!hal_file_read(file, base * 4, words, count * 4)) {
            break;
        }
        for (uint32_t index = 0; index < count; index++) {
            if (words[index] == 0) {
                *empty = *empty < 0 ? (int32_t)(base + index) : *empty;
            } else if (((words[index] ^ key) & ~(uint32_t)STARS_MASK) == 0) {
                found = (int32_t)(base + index);
                *value = words[index];
                break;
            }
        }
    }
    hal_file_close(&file);
    return found;
}

uint8_t ratings_store_get(uint32_t key)
{
    uint32_t value = 0;
    int32_t empty;
    return find(key, &value, &empty) >= 0 ? (uint8_t)(value & STARS_MASK) : 0;
}

bool ratings_store_set(uint32_t key, uint8_t stars)
{
    uint32_t value = 0;
    int32_t empty;
    int32_t slot = find(key, &value, &empty);
    slot = slot >= 0 ? slot : stars > 0 ? empty : -1;
    if (key == 0 || slot < 0) {
        return stars == 0;
    }
    value = stars > 0 ? (key & ~(uint32_t)STARS_MASK) | (stars > RATINGS_MAX ? RATINGS_MAX : stars) : 0;
    return hal_file_write_at(RATINGS_STORE_PATH, (uint32_t)slot * 4, &value, sizeof value);
}

#include "ratings_store.h"

#include "hal/audio.h"
#include "hal/storage.h"
#include "library/library_browse.h"
#include "player.h"
#include "playback/spoken.h"

enum {
    CHUNK_SLOTS = 64,
    STARS_MASK = 7,
    KEY_MARK = 8,
    STARS_SHIFT = 16,
    TRACK_MASK = 0xFFFF,
    TRACKS_PER_SERVICE = 16
};

typedef struct RatedIndex {
    bool built;
    uint32_t fingerprint;
    uint16_t starts[RATINGS_MAX + 1];
    uint32_t entries[RATINGS_SLOTS];
} RatedIndex;

static RatedIndex rated;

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

static void recount(uint32_t count)
{
    uint32_t at = 0;
    for (uint32_t rank = 0; rank <= RATINGS_MAX; rank++) {
        while (at < count && rated.entries[at] >> STARS_SHIFT < rank) {
            at++;
        }
        rated.starts[rank] = (uint16_t)at;
    }
}

static uint32_t rated_count(void)
{
    return rated.starts[RATINGS_MAX];
}

static void insert(uint32_t count, uint32_t entry)
{
    uint32_t at = count;
    for (; at > 0 && rated.entries[at - 1] > entry; at--) {
        rated.entries[at] = rated.entries[at - 1];
    }
    rated.entries[at] = entry;
}

static uint32_t entry_of(uint32_t word, uint16_t track)
{
    uint32_t stars = word & STARS_MASK;
    return (RATINGS_MAX - (stars > RATINGS_MAX ? RATINGS_MAX : stars)) << STARS_SHIFT | track;
}

static uint32_t load_keys(void)
{
    HalFile file;
    uint32_t count = 0;
    if (!hal_file_open(&file, RATINGS_STORE_PATH)) {
        return 0;
    }
    uint32_t slots = file.size / 4 < RATINGS_SLOTS ? file.size / 4 : RATINGS_SLOTS;
    if (hal_file_read(file, 0, rated.entries, slots * 4)) {
        for (uint32_t slot = 0; slot < slots; slot++) {
            uint32_t word = rated.entries[slot];
            if ((word & STARS_MASK) != 0) {
                rated.entries[count++] = word;
            }
        }
    }
    hal_file_close(&file);
    return count;
}

static void build(const Library *library)
{
    uint32_t keys = load_keys();
    uint32_t found = 0;
    uint32_t tracks = library_music_count(library, LIBRARY_TRACKS);
    for (uint32_t track = 0; track < tracks && found < keys; track++) {
        if (track % TRACKS_PER_SERVICE == 0) {
            hal_audio_service();
        }
        uint32_t key = ratings_track_key(library, (uint16_t)track);
        for (uint32_t at = found; at < keys; at++) {
            uint32_t word = rated.entries[at];
            if (((word ^ key) & ~(uint32_t)STARS_MASK) == 0) {
                rated.entries[at] = rated.entries[found];
                insert(found++, entry_of(word, (uint16_t)track));
                break;
            }
        }
    }
    recount(found);
    rated.fingerprint = library_fingerprint(library);
    rated.built = true;
}

static uint32_t rated_tracks(const Library *library, uint32_t stars, uint32_t position,
                             uint16_t *track)
{
    if (!rated.built || rated.fingerprint != library_fingerprint(library)) {
        build(library);
    }
    uint32_t first = stars == 0 ? 0 : rated.starts[RATINGS_MAX - stars];
    uint32_t end = rated.starts[stars == 0 ? RATINGS_MAX : RATINGS_MAX + 1 - stars];
    if (position < end - first) {
        *track = (uint16_t)(rated.entries[first + position] & TRACK_MASK);
    }
    return end - first;
}

void ratings_index_reset(void)
{
    rated.built = false;
    browse_use_rated(rated_tracks);
}

void ratings_index_note(const Library *library, uint16_t track, uint8_t stars)
{
    if (!rated.built || track >= library_music_count(library, LIBRARY_TRACKS)) {
        return;
    }
    uint32_t count = rated_count();
    uint32_t at = 0;
    while (at < count && (rated.entries[at] & TRACK_MASK) != track) {
        at++;
    }
    for (count -= at < count ? 1 : 0; at < count; at++) {
        rated.entries[at] = rated.entries[at + 1];
    }
    if (stars > 0 && count < RATINGS_SLOTS) {
        insert(count++, entry_of(stars, track));
    }
    recount(count);
}

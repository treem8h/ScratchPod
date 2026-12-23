#include "hal/scratch.h"

#include "board.h"
#include "device/scratch_mixer.h"
#include "device/scratch_wav.h"
#include "hal/audio.h"
#include "hal/clock.h"
#include "hal/storage.h"
#include "scratch_layout.h"
#include "screens/scratch_screen.h"

enum {
    STAGING_WORDS = 256,
    STAGING_BYTES = STAGING_WORDS * 4,
    PATH_CAPACITY = 128,
    FILE_NAME_CAPACITY = 48,
    GUARD_DIVISOR = 500,
    LEAD_DIVISOR = 250,
    CATCH_UP_DIVISOR = 4,
    REVOLUTION_TENTHS = 18,
    PERCENT = 100,
    TUNING_MAX_BYTES = 8192
};

typedef ScratchWav WavInfo;

typedef struct Region {
    uint32_t base;
    uint32_t words;
    bool core1;
} Region;

extern uint32_t scratch_bss_start;
extern uint32_t scratch_bss_end;

static const char FOLDER[] = "/.echo/scratch/";
static const char TUNING_PATH[] = "/.echo/scratch.txt";

static ScratchMixer mixer;
static ScratchScreen screen;
static bool enabled;
static bool open;
static bool wheel_held;
static bool uses_core1;
static uint32_t wheel_offset;
static int32_t wheel_value;
static uint32_t placement;
static uint32_t load_ms;
static uint32_t staging[STAGING_WORDS];
static HalDirEntry entry;
static char names[SCRATCH_SLOTS][HAL_SCRATCH_NAME_CAPACITY];
static char files[SCRATCH_SLOTS][FILE_NAME_CAPACITY];
static uint8_t peaks[SCRATCH_SLOTS][HAL_SCRATCH_PEAKS];
static uint32_t mixed_until;
static uint32_t last_consumed;
static bool mixed_valid;

static const BoardScratchHost *host(void)
{
    return *(const BoardScratchHost *const volatile *)(uintptr_t)SCRATCH_MODULE_HOST;
}

static uint16_t le16(const uint8_t *bytes)
{
    return (uint16_t)(bytes[0] | bytes[1] << 8);
}

static bool read_file(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    const HalFile *file = context;
    return hal_file_read(*file, offset, buffer, length);
}

static bool read_wav_info(HalFile file, WavInfo *info)
{
    return scratch_wav_parse(read_file, &file, file.size, info);
}

static uint32_t copy_frames(HalFile file, const WavInfo *info, volatile uint32_t *destination,
                            uint32_t capacity_frames)
{
    uint32_t frame_bytes = 2u * info->channels;
    uint32_t frames = info->data_bytes / frame_bytes;
    frames = frames < capacity_frames ? frames : capacity_frames;
    uint32_t chunk_frames = STAGING_BYTES / frame_bytes;
    for (uint32_t done = 0; done < frames; done += chunk_frames) {
        uint32_t count = frames - done < chunk_frames ? frames - done : chunk_frames;
        if (!hal_file_read(file, info->data_offset + done * frame_bytes, staging,
                           count * frame_bytes)) {
            return done;
        }
        const uint8_t *bytes = (const uint8_t *)staging;
        for (uint32_t i = 0; i < count; i += 2) {
            int32_t pair[2] = {0, 0};
            for (uint32_t k = 0; k < 2 && i + k < count; k++) {
                const uint8_t *frame = bytes + (i + k) * frame_bytes;
                int32_t left = (int16_t)le16(frame);
                pair[k] = info->channels == 2 ? (left + (int16_t)le16(frame + 2)) / 2 : left;
            }
            destination[(done + i) / 2] =
                (uint32_t)(uint16_t)pair[0] | (uint32_t)(uint16_t)pair[1] << 16;
        }
        hal_audio_service();
    }
    return frames;
}

static void measure_peaks(uint8_t *out, const volatile uint32_t *words, uint32_t frames)
{
    for (uint32_t i = 0; i < HAL_SCRATCH_PEAKS; i++) {
        out[i] = 0;
    }
    for (uint32_t i = 0; i < frames; i++) {
        uint32_t word = words[i / 2];
        int32_t value = (i & 1u) != 0 ? (int16_t)(word >> 16) : (int16_t)(word & 0xFFFFu);
        uint32_t level = (uint32_t)(value < 0 ? -value : value) >> 7;
        uint32_t bucket = i * HAL_SCRATCH_PEAKS / frames;
        if (level > out[bucket]) {
            out[bucket] = (uint8_t)(level > 255 ? 255 : level);
        }
    }
}

static bool is_wav(const char *name)
{
    uint32_t length = 0;
    while (name[length] != '\0') {
        length++;
    }
    if (length < 5 || name[0] == '.' || name[length - 4] != '.') {
        return false;
    }
    const char *suffix = name + length - 3;
    return (suffix[0] | 0x20) == 'w' && (suffix[1] | 0x20) == 'a' && (suffix[2] | 0x20) == 'v';
}

static void copy_text(char *destination, uint32_t capacity, const char *first, const char *second)
{
    uint32_t at = 0;
    for (const char *part = first; *part != '\0' && at + 1 < capacity; part++) {
        destination[at++] = *part;
    }
    for (const char *part = second; *part != '\0' && at + 1 < capacity; part++) {
        destination[at++] = *part;
    }
    destination[at] = '\0';
}

static int compare(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }
    return (int)(uint8_t)*left - (int)(uint8_t)*right;
}

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;
    while (text[length] != '\0') {
        length++;
    }
    return length;
}

static uint32_t list_files(void)
{
    HalDir dir;
    if (!hal_dir_open(&dir, FOLDER)) {
        return 0;
    }
    uint32_t count = 0;
    while (hal_dir_next(&dir, &entry)) {
        if (entry.directory || entry.hidden || !is_wav(entry.name) ||
            length_of(entry.name) >= FILE_NAME_CAPACITY) {
            continue;
        }
        uint32_t at = count;
        while (at > 0 && compare(entry.name, files[at - 1]) < 0) {
            if (at < SCRATCH_SLOTS) {
                copy_text(files[at], FILE_NAME_CAPACITY, files[at - 1], "");
            }
            at--;
        }
        if (at < SCRATCH_SLOTS) {
            copy_text(files[at], FILE_NAME_CAPACITY, entry.name, "");
        }
        count = count < SCRATCH_SLOTS ? count + 1 : count;
    }
    hal_dir_close(&dir);
    return count;
}

static void display_name(char *destination, const char *file)
{
    uint32_t start = 0;
    while (file[start] >= '0' && file[start] <= '9') {
        start++;
    }
    start = start > 0 && file[start] == '_' ? start + 1 : 0;
    uint32_t end = length_of(file) - 4;
    uint32_t at = 0;
    for (uint32_t i = start; i < end && at + 1 < HAL_SCRATCH_NAME_CAPACITY; i++) {
        destination[at++] = file[i] == '_' ? ' ' : file[i];
    }
    destination[at] = '\0';
}

static bool core1_usable(void)
{
    return host()->flac_room(SCRATCH_CORE1_BASE - 0x01000000u) &&
           host()->placements() == placement;
}

static bool load_file(const char *name, Region *region)
{
    char path[PATH_CAPACITY];
    copy_text(path, sizeof path, FOLDER, name);
    HalFile file;
    if (!hal_file_open(&file, path)) {
        return false;
    }
    WavInfo info = {0};
    volatile uint32_t *destination = (volatile uint32_t *)(uintptr_t)region->base;
    uint32_t frames =
        read_wav_info(file, &info) ? copy_frames(file, &info, destination, region->words * 2) : 0;
    hal_file_close(&file);
    if (frames == 0 || !scratch_mixer_add_sample(&mixer, destination, frames, info.rate)) {
        return false;
    }
    uint32_t slot = mixer.sample_count - 1;
    display_name(names[slot], name);
    measure_peaks(peaks[slot], destination, frames);
    uint32_t used = (frames + 1) / 2;
    region->base += used * 4;
    region->words -= used;
    uses_core1 = uses_core1 || region->core1;
    return true;
}

static uint32_t wav_frames(const char *name)
{
    char path[PATH_CAPACITY];
    copy_text(path, sizeof path, FOLDER, name);
    HalFile file;
    if (!hal_file_open(&file, path)) {
        return 0;
    }
    WavInfo info = {0};
    uint32_t frames = read_wav_info(file, &info) ? info.data_bytes / (2u * info.channels) : 0;
    hal_file_close(&file);
    return frames;
}

static uint32_t full_level(void)
{
    return SCRATCH_UNITY * mixer.tuning.gain_percent / PERCENT;
}

static void read_tuning(void)
{
    mixer.tuning = scratch_tuning_defaults();
    HalFile file;
    if (!hal_file_open(&file, TUNING_PATH)) {
        return;
    }
    ScratchTuningReader reader = {0};
    for (uint32_t offset = 0; offset < file.size && offset < TUNING_MAX_BYTES; offset += STAGING_BYTES) {
        uint32_t length = file.size - offset < STAGING_BYTES ? file.size - offset : STAGING_BYTES;
        if (!hal_file_read(file, offset, staging, length)) {
            break;
        }
        scratch_tuning_read(&mixer.tuning, &reader, (const char *)staging, length);
    }
    hal_file_close(&file);
    scratch_tuning_finish(&mixer.tuning, &reader);
}

uint8_t hal_scratch_load(void)
{
    uint32_t started = hal_clock_milliseconds();
    enabled = false;
    read_tuning();
    uses_core1 = false;
    scratch_mixer_clear(&mixer);
    placement = host()->placements();
    wheel_offset = host()->wheel_count();
    wheel_value = 0;
    mixer.wheel = 0;
    uint32_t module_end = ((uint32_t)(uintptr_t)&scratch_bss_end + 3u) & ~3u;
    Region regions[2] = {
        {module_end, (SCRATCH_MODULE_END - module_end) / 4, false},
        {SCRATCH_CORE1_BASE, core1_usable() ? SCRATCH_CORE1_BYTES / 4 : 0, true},
    };
    uint32_t count = list_files();
    for (uint32_t index = 0; index < count; index++) {
        uint32_t words = (wav_frames(files[index]) + 1) / 2;
        Region *region = words <= regions[0].words ? &regions[0] : &regions[1];
        if (words > 0 && words <= region->words) {
            (void)load_file(files[index], region);
        }
    }
    load_ms = hal_clock_milliseconds() - started;
    return (uint8_t)mixer.sample_count;
}

void hal_scratch_enable(bool on)
{
    mixed_valid = false;
    scratch_mixer_set_motor(&mixer, true);
    enabled = on && mixer.sample_count > 0;
    if (!on) {
        hal_scratch_cut(false);
    }
}

void hal_scratch_next_sample(void)
{
    if (mixer.sample_count > 0) {
        scratch_mixer_select(&mixer, (mixer.pending_slot + 1) % mixer.sample_count);
    }
}

void hal_scratch_cue(void)
{
    scratch_mixer_cue(&mixer);
}

void hal_scratch_cut(bool is_open)
{
    open = is_open;
    scratch_mixer_cut(&mixer, is_open);
}

void hal_scratch_set_level(uint8_t percent)
{
    mixer.level = (int32_t)((uint32_t)percent * full_level() / PERCENT);
}

void hal_scratch_set_motor(bool on)
{
    scratch_mixer_set_motor(&mixer, on);
}

void hal_scratch_hold_wheel(bool held)
{
    wheel_held = held;
}

HalScratchStatus hal_scratch_status(void)
{
    HalScratchStatus status = {.loaded = (uint8_t)mixer.sample_count,
                               .slot = (uint8_t)mixer.pending_slot,
                               .enabled = enabled,
                               .open = open,
                               .level = (uint8_t)((uint32_t)mixer.level * PERCENT / full_level()),
                               .load_ms = load_ms};
    if (mixer.sample_count == 0) {
        return status;
    }
    const ScratchSample *sample = &mixer.samples[mixer.slot];
    uint32_t frame = (uint32_t)(mixer.position >> 16);
    frame = frame < sample->frames ? frame : sample->frames - 1;
    int64_t revolution = (int64_t)sample->rate * REVOLUTION_TENTHS / 10;
    int64_t turned = (mixer.travel >> 16) % revolution;
    turned = turned < 0 ? turned + revolution : turned;
    status.angle = (uint8_t)(turned * HAL_SCRATCH_ANGLES / revolution);
    status.cursor = (uint8_t)((uint64_t)frame * HAL_SCRATCH_PEAKS / sample->frames);
    status.motor = mixer.motor_on;
    status.held = mixer.held;
    status.peaks = peaks[mixer.slot];
    copy_text(status.name, sizeof status.name, names[mixer.pending_slot], "");
    return status;
}

static int32_t wheel(void)
{
    uint32_t count = host()->wheel_count();
    if (wheel_held) {
        wheel_offset = count - (uint32_t)wheel_value;
    }
    wheel_value = (int32_t)(count - wheel_offset);
    return wheel_value;
}

static void mix(uint32_t *ring, uint32_t ring_frames, uint32_t consumed, uint32_t buffered,
                uint32_t rate)
{
    if (!enabled || rate == 0) {
        mixed_valid = false;
        return;
    }
    if (uses_core1 && !core1_usable()) {
        enabled = false;
        scratch_mixer_clear(&mixer);
        return;
    }
    if ((int32_t)(consumed - last_consumed) < 0) {
        mixed_valid = false;
    }
    last_consumed = consumed;
    uint32_t guard = rate / GUARD_DIVISOR;
    uint32_t lead = rate / LEAD_DIVISOR;
    if ((int32_t)buffered <= (int32_t)guard) {
        return;
    }
    uint32_t from = consumed + guard;
    uint32_t to = consumed + (buffered < guard + lead ? buffered : guard + lead);
    open = (host()->keys_sampled() & (1u << KEY_VOLUME_UP)) == 0;
    scratch_mixer_cut(&mixer, open);
    scratch_mixer_set_rate(&mixer, rate);
    scratch_mixer_set_wheel(&mixer, wheel());
    if (mixed_valid) {
        if ((int32_t)(mixed_until - to) >= 0) {
            return;
        }
        if ((int32_t)(mixed_until - from) > 0) {
            from = mixed_until;
        } else {
            uint32_t missed = from - mixed_until;
            scratch_mixer_skip(&mixer, missed < rate / CATCH_UP_DIVISOR ? missed : rate / CATCH_UP_DIVISOR);
        }
    }
    scratch_mixer_render(&mixer, ring, ring_frames, from % ring_frames, to - from);
    mixed_until = to;
    mixed_valid = true;
}

static void *open_module(const void *theme, void *settings)
{
    for (uint32_t *word = &scratch_bss_start; word < &scratch_bss_end; word++) {
        *word = 0;
    }
    scratch_mixer_init(&mixer);
    host()->set_mixer(mix);
    return scratch_screen_init(&screen, theme, settings);
}

static void raw(HalKeyTransition transition)
{
    scratch_screen_raw(&screen, transition);
}

static bool take_exit(void)
{
    return scratch_screen_take_exit(&screen);
}

const HalScratchModule SCRATCH_MODULE_ENTRY __attribute__((section(".rodata.SCRATCH_MODULE_ENTRY"))) = {
    open_module, raw, take_exit};

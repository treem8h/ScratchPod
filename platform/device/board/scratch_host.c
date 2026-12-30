#include "hal/scratch.h"

#include <stddef.h>

#include "board.h"
#include "device/image_crc.h"
#include "device/wheel_hold.h"
#include "core/lang.h"
#include "hal/storage.h"
#include "hal/system.h"
#include "irq.h"
#include "scratch_layout.h"

static BoardScratchMix mixer;
static const char *loaded;
static volatile bool held_still;
static WheelHold wheel_hold;

static uint32_t live_wheel_count(void)
{
    return wheel_hold_read(&wheel_hold, board_wheel_count(), held_still);
}

static uint8_t live_keys_sampled(void)
{
    uint8_t keys = board_keys_sampled();
    return held_still ? (uint8_t)(keys & ~(1u << KEY_VOLUME_UP)) : keys;
}

void hal_scratch_set_live(bool on)
{
    uint32_t primask = irq_save();
    (void)live_wheel_count();
    held_still = !on;
    irq_restore(primask);
}

static const BoardScratchHost HOST = {
    .wheel_count = live_wheel_count,
    .keys_sampled = live_keys_sampled,
    .flac_room = board_core1_flac_room,
    .placements = board_core1_placements,
    .set_mixer = board_scratch_set_mixer,
};

static uint32_t le32(const volatile uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

void board_scratch_set_mixer(BoardScratchMix mix)
{
    mixer = mix;
}

void board_scratch_forget(void)
{
    mixer = NULL;
    loaded = NULL;
}

void board_scratch_mix(uint32_t *ring, uint32_t ring_frames, uint32_t consumed, uint32_t buffered,
                       uint32_t rate)
{
    if (mixer != NULL) {
        mixer(ring, ring_frames, consumed, buffered, rate);
    }
}

extern const uint8_t device_code_end[];

uint32_t board_firmware_fingerprint(void)
{
    static uint32_t fingerprint;
    if (fingerprint == 0) {
        const uint8_t *code = (const uint8_t *)(uintptr_t)SCRATCH_FIRMWARE_CODE;
        fingerprint = image_crc_update(0, code, (uint32_t)(device_code_end - code)) | 1u;
    }
    return fingerprint;
}

static HalScratchProblem load_at(const char *path, uint32_t magic, uint32_t at, uint32_t capacity, bool module)
{
    volatile uint8_t *base = (volatile uint8_t *)(uintptr_t)at;
    HalFile file;
    if (!hal_file_open(&file, path)) {
        return HAL_SCRATCH_MISSING;
    }
    uint32_t size = file.size;
    bool read = size > SCRATCH_MODULE_HEADER && size <= capacity &&
                hal_file_read(file, 0, (void *)(uintptr_t)at, size);
    hal_file_close(&file);
    if (!read || le32(base) != magic || le32(base + 4) != size ||
        image_crc_update(0, (const uint8_t *)(uintptr_t)(at + SCRATCH_MODULE_HEADER),
                         size - SCRATCH_MODULE_HEADER) != le32(base + 8)) {
        return HAL_SCRATCH_DAMAGED;
    }
    if (!module) {
        return HAL_SCRATCH_READY;
    }
    if ((le32(base + 12) | 1u) != board_firmware_fingerprint()) {
        return HAL_SCRATCH_OTHER_BUILD;
    }
    *(const BoardScratchHost *volatile *)(uintptr_t)SCRATCH_MODULE_HOST = &HOST;
    __asm__ volatile("dsb\n\tisb" ::: "memory");
    return HAL_SCRATCH_READY;
}

static HalScratchProblem load(const char *path, uint32_t magic)
{
    return load_at(path, magic, SCRATCH_MODULE_BASE, SCRATCH_MODULE_CAPACITY, true);
}

static uint32_t lang_pack[LANG_PACK_BYTES / 4];

bool hal_lang_load(bool italian)
{
    bool ready = italian &&
                 load_at("/.echo/lingua-it.bin", LANG_MAGIC, (uint32_t)(uintptr_t)lang_pack, sizeof lang_pack,
                         false) == HAL_SCRATCH_READY &&
                 lang_pack_valid(lang_pack);
    lang_use(ready ? lang_pack : NULL, SCRATCH_FIRMWARE_CODE, (uintptr_t)device_code_end);
    return ready;
}

static const HalScratchModule *module_at(const char *path, uint32_t magic,
                                        HalScratchProblem *problem)
{
    *problem = HAL_SCRATCH_READY;
    if (loaded != path) {
        board_scratch_forget();
        __asm__ volatile("" ::: "memory");
        *problem = load(path, magic);
        if (*problem != HAL_SCRATCH_READY) {
            return NULL;
        }
        loaded = path;
    }
    return (const HalScratchModule *)(uintptr_t)(SCRATCH_MODULE_BASE + SCRATCH_MODULE_HEADER);
}

const HalScratchModule *hal_scratch_module(HalScratchProblem *problem)
{
    return module_at(SCRATCH_MODULE_PATH, SCRATCH_MODULE_MAGIC, problem);
}

const HalScratchModule *hal_game_module(const char *path, HalScratchProblem *problem)
{
    loaded = NULL;
    return module_at(path, GAME_MODULE_MAGIC, problem);
}

static uint32_t games_memory[HAL_GAMES_MEMORY_BYTES / 4] __attribute__((section(".high_ram")));

void *hal_games_memory(void)
{
    return games_memory;
}

#include <stddef.h>

#include "board.h"
#include "gs_module.h"
#include "gs_port.h"
#include "hal/audio.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/storage.h"
#include "core/lang.h"
#include "settings_store.h"
#include "ui/screen.h"
#include "ui/slide.h"
#include "ui/theme.h"

enum {
    SETTLE_MS = SLIDE_DURATION_MS + 60,
    GUARD_DIVISOR = 500,
    LEAD_DIVISOR = 250,
    SAMPLE_MAX = 8388607,
    SOUND_SHIFT = 7,
    SERVICE_PIXELS = 2048,
    SERVICE_WRITE_COST = 32
};

extern uint32_t game_bss_start;
extern uint32_t game_bss_end;

static Screen screen;
static const SettingsStore *store;
static uint32_t wheel_last;
static uint32_t last_us;
static uint32_t entered_ms;
static bool settled;
static bool lit;
static bool awaiting_input;
static bool exit_signalled;
static volatile bool sound_active;
static bool mixed_valid;
static uint32_t mixed_until;
static uint32_t last_consumed;
static uint32_t unserviced;

void gs_port_write(int x, int y, int w, int h, const GsColor *pixels)
{
    hal_display_write(x, y, w, h, pixels);
    unserviced += (uint32_t)(w * h) + SERVICE_WRITE_COST;
    if (unserviced >= SERVICE_PIXELS) {
        unserviced = 0;
        hal_audio_service();
    }
}

uint32_t gs_port_size(const char *path)
{
    HalFile file;
    if (!hal_file_open(&file, path)) {
        return 0;
    }
    uint32_t size = file.size;
    hal_file_close(&file);
    return size;
}

bool gs_port_read(const char *path, uint32_t offset, void *buffer, uint32_t length)
{
    HalFile file;
    if (!hal_file_open(&file, path)) {
        return false;
    }
    bool read = offset <= file.size && length <= file.size - offset &&
                hal_file_read(file, offset, buffer, length);
    hal_file_close(&file);
    hal_audio_service();
    return read;
}

bool gs_port_save(const char *path, const void *bytes, uint32_t length)
{
    HalReserveResult reserved = hal_file_reserve(path, length);
    return (reserved == HAL_RESERVE_EXISTS || reserved == HAL_RESERVE_CREATED) &&
           hal_file_write(path, bytes, length);
}

static void add_to_ring(uint32_t *word, int32_t value)
{
    int32_t mixed = ((int32_t)*word >> 8) + value * (1 << SOUND_SHIFT);
    mixed = mixed > SAMPLE_MAX ? SAMPLE_MAX : mixed < -SAMPLE_MAX ? -SAMPLE_MAX : mixed;
    *word = (uint32_t)mixed << 8;
}

static void mix(uint32_t *ring, uint32_t ring_frames, uint32_t consumed, uint32_t buffered,
                uint32_t rate)
{
    if (!sound_active || rate == 0 || ring_frames == 0) {
        mixed_valid = false;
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
    if (mixed_valid) {
        if ((int32_t)(mixed_until - to) >= 0) {
            return;
        }
        if ((int32_t)(mixed_until - from) > 0) {
            from = mixed_until;
        }
    }
    for (uint32_t frame = from; frame != to; frame++) {
        int32_t value = gs_core_sample();
        if (value != 0) {
            uint32_t at = frame % ring_frames * 2;
            add_to_ring(&ring[at], value);
            add_to_ring(&ring[at + 1], value);
        }
    }
    mixed_until = to;
    mixed_valid = true;
}

static void leave(void)
{
    gs_core_leave();
    sound_active = false;
}

static void enter(void *context, uint32_t now_ms)
{
    (void)context;
    entered_ms = now_ms;
    settled = false;
    lit = board_display_lit();
    wheel_last = board_wheel_count();
    last_us = hal_clock_microseconds();
    sound_active = true;
    exit_signalled = false;
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    (void)context;
    (void)now_ms;
    if (event.key != KEY_BACK || !(gs_core_quit_requested() || gs_core_power())) {
        return screen_action_none();
    }
    leave();
    return screen_action_pop();
}

static void update(void *context, uint32_t now_ms)
{
    (void)context;
    uint32_t now_us = hal_clock_microseconds();
    uint32_t elapsed_us = now_us - last_us;
    last_us = now_us;
    uint32_t count = board_wheel_count();
    int32_t turned = (int32_t)(count - wheel_last);
    wheel_last = count;
    if (!board_display_lit()) {
        if (lit) {
            lit = false;
            gs_core_sleep();
        }
        return;
    }
    if (!lit) {
        lit = true;
        gs_core_wake();
        awaiting_input = store != NULL && store->settings.wheel_lock != WHEEL_LOCK_OFF;
    }
    if (awaiting_input || (!settled && now_ms - entered_ms < SETTLE_MS)) {
        return;
    }
    if (!settled) {
        settled = true;
        gs_core_wake();
        return;
    }
    gs_core_wheel(turned);
    gs_core_tick(elapsed_us);
}

static void draw(void *context, Canvas *canvas)
{
    (void)context;
    const GsGame *game = GS_MODULE_INFO.game;
    if (game->slide != NULL) {
        game->slide(canvas);
    } else {
        canvas_clear(canvas, game->background);
    }
}

void *gs_module_open(const void *theme, void *settings)
{
    for (uint32_t *word = &game_bss_start; word < &game_bss_end; word++) {
        *word = 0;
    }
    const Theme *look = theme;
    store = settings;
    gs_core_set_italian(store != NULL && store->settings.language == LANG_ITALIAN);
    gs_core_open(GS_MODULE_INFO.game, GS_MODULE_INFO.id, look->fonts.small, look->fonts.title,
                 hal_clock_microseconds());
    board_scratch_set_mixer(mix);
    screen = (Screen){.title = GS_MODULE_INFO.title,
                      .full_screen = true,
                      .paints_every_pixel = true,
                      .stays_on_wake = true,
                      .enter = enter,
                      .handle_key = handle_key,
                      .update = update,
                      .draw = draw};
    return &screen;
}

void gs_module_raw(HalKeyTransition transition)
{
    if (!board_display_lit()) {
        return;
    }
    if (awaiting_input) {
        awaiting_input = false;
        wheel_last = board_wheel_count();
        return;
    }
    uint8_t button = transition.key == KEY_PLAY          ? GS_BTN_OK
                     : transition.key == KEY_VOLUME_UP   ? GS_BTN_UP
                     : transition.key == KEY_VOLUME_DOWN ? GS_BTN_DOWN
                                                         : 0;
    if (button != 0) {
        gs_core_key(button, transition.pressed);
    }
}

bool gs_module_take_exit(void)
{
    if (!gs_core_quit_requested() || exit_signalled) {
        return false;
    }
    exit_signalled = true;
    return true;
}

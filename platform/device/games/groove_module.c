#include <stddef.h>

#include "game/gc.h"
#include "gs_module.h"
#include "gs_port.h"
#include "hal/audio.h"
#include "hal/clock.h"

enum {
    HEAL_ROWS = 8
};

static const char LEGACY_ASSETS[] = "/.echo/game/assets.bin";
static const char *const LEGACY_SAVES[2] = {"/.echo/game/save.bin", "/.echo/neo_game.sav"};

static const char *assets_path;
static uint32_t last_us;
static uint8_t bg_serial;
static int heal_row;

static bool read_assets(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    (void)context;
    return assets_path != NULL ? gs_read_path(assets_path, offset, buffer, length)
                               : gs_read("assets.bin", offset, buffer, length);
}

static void write_save(void)
{
    uint8_t bytes[GC_SAVE_BYTES];
    gc_save(bytes);
    gs_write("save.bin", bytes, GC_SAVE_BYTES);
    gc.save_dirty = false;
}

static void service(void)
{
    hal_audio_service();
}

static void start(void)
{
    gc_boot(gs_core_font(GS_FONT_SMALL), gs_core_font(GS_FONT_BIG), gs_rand());
    gc.service = service;
    gc.italian = gs_italian();
    uint32_t size = gs_file_size("assets.bin");
    if (size == 0) {
        assets_path = LEGACY_ASSETS;
        size = gs_port_size(LEGACY_ASSETS);
    }
    if (size != 0) {
        gc_use_assets((GcReader){read_assets, NULL, size});
    }
    uint8_t bytes[GC_SAVE_BYTES];
    if (gs_read("save.bin", 0, bytes, GC_SAVE_BYTES) ||
        gs_read_path(LEGACY_SAVES[0], 0, bytes, GC_SAVE_BYTES) ||
        gs_read_path(LEGACY_SAVES[1], 0, bytes, GC_SAVE_BYTES)) {
        gc_load_save(bytes, GC_SAVE_BYTES);
    }
    gc_title();
    last_us = hal_clock_microseconds();
}

static void present(void)
{
    gc_dirty_add((GcBox){0, (int16_t)heal_row, GC_W, HEAL_ROWS});
    heal_row = (heal_row + HEAL_ROWS) % GC_H;
    GsColor *tile = gs_buffer();
    int count = gc_collect_dirty();
    for (int i = 0; i < count; i++) {
        GcBox box = gc.dirty[i];
        int rows = GS_BOX_PIXELS / box.w;
        for (int top = box.y; top < box.y + box.h; top += rows) {
            int height = box.y + box.h - top < rows ? box.y + box.h - top : rows;
            gc_render(tile, (GcBox){box.x, (int16_t)top, box.w, (int16_t)height});
            gs_blit(box.x, top, box.w, height, tile);
        }
    }
    gc.dirty_count = 0;
}

static void frame(const GsInput *input)
{
    uint32_t now_us = hal_clock_microseconds();
    uint32_t elapsed_us = now_us - last_us;
    last_us = now_us;
    if ((input->pressed & GS_BTN_OK) != 0) {
        gc_key(GC_KEY_FIRE);
    }
    if ((input->pressed & (GS_BTN_UP | GS_BTN_DOWN)) != 0) {
        gc_key(GC_KEY_SWAP);
    }
    gc_wheel(input->wheel, elapsed_us / 1000u);
    gc_tick(elapsed_us);
    if (gc.bg_serial != bg_serial) {
        bg_serial = gc.bg_serial;
        gs_redraw();
    }
    if (gc.save_dirty && gc.mode != GC_PLAY) {
        write_save();
    }
    if (gc.exit_requested) {
        gc.exit_requested = false;
        gs_quit();
    }
    present();
}

static void redraw(void)
{
    gc_invalidate();
    last_us = hal_clock_microseconds();
}

static void leave(void)
{
    gc_pause();
    if (gc.save_dirty) {
        write_save();
    }
}

static bool power(void)
{
    gc_key(GC_KEY_BACK);
    bool quit = gc.exit_requested;
    gc.exit_requested = false;
    return quit;
}

static void slide(void *canvas)
{
    gc_draw_bg(canvas);
}

static const GsGame GROOVE = {.fps = 60,
                              .background = 0,
                              .start = start,
                              .frame = frame,
                              .redraw = redraw,
                              .leave = leave,
                              .power = power,
                              .sample = gc_sound_sample,
                              .slide = slide};

GS_MODULE("groove", "Groove Chain", 2, GROOVE);

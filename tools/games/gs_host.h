#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gs.h"

typedef struct GsHostStats {
    uint32_t writes;
    uint32_t pixels;
    uint32_t frame_pixels;
} GsHostStats;

void gs_host_open(const GsGame *game, const char *id, const char *card);
void gs_host_frames(int count);
void gs_host_key(uint8_t button, bool pressed);
void gs_host_tap(uint8_t button);
void gs_host_wheel(int32_t counts);
bool gs_host_power(void);
void gs_host_sleep(void);
void gs_host_wake(void);
bool gs_host_quit(void);
void gs_host_close(void);
GsColor gs_host_pixel(int x, int y);
const GsColor *gs_host_screen(void);
GsHostStats gs_host_stats(void);
int32_t gs_host_sample(void);
bool gs_host_png(const char *path);
bool gs_host_gif_begin(const char *path, int every);
void gs_host_gif_end(void);
int gs_host_run_script(const char *script_path, const char *out_dir);

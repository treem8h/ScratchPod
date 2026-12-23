#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/font.h"
#include "gs.h"

enum {
    GS_REPAINT_FRAMES = 3,
    GS_MAX_CATCH_UP = 2,
    GS_PATH_CAPACITY = 64
};

void gs_port_write(int x, int y, int w, int h, const GsColor *pixels);
uint32_t gs_port_size(const char *path);
bool gs_port_read(const char *path, uint32_t offset, void *buffer, uint32_t length);
bool gs_port_save(const char *path, const void *bytes, uint32_t length);

void gs_core_open(const GsGame *game, const char *id, const Font *small, const Font *big,
                  uint32_t seed);
void gs_core_key(uint8_t button, bool pressed);
void gs_core_wheel(int32_t counts);
bool gs_core_power(void);
void gs_core_tick(uint32_t elapsed_us);
void gs_core_sleep(void);
void gs_core_wake(void);
void gs_core_leave(void);
bool gs_core_quit_requested(void);
int32_t gs_core_sample(void);
const Font *gs_core_font(int font);
void gs_core_set_italian(bool italian);

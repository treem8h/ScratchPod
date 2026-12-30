#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "cover_cache.h"
#include "player.h"
#include "ui/screen.h"
#include "ui/theme.h"

typedef struct LyricsLine {
    uint16_t offset;
    uint16_t tenths;
    int32_t top;
} LyricsLine;

typedef struct LyricsScreen {
    Screen screen;
    Player *player;
    CoverCache *covers;
    const Theme *theme;
    LyricsLine *lines;
    char *text;
    uint16_t count;
    uint16_t track;
    int32_t scroll;
    int32_t height;
    int16_t followed;
    int16_t current;
    bool synced;
    bool loaded;
    uint32_t manual_until_ms;
    uint32_t now_ms;
} LyricsScreen;

uint16_t lyrics_parse(char *text, LyricsLine *lines, uint16_t capacity, bool *synced);
int lyrics_current_line(const LyricsLine *lines, uint16_t count, uint32_t position_ms);
uint32_t lyrics_frame_key(const LyricsScreen *lyrics);
Screen *lyrics_screen_init(LyricsScreen *lyrics, Player *player, CoverCache *covers, const Theme *theme);

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/random.h"
#include "gfx/canvas.h"
#include "gfx/font.h"

#define GC_TR(en, it) (gc.italian ? (it) : (en))

enum {
    GC_W = 240,
    GC_H = 320,
    GC_HUD = 20,
    GC_Q = 8,
    GC_D = 15 << GC_Q,
    GC_TOUCH = GC_D + (2 << GC_Q),
    GC_MAX_PATHS = 2,
    GC_MAX_DISCS = 112,
    GC_POINTS = 840,
    GC_SAMPLE_SHIFT = GC_Q + 2,
    GC_MAX_CONTROL = 96,
    GC_MAX_SHOTS = 3,
    GC_MAX_FX = 16,
    GC_MAX_DOTS = 40,
    GC_COLORS = 8,
    GC_FRAMES = 4,
    GC_SPRITES = 44,
    GC_SPRITE_BYTES = 6400,
    GC_BG_BYTES = 23040,
    GC_BG_BAND = 8,
    GC_PALETTE = 128,
    GC_LIVES = 3,
    GC_STEP_US = 16667,
    GC_SAVE_BYTES = 32,
    GC_NAME = 16,
    GC_BUILTIN_LEVELS = 12,
    GC_VOICES = 4,
    GC_WHEEL_COUNTS_PER_TURN = 40,
    GC_SAVE_VERSION = 2
};

enum {
    GC_SPRITE_MINI = GC_COLORS * GC_FRAMES,
    GC_SPRITE_BADGE = GC_SPRITE_MINI + GC_COLORS
};

typedef enum GcPower {
    GC_POWER_NONE,
    GC_POWER_SLOW,
    GC_POWER_REVERSE,
    GC_POWER_AIM,
    GC_POWER_BOMB
} GcPower;

typedef enum GcGuide {
    GC_GUIDE_OFF,
    GC_GUIDE_SHORT,
    GC_GUIDE_FULL
} GcGuide;

typedef enum GcMode {
    GC_TITLE,
    GC_INTRO,
    GC_PLAY,
    GC_PAUSE,
    GC_CLEAR,
    GC_LOSE,
    GC_OVER
} GcMode;

typedef enum GcKey {
    GC_KEY_FIRE,
    GC_KEY_SWAP,
    GC_KEY_BACK
} GcKey;

typedef enum GcSound {
    GC_SFX_SHOOT,
    GC_SFX_LAND,
    GC_SFX_POP,
    GC_SFX_POWER,
    GC_SFX_DANGER,
    GC_SFX_CLEAR,
    GC_SFX_LOSE,
    GC_SFX_SWAP
} GcSound;

typedef struct GcDisc {
    int32_t s;
    int16_t x;
    int16_t y;
    uint8_t color;
    uint8_t power;
    uint8_t flags;
    uint8_t gaps;
    int16_t vel;
    int8_t land_x;
    int8_t land_y;
    uint32_t drawn;
} GcDisc;

typedef struct GcTrack {
    uint16_t first;
    uint16_t count;
    int32_t length;
    uint16_t n;
    uint16_t to_spawn;
    uint8_t last_color;
    bool rushing;
    GcDisc d[GC_MAX_DISCS];
} GcTrack;

typedef struct GcShot {
    int32_t x;
    int32_t y;
    int32_t vx;
    int32_t vy;
    uint8_t color;
    bool live;
    uint8_t gaps;
    bool in_gap;
    uint32_t drawn;
} GcShot;

typedef struct GcBox {
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
} GcBox;

typedef struct GcFx {
    int16_t x;
    int16_t y;
    uint8_t kind;
    uint8_t color;
    uint8_t age;
    uint8_t life;
    int32_t value;
    GcBox box;
    uint32_t sig;
} GcFx;

typedef struct GcTracked {
    GcBox box;
    uint32_t sig;
} GcTracked;

typedef struct GcLevel {
    char name[GC_NAME];
    int16_t shooter_x;
    int16_t shooter_y;
    uint8_t colors;
    uint8_t discs;
    uint8_t speed;
    uint8_t rush;
    uint8_t paths;
    uint8_t counts[GC_MAX_PATHS];
    int16_t points[GC_MAX_PATHS][GC_MAX_CONTROL][2];
} GcLevel;

typedef bool (*GcRead)(void *context, uint32_t offset, void *buffer, uint32_t length);

typedef struct GcReader {
    GcRead read;
    void *context;
    uint32_t size;
} GcReader;

typedef struct GcVoice {
    uint32_t phase;
    uint32_t step;
    int32_t sweep;
    int32_t level;
    int32_t decay;
    uint32_t noise;
    uint8_t wave;
    volatile bool live;
} GcVoice;

typedef struct GcStats {
    uint32_t frames;
    uint32_t rects;
    uint32_t pixels;
    uint32_t steps;
} GcStats;

enum {
    GC_SLOT_SHOOTER,
    GC_SLOT_LEVEL,
    GC_SLOT_SCORE,
    GC_SLOT_LIVES,
    GC_SLOT_POWERS,
    GC_SLOT_GLOW0,
    GC_SLOT_GLOW1,
    GC_SLOT_BANNER,
    GC_SLOT_MENU,
    GC_SLOTS
};

typedef struct GcGame {
    const Font *small;
    const Font *big;
    void (*service)(void);
    bool italian;
    GcReader assets;
    bool have_assets;
    uint32_t level_offset;
    uint8_t asset_levels;
    uint32_t bg_offsets[GC_BUILTIN_LEVELS + 1];
    uint16_t bg_sizes[GC_BUILTIN_LEVELS + 1];
    Random random;
    GcMode mode;
    GcMode paused_from;
    uint8_t menu;
    uint8_t level;
    uint8_t start_level;
    uint8_t lives;
    uint8_t colors;
    uint8_t current;
    uint8_t next;
    uint8_t shots_live;
    uint8_t cooldown;
    uint8_t combo;
    uint8_t streak;
    uint8_t best_combo;
    bool exit_requested;
    bool save_dirty;
    bool sound_on;
    bool new_best;
    bool bg_artist;
    uint8_t bg_serial;
    int16_t shooter_x;
    int16_t shooter_y;
    int32_t angle;
    int32_t aim_q8;
    uint16_t wheel_quiet_ms;
    uint8_t guide;
    bool aim_fast;
    uint32_t score;
    uint32_t level_score;
    uint32_t best;
    uint8_t unlocked;
    uint16_t slow;
    uint16_t reverse;
    uint16_t aim;
    uint16_t timer;
    uint32_t clock;
    uint32_t step_rest;
    uint32_t total_discs;
    uint32_t popped;
    int32_t speed;
    int32_t rush;
    uint8_t danger;
    uint8_t danger_beat;
    GcLevel def;
    uint8_t track_count;
    GcTrack tracks[GC_MAX_PATHS];
    GcShot shots[GC_MAX_SHOTS];
    GcFx fx[GC_MAX_FX];
    GcTracked slots[GC_SLOTS];
    uint32_t dots[GC_MAX_DOTS];
    uint8_t dot_count;
    uint32_t drawn_dots[GC_MAX_DOTS];
    uint8_t drawn_dot_count;
    GcBox dirty[48];
    uint8_t dirty_count;
    bool full_dirty;
    GcVoice voices[GC_VOICES];
    GcStats stats;
} GcGame;

extern GcGame gc;
extern int16_t gc_points[GC_POINTS][2];
extern uint16_t gc_bg[GC_BG_BYTES / 2];

void gc_boot(const Font *small, const Font *big, uint32_t seed);
void gc_title(void);
bool gc_use_assets(GcReader reader);
void gc_load_save(const uint8_t *bytes, uint32_t length);
void gc_save(uint8_t bytes[GC_SAVE_BYTES]);
void gc_wheel(int32_t counts, uint32_t dt_ms);
int32_t gc_aim(void);
int32_t gc_aim_gain(int32_t counts, uint32_t dt_ms, uint32_t quiet_ms);
void gc_key(GcKey key);
void gc_tick(uint32_t dt_us);
void gc_step(void);
void gc_pause(void);
void gc_start_level(uint8_t level);
void gc_draw_bg(Canvas *canvas);
void gc_render(Color *pixels, GcBox box);
int gc_collect_dirty(void);
void gc_invalidate(void);

int32_t gc_sin(int32_t angle);
int32_t gc_cos(int32_t angle);
uint32_t gc_isqrt(uint32_t value);
bool gc_sample_path(const int16_t (*control)[2], int count, uint16_t first, uint16_t *samples,
                    int32_t *length);
void gc_path_point(const GcTrack *track, int32_t s, int32_t *x, int32_t *y);

bool gc_builtin_level(uint8_t index, GcLevel *level);
bool gc_asset_level(uint8_t index, GcLevel *level);
void gc_make_sprites(void);
bool gc_load_sprites(void);
void gc_make_background(void);
bool gc_load_background(uint8_t level);
void gc_bg_row(int y, int x_end, uint8_t *line);
const uint16_t *gc_bg_palette(void);
void gc_blit(Canvas *canvas, int id, int x, int y);
int gc_sprite_size(int id);

void gc_track_step(GcTrack *track, int32_t motor);
void gc_track_place(GcTrack *track);
int gc_track_insert(GcTrack *track, int at, int32_t s, uint8_t color);
int gc_track_check(GcTrack *track, int index, bool combo);
void gc_track_remove(GcTrack *track, int from, int count);
bool gc_touching(const GcTrack *track, int index);
void gc_dirty_add(GcBox box);
uint32_t gc_present_colors(void);

void gc_sfx(GcSound sound, int pitch);
int32_t gc_sound_sample(void);

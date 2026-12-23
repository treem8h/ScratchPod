#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "dash.h"
#include "dash_sprites.h"
#include "gs.h"

enum {
    DASH_LEVEL_COUNT = 4,
    DASH_BOSS_LEVEL = 3,
    FP = 256,
    HERO_R = 10,
    HERO_BOX = 2 * HERO_R + 1,
    NONE_Y = 0x7FFF,
    PIT_H = 0xFFFF,
    TILE = 16,
    HUD_H = 28,
    PF_Y = HUD_H,
    PF_W = GS_W,
    PF_H = 208,
    DECK_Y = PF_Y + PF_H,
    CELL_COLS = PF_W / TILE,
    CELL_ROWS = PF_H / TILE,
    MAX_OBJECTS = 320,
    MAX_PLATFORMS = 16,
    MAX_ENTITIES = 40,
    LOOP_PATH_R = 34,
    LOOP_RING_IN = LOOP_PATH_R + HERO_R + 1,
    LOOP_RING_OUT = LOOP_RING_IN + 5,
    FPS = 30,
    WHEEL_COUNTS_PER_TURN = 40,
    SPIN_GAIN_STRONG = 1920,
    SPIN_GAIN_NORMAL = 960,
    SPIN_WINDOW = 8
};

enum {
    OBJ_NOTE = 1,
    OBJ_SPRING = 2,
    OBJ_SPIKES = 3,
    OBJ_PLATFORM = 4,
    OBJ_CHECKPOINT = 5,
    OBJ_GOAL = 6,
    OBJ_LOOP = 7,
    OBJ_BUG = 8,
    OBJ_DRONE = 9,
    OBJ_BOSS = 10
};

enum {
    ENT_NONE = 0,
    ENT_BUG,
    ENT_DRONE,
    ENT_BOSS,
    ENT_SHOT,
    ENT_SPARK,
    ENT_POOF
};

enum {
    STYLE_WAVE = 0,
    STYLE_EQ = 1
};

enum {
    OS_DONE = 1,
    OS_CHANGED = 2,
    OS_ANIM_MASK = 0xF0
};

typedef enum DashMode {
    MODE_TITLE,
    MODE_SELECT,
    MODE_INTRO,
    MODE_PLAY,
    MODE_DYING,
    MODE_CLEAR,
    MODE_OVER,
    MODE_WIN
} DashMode;

typedef struct DashSprite {
    uint8_t w;
    uint8_t h;
    const GsColor *px;
} DashSprite;

typedef struct DashObjectDef {
    uint8_t kind;
    uint8_t param;
    uint16_t x;
    uint16_t y;
} DashObjectDef;

typedef struct DashLevel {
    const char *name;
    uint16_t columns;
    uint16_t object_count;
    uint16_t start_x;
    uint16_t start_y;
    const uint16_t *heights;
    const uint8_t *styles;
    const DashObjectDef *objects;
} DashLevel;

typedef struct DashControls {
    int32_t wheel;
    bool jump_down;
    bool jump_pressed;
    bool rev_down;
} DashControls;

typedef struct Hero {
    int32_t x;
    int32_t y;
    int32_t vx;
    int32_t vy;
    int32_t gsp;
    int32_t spin;
    int32_t slope;
    int32_t cosv;
    int32_t sinv;
    int32_t theta;
    int32_t rot;
    int16_t loop;
    int8_t facing;
    int8_t hp;
    uint8_t invuln;
    uint8_t charge;
    uint8_t attack;
    uint8_t stuck;
    int8_t recent[8];
    bool ground;
    bool jumping;
    bool charging;
    bool dead;
} Hero;

typedef struct Entity {
    int32_t x;
    int32_t y;
    int32_t vx;
    int32_t vy;
    int32_t x0;
    int32_t y0;
    int16_t timer;
    int16_t drawn_x;
    int16_t drawn_y;
    uint8_t drawn_w;
    uint8_t drawn_h;
    uint8_t kind;
    uint8_t state;
    uint8_t param;
    uint8_t hp;
    uint8_t flash;
    int8_t dir;
    bool drawn;
} Entity;

typedef struct Platform {
    int32_t x0;
    int32_t x1;
    int32_t top;
} Platform;

typedef struct DashSave {
    uint32_t magic;
    uint32_t best[DASH_LEVEL_COUNT];
    uint32_t best_total;
    uint16_t cleared;
    uint16_t version;
    uint32_t spare;
} DashSave;

typedef struct DashWorld {
    const DashLevel *level;
    int level_index;
    int32_t width;
    int32_t bottom;
    Hero hero;
    int32_t cam_x;
    int32_t cam_y;
    int32_t old_cam_x;
    int32_t old_cam_y;
    int32_t look;
    int32_t respawn_x;
    int32_t respawn_y;
    int32_t ground_max;
    uint32_t frames;
    uint32_t notes;
    uint32_t level_notes;
    int lives;
    int platform_count;
    int obj_lo;
    int obj_hi;
    bool cleared;
    bool died;
    bool notes_anim;
    bool boss_beaten;
    uint8_t obj_state[MAX_OBJECTS];
    Platform platforms[MAX_PLATFORMS];
    Entity entities[MAX_ENTITIES];
    int16_t hero_drawn_x;
    int16_t hero_drawn_y;
    bool hero_drawn;
    uint8_t boss_hp;
    uint32_t pixels;
} DashWorld;

extern DashWorld dash_world;
extern int32_t dash_spin_gain;

int32_t dash_run_target(int32_t spin);
extern const DashLevel DASH_LEVELS[DASH_LEVEL_COUNT];
extern const DashSprite DASH_SPRITES[DASH_SPRITE_COUNT];

int32_t dash_sin(int32_t angle);
int32_t dash_cos(int32_t angle);
int32_t dash_isqrt(int32_t value);

void world_load(int level, bool keep_progress);
void world_load_custom(const DashLevel *source, int level, bool keep_progress);
void world_respawn(void);
int32_t world_floor(int32_t wx);
int world_style(int32_t wx);
int32_t world_rest(int32_t wx, int32_t y_now);
void world_step(const DashControls *controls);
void world_camera(bool snap);
void hero_hurt(void);

void draw_init(void);
void draw_mark_all(void);
void draw_playfield(void);
void draw_hero_box(GsColor *buffer, int bx, int by, int bw, int bh, int hx, int hy);

void dash_sound(int effect);

enum {
    SND_JUMP,
    SND_NOTE,
    SND_SPRING,
    SND_HURT,
    SND_POP,
    SND_REV,
    SND_DASH,
    SND_LIFE,
    SND_CHECK,
    SND_CLEAR,
    SND_BOSS_HIT,
    SND_SCRATCH,
    SND_DIE
};

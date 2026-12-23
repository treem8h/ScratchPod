#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gs.h"

enum {
    GOLF_HOLES = 9,
    GOLF_TILE = 16,
    GOLF_MAX_W = 32,
    GOLF_MAX_H = 48,
    GOLF_MAX_OBJECTS = 8,
    GOLF_FIX = 1024,
    GOLF_SUBSTEPS = 4,
    GOLF_BALL_R = 3,
    GOLF_CUP_R = 5,
    GOLF_MAX_STROKES = 10,
    GOLF_POWER_MAX = 1000,
    GOLF_SPEED_MIN = 200,
    GOLF_SPEED_MAX = 2560,
    GOLF_HUD_H = 17,
    GOLF_VIEW_W = GS_W,
    GOLF_VIEW_H = GS_H - GOLF_HUD_H,
    GOLF_SAVE_MAGIC = 0x464C4F47,
    GOLF_SAVE_VERSION = 1
};

typedef enum GolfKind {
    KIND_OUT,
    KIND_WALL,
    KIND_FELT,
    KIND_SAND,
    KIND_WATER,
    KIND_RAMP_N,
    KIND_RAMP_E,
    KIND_RAMP_S,
    KIND_RAMP_W
} GolfKind;

typedef enum GolfObjectType {
    OBJ_BUMPER,
    OBJ_TONEARM,
    OBJ_PLATTER,
    OBJ_FADER
} GolfObjectType;

typedef struct GolfObject {
    uint8_t type;
    int16_t x;
    int16_t y;
    int16_t a;
    int16_t b;
    int16_t c;
    int16_t speed;
} GolfObject;

typedef struct GolfHole {
    const char *name;
    uint8_t par;
    uint8_t w;
    uint8_t h;
    uint8_t objects;
    const char *grid;
    const GolfObject *object;
} GolfHole;

typedef enum GolfEvent {
    EVENT_NONE,
    EVENT_WALL,
    EVENT_BUMPER,
    EVENT_HIT,
    EVENT_STOPPED,
    EVENT_WATER,
    EVENT_HOLED
} GolfEvent;

typedef struct GolfBall {
    int32_t x;
    int32_t y;
    int32_t vx;
    int32_t vy;
    uint32_t tick;
    uint16_t slow;
    uint16_t steps;
    bool moving;
    uint8_t touched;
} GolfBall;

typedef struct GolfCourse {
    const GolfHole *hole;
    int w;
    int h;
    int tee_x;
    int tee_y;
    int cup_x;
    int cup_y;
    uint16_t cell[GOLF_MAX_W * GOLF_MAX_H];
} GolfCourse;

typedef struct GolfArm {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    uint16_t angle;
} GolfArm;

typedef struct GolfSave {
    uint32_t magic;
    uint16_t version;
    uint16_t best_total;
    uint8_t best_hole[GOLF_HOLES];
    uint8_t round_hole;
    uint8_t round_strokes[GOLF_HOLES];
    uint8_t rounds;
    uint8_t pad[8];
} GolfSave;

extern const GolfHole golf_holes[GOLF_HOLES];
const char *golf_hole_name(int hole);
extern GolfCourse golf_course;

int32_t golf_sin(uint32_t angle);
int32_t golf_cos(uint32_t angle);
uint32_t golf_isqrt(uint32_t value);
void golf_load_course(GolfCourse *course, const GolfHole *hole);
GolfKind golf_kind_at(const GolfCourse *course, int tx, int ty);
bool golf_solid(const GolfCourse *course, int tx, int ty);
void golf_ball_place(GolfBall *ball, int px, int py, uint32_t tick);
void golf_ball_putt(GolfBall *ball, uint16_t angle, int power);
int32_t golf_speed(const GolfBall *ball);
GolfEvent golf_step(const GolfCourse *course, GolfBall *ball);
void golf_fader_at(const GolfObject *object, uint32_t tick, int32_t *x, int32_t *y);
void golf_arm_at(const GolfObject *object, uint32_t tick, GolfArm *arm);
uint16_t golf_platter_angle(const GolfObject *object, uint32_t tick);
int golf_power_at(int frames);
const char *golf_score_word(int strokes, int par);

typedef enum GolfMode {
    MODE_TITLE,
    MODE_INTRO,
    MODE_AIM,
    MODE_CHARGE,
    MODE_ROLL,
    MODE_SPLASH,
    MODE_SINK,
    MODE_PEEK,
    MODE_CARD,
    MODE_FINAL
} GolfMode;

typedef struct GolfRect {
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
} GolfRect;

enum {
    ITEM_BALL,
    ITEM_AIM,
    ITEM_METER,
    ITEM_POPUP,
    ITEM_OBJECT,
    ITEM_COUNT = ITEM_OBJECT + GOLF_MAX_OBJECTS,
    GOLF_DIRTY_MAX = 12
};

typedef struct GolfView {
    int32_t ox;
    int32_t oy;
    int32_t sc;
} GolfView;

typedef struct GolfState {
    GolfMode mode;
    GolfMode back;
    int hole;
    uint8_t strokes[GOLF_HOLES];
    int shots;
    GolfBall ball;
    int32_t safe_x;
    int32_t safe_y;
    uint16_t aim;
    uint8_t spin;
    int charge;
    int power;
    int timer;
    int cam_x;
    int cam_y;
    int pan_x;
    int pan_y;
    bool overview;
    bool full;
    bool hud;
    bool view_valid;
    GolfView view;
    GolfView drawn_view;
    const char *popup;
    const char *popup2;
    GsColor popup_color;
    int popup_timer;
    int sink;
    int menu;
    bool new_best;
    uint8_t flash[GOLF_MAX_OBJECTS];
    GolfRect drawn[ITEM_COUNT];
    uint32_t key[ITEM_COUNT];
    GolfRect dirty[GOLF_DIRTY_MAX];
    int dirty_count;
    int16_t colmap[GS_W];
    GolfSave save;
    bool save_dirty;
    uint32_t pixels_drawn;
} GolfState;

extern GolfState golf;

void golf_begin_hole(int hole);
void golf_render_full(void);
void golf_render_dirty(void);
void golf_view_update(void);
void golf_draw_hud(void);
void golf_draw_card(void);
void golf_draw_title(void);
void golf_draw_title_spin(void);
int golf_total(int holes);
int golf_par_total(int holes);

#include <stddef.h>

#include "golf.h"
#include "golf_internal.h"

enum {
    AIM_STEP = 128,
    DEAD_X = 64,
    DEAD_Y = 88,
    INTRO_FRAMES = 50,
    SPLASH_FRAMES = 36,
    SINK_FRAMES = 54,
    FLASH_FRAMES = 6
};

GolfState golf;
static char intro_line[24];
static bool down_held;

static int imin(int a, int b)
{
    return a < b ? a : b;
}

static int imax(int a, int b)
{
    return a > b ? a : b;
}

static void load_save(void)
{
    GolfSave save;
    golf.save = (GolfSave){.magic = GOLF_SAVE_MAGIC, .version = GOLF_SAVE_VERSION};
    if (gs_read("save.bin", 0, &save, sizeof save) && save.magic == GOLF_SAVE_MAGIC &&
        save.version == GOLF_SAVE_VERSION) {
        golf.save = save;
        if (golf.save.round_hole > GOLF_HOLES) {
            golf.save.round_hole = 0;
        }
    }
}

static void write_save(void)
{
    if (golf.save_dirty && gs_write("save.bin", &golf.save, sizeof golf.save)) {
        golf.save_dirty = false;
    }
}

static int camera_target(int ball, int cam, int view, int world, int dead)
{
    if (world <= view) {
        return (world - view) / 2;
    }
    if (ball < cam + dead) {
        cam = ball - dead;
    } else if (ball > cam + view - dead) {
        cam = ball - view + dead;
    }
    return imax(0, imin(cam, world - view));
}

static int camera_center(int ball, int view, int world)
{
    if (world <= view) {
        return (world - view) / 2;
    }
    return imax(0, imin(ball - view / 2, world - view));
}

static int ease(int from, int to, int divisor)
{
    int step = (to - from) / divisor;
    if (step == 0 && to != from) {
        step = to > from ? 1 : -1;
    }
    return from + step;
}

static void follow_camera(bool settle)
{
    int bx = golf.ball.x / GOLF_FIX;
    int by = golf.ball.y / GOLF_FIX;
    int ww = golf_course.w * GOLF_TILE;
    int wh = golf_course.h * GOLF_TILE;
    int tx;
    int ty;
    if (settle) {
        tx = camera_center(bx, GOLF_VIEW_W, ww);
        ty = camera_center(by, GOLF_VIEW_H, wh);
    } else {
        tx = camera_target(bx, golf.cam_x, GOLF_VIEW_W, ww, DEAD_X);
        ty = camera_target(by, golf.cam_y, GOLF_VIEW_H, wh, DEAD_Y);
    }
    golf.cam_x = ease(golf.cam_x, tx, settle ? 6 : 3);
    golf.cam_y = ease(golf.cam_y, ty, settle ? 6 : 3);
}

static void set_popup(const char *text, const char *line2, GsColor color)
{
    golf.popup = text;
    golf.popup2 = line2;
    golf.popup_color = color;
}

static void set_mode(GolfMode mode)
{
    golf.mode = mode;
    golf.timer = 0;
}

void golf_begin_hole(int hole)
{
    golf.hole = hole;
    golf.shots = 0;
    golf.strokes[hole] = 0;
    golf_load_course(&golf_course, &golf_holes[hole]);
    golf_ball_place(&golf.ball, golf_course.tee_x, golf_course.tee_y, 0);
    golf.safe_x = golf.ball.x;
    golf.safe_y = golf.ball.y;
    int dx = golf_course.cup_x - golf_course.tee_x;
    int dy = golf_course.cup_y - golf_course.tee_y;
    golf.aim = (uint16_t)(dy <= 0 && (dx < 0 ? -dx : dx) <= -dy ? 0
                          : dx > 0                              ? 16384
                          : dx < 0                              ? 49152
                                                                : 32768);
    golf.power = 0;
    golf.charge = 0;
    golf.sink = 0;
    golf.overview = false;
    for (int i = 0; i < GOLF_MAX_OBJECTS; i++) {
        golf.flash[i] = 0;
    }
    int ww = golf_course.w * GOLF_TILE;
    int wh = golf_course.h * GOLF_TILE;
    golf.cam_x = camera_center(golf_course.cup_x, GOLF_VIEW_W, ww);
    golf.cam_y = camera_center(golf_course.cup_y, GOLF_VIEW_H, wh);
    golf.pan_x = camera_center(golf_course.tee_x, GOLF_VIEW_W, ww);
    golf.pan_y = camera_center(golf_course.tee_y, GOLF_VIEW_H, wh);
    char *p = intro_line;
    const char *head = gs_tr("Hole ", "Buca ");
    while (*head != '\0') {
        *p++ = *head++;
    }
    *p++ = (char)('1' + hole);
    head = " - Par ";
    while (*head != '\0') {
        *p++ = *head++;
    }
    *p++ = (char)('0' + golf_holes[hole].par);
    *p = '\0';
    set_popup(golf_hole_name(hole), intro_line, GS_RGB(255, 168, 40));
    set_mode(MODE_INTRO);
    golf.hud = true;
    golf.full = true;
    golf.view_valid = false;
    gs_redraw();
}

static void start_round(int from_hole)
{
    golf.new_best = false;
    if (from_hole == 0) {
        for (int i = 0; i < GOLF_HOLES; i++) {
            golf.strokes[i] = 0;
        }
    }
    golf.save.round_hole = (uint8_t)(from_hole + 1);
    golf.save_dirty = true;
    golf_begin_hole(from_hole);
}

static void start(void)
{
    golf = (GolfState){.mode = MODE_TITLE};
    load_save();
    if (golf.save.round_hole != 0) {
        golf.menu = 1;
    }
}

static void finish_hole(void)
{
    int hole = golf.hole;
    int strokes = imin(golf.shots, GOLF_MAX_STROKES);
    golf.strokes[hole] = (uint8_t)strokes;
    if (golf.save.best_hole[hole] == 0 || strokes < golf.save.best_hole[hole]) {
        golf.save.best_hole[hole] = (uint8_t)strokes;
    }
    for (int i = 0; i <= hole; i++) {
        golf.save.round_strokes[i] = golf.strokes[i];
    }
    if (hole + 1 == GOLF_HOLES) {
        int total = golf_total(GOLF_HOLES);
        golf.new_best = golf.save.best_total == 0 || total < golf.save.best_total;
        if (golf.new_best) {
            golf.save.best_total = (uint16_t)total;
        }
        golf.save.round_hole = 0;
        golf.save.rounds = (uint8_t)imin(golf.save.rounds + 1, 255);
        set_mode(MODE_FINAL);
        gs_blip(523, 120, GS_WAVE_TRIANGLE, 0, 70);
        gs_blip(784, 240, GS_WAVE_TRIANGLE, 20, 70);
    } else {
        golf.save.round_hole = (uint8_t)(hole + 2);
        set_mode(MODE_CARD);
    }
    golf.save_dirty = true;
    write_save();
    golf.popup = NULL;
    gs_redraw();
}

static void sound_event(GolfEvent event, int32_t speed)
{
    switch (event) {
    case EVENT_WALL:
        gs_blip((uint16_t)(220 + speed / 12), 30, GS_WAVE_SQUARE, -20,
                (uint8_t)imin(20 + speed / 40, 70));
        break;
    case EVENT_BUMPER:
        gs_blip(880, 70, GS_WAVE_TRIANGLE, 60, 75);
        break;
    case EVENT_HIT:
        gs_blip(330, 40, GS_WAVE_NOISE, 0, 50);
        break;
    default:
        break;
    }
}

static void flash_bumpers(void)
{
    const GolfHole *hole = golf_course.hole;
    for (int i = 0; i < hole->objects; i++) {
        if (golf.flash[i] > 0) {
            golf.flash[i]--;
        }
        const GolfObject *o = &hole->object[i];
        if (o->type != OBJ_BUMPER) {
            continue;
        }
        int32_t dx = golf.ball.x / GOLF_FIX - o->x;
        int32_t dy = golf.ball.y / GOLF_FIX - o->y;
        int32_t reach = o->a + GOLF_BALL_R + 1;
        if (dx * dx + dy * dy <= reach * reach && golf.ball.moving) {
            golf.flash[i] = FLASH_FRAMES;
        }
    }
}

static GolfEvent simulate(void)
{
    GolfEvent result = EVENT_NONE;
    for (int i = 0; i < GOLF_SUBSTEPS; i++) {
        GolfEvent event = golf_step(&golf_course, &golf.ball);
        if (event == EVENT_WALL || event == EVENT_BUMPER || event == EVENT_HIT) {
            if (result == EVENT_NONE) {
                sound_event(event, golf_speed(&golf.ball));
            }
            if (result < event) {
                result = event;
            }
        }
        if (event == EVENT_STOPPED || event == EVENT_WATER || event == EVENT_HOLED) {
            return event;
        }
    }
    flash_bumpers();
    return golf.ball.moving ? EVENT_NONE : result;
}

static void putt(void)
{
    golf.safe_x = golf.ball.x;
    golf.safe_y = golf.ball.y;
    golf.shots++;
    golf.hud = true;
    golf_ball_putt(&golf.ball, golf.aim, golf.power);
    gs_blip(140, 40, GS_WAVE_NOISE, 0, 60);
    gs_blip((uint16_t)(300 + golf.power / 3), 70, GS_WAVE_TRIANGLE, 40, 60);
    set_mode(MODE_ROLL);
}

static void handle_rest(void)
{
    if (golf.shots >= GOLF_MAX_STROKES) {
        set_popup(gs_tr("Picked up", "Raccolta"),
                  gs_tr("Ten shots is the limit", "Massimo dieci colpi"), GS_RGB(255, 90, 80));
        golf.sink = 8;
        set_mode(MODE_SINK);
        return;
    }
    set_mode(MODE_AIM);
}

static void play_physics(void)
{
    GolfEvent event = simulate();
    if (event == EVENT_WATER) {
        golf.shots++;
        golf.hud = true;
        set_popup("Splash!",
                  gs_tr("+1 shot, back to your last spot", "+1 colpo, torni al punto di prima"),
                  GS_RGB(90, 170, 255));
        set_mode(MODE_SPLASH);
        gs_blip(200, 260, GS_WAVE_NOISE, -40, 70);
        return;
    }
    if (event == EVENT_HOLED) {
        golf.sink = 0;
        set_mode(MODE_SINK);
        int shots = golf.shots;
        int par = golf_holes[golf.hole].par;
        set_popup(golf_score_word(shots, par), NULL,
                  shots <= par ? GS_RGB(90, 230, 120) : GS_RGB(255, 168, 40));
        gs_blip(660, 60, GS_WAVE_TRIANGLE, 0, 70);
        gs_blip(990, 160, GS_WAVE_TRIANGLE, 30, 70);
        return;
    }
    if (golf.mode == MODE_ROLL && event == EVENT_STOPPED) {
        handle_rest();
        return;
    }
    if ((golf.mode == MODE_AIM || golf.mode == MODE_CHARGE) && golf.ball.moving) {
        golf.power = 0;
        golf.charge = 0;
        set_mode(MODE_ROLL);
    }
}

static void aim_wheel(int32_t wheel)
{
    int detents = wheel < 0 ? -wheel : wheel;
    golf.spin = (uint8_t)imin(golf.spin * 3 / 4 + detents * 4, 255);
    if (wheel == 0) {
        return;
    }
    int mult = golf.spin > 24 ? 6 : golf.spin > 12 ? 3 : 1;
    golf.aim = (uint16_t)(golf.aim + (uint16_t)(wheel * AIM_STEP * mult));
}

static void common_keys(const GsInput *input)
{
    if ((input->pressed & GS_BTN_UP) != 0) {
        golf.overview = !golf.overview;
        gs_blip(golf.overview ? 700 : 500, 30, GS_WAVE_SQUARE, 0, 30);
    }
    if ((input->pressed & GS_BTN_DOWN) != 0) {
        down_held = golf.mode != MODE_AIM;
    }
    if ((input->held & GS_BTN_DOWN) != 0) {
        down_held = true;
        gs_sound_enable(!gs_sound_enabled());
    }
    if ((input->released & GS_BTN_DOWN) != 0 && !down_held && golf.mode == MODE_AIM) {
        set_mode(MODE_PEEK);
        gs_redraw();
    }
}

static void play_frame(const GsInput *input)
{
    golf.timer++;
    switch (golf.mode) {
    case MODE_INTRO:
        play_physics();
        golf.cam_x = golf.timer < 14 ? golf.cam_x : ease(golf.cam_x, golf.pan_x, 5);
        golf.cam_y = golf.timer < 14 ? golf.cam_y : ease(golf.cam_y, golf.pan_y, 5);
        if (golf.timer >= INTRO_FRAMES || (input->pressed & GS_BTN_OK) != 0) {
            golf.cam_x = golf.pan_x;
            golf.cam_y = golf.pan_y;
            golf.popup = NULL;
            set_mode(MODE_AIM);
        }
        break;
    case MODE_AIM:
        aim_wheel(input->wheel);
        common_keys(input);
        if (golf.mode != MODE_AIM) {
            return;
        }
        if ((input->pressed & GS_BTN_OK) != 0) {
            golf.charge = 0;
            golf.power = 0;
            set_mode(MODE_CHARGE);
            if ((input->released & GS_BTN_OK) != 0) {
                set_mode(MODE_AIM);
            }
        }
        play_physics();
        follow_camera(true);
        break;
    case MODE_CHARGE:
        common_keys(input);
        golf.charge++;
        golf.power = golf_power_at(golf.charge);
        if ((input->released & GS_BTN_OK) != 0 || (input->down & GS_BTN_OK) == 0) {
            if (golf.charge >= 2) {
                putt();
            } else {
                golf.power = 0;
                set_mode(MODE_AIM);
            }
        } else if ((input->pressed & GS_BTN_DOWN) != 0) {
            golf.power = 0;
            set_mode(MODE_AIM);
        } else if (golf.charge % 9 == 0) {
            gs_blip((uint16_t)(220 + golf.power / 2), 20, GS_WAVE_SQUARE, 0, 20);
        }
        play_physics();
        follow_camera(false);
        break;
    case MODE_ROLL:
        common_keys(input);
        play_physics();
        follow_camera(false);
        break;
    case MODE_SPLASH:
        simulate();
        if (golf.timer >= SPLASH_FRAMES || (golf.timer > 8 && (input->pressed & GS_BTN_OK) != 0)) {
            golf.ball.x = golf.safe_x;
            golf.ball.y = golf.safe_y;
            golf.ball.vx = 0;
            golf.ball.vy = 0;
            golf.ball.moving = false;
            golf.popup = NULL;
            handle_rest();
        }
        break;
    case MODE_SINK:
        simulate();
        golf.sink++;
        if (golf.timer >= SINK_FRAMES || (golf.timer > 10 && (input->pressed & GS_BTN_OK) != 0)) {
            finish_hole();
            return;
        }
        break;
    default:
        break;
    }
    golf_render_dirty();
    if (golf.hud) {
        golf_draw_hud();
    }
}

static void title_frame(const GsInput *input)
{
    int options = golf.save.round_hole != 0 ? 2 : 1;
    if (input->wheel != 0 && options > 1) {
        golf.menu = (golf.menu + (input->wheel > 0 ? 1 : options - 1)) % options;
        gs_blip(990, 20, GS_WAVE_SQUARE, 0, 30);
        gs_redraw();
        return;
    }
    if ((input->held & GS_BTN_DOWN) != 0) {
        gs_sound_enable(!gs_sound_enabled());
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        gs_blip(660, 80, GS_WAVE_TRIANGLE, 40, 70);
        if (golf.menu == 1 && options > 1) {
            int from = golf.save.round_hole - 1;
            for (int i = 0; i < GOLF_HOLES; i++) {
                golf.strokes[i] = i < from ? golf.save.round_strokes[i] : 0;
            }
            start_round(from);
        } else {
            start_round(0);
        }
        return;
    }
    if ((gs_frame() & 1u) == 0) {
        golf_draw_title_spin();
    }
}

static void frame(const GsInput *input)
{
    switch (golf.mode) {
    case MODE_TITLE:
        title_frame(input);
        break;
    case MODE_PEEK:
        golf.timer++;
        if (golf.timer > 1 && (input->pressed != 0 || input->wheel != 0)) {
            set_mode(MODE_AIM);
            golf.hud = true;
            golf.view_valid = false;
            gs_redraw();
        }
        break;
    case MODE_CARD:
        if ((input->pressed & GS_BTN_OK) != 0) {
            golf_begin_hole(golf.hole + 1);
        }
        break;
    case MODE_FINAL:
        if ((input->pressed & GS_BTN_OK) != 0) {
            set_mode(MODE_TITLE);
            golf.menu = 0;
            gs_redraw();
        }
        break;
    default:
        play_frame(input);
        break;
    }
}

static void redraw(void)
{
    switch (golf.mode) {
    case MODE_TITLE:
        golf_draw_title();
        break;
    case MODE_PEEK:
    case MODE_CARD:
    case MODE_FINAL:
        golf_draw_card();
        break;
    default:
        golf.view_valid = false;
        golf_render_full();
        golf_draw_hud();
        break;
    }
}

static void leave(void)
{
    write_save();
}

const GsGame golf_game = {.fps = 30,
                          .background = GS_RGB(14, 14, 20),
                          .start = start,
                          .frame = frame,
                          .redraw = redraw,
                          .leave = leave};

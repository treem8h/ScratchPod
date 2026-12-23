#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "golf.h"
#include "golf_internal.h"
#include "gs_host.h"

static char card[256];
static const char *preview_dir;

static GolfCourse test_course;
static char open_grid[GOLF_MAX_W * GOLF_MAX_H + 1];
static GolfObject test_objects[GOLF_MAX_OBJECTS];
static GolfHole test_hole;

static void open_game(void)
{
    gs_host_open(&golf_game, "golf", card);
    gs_host_frames(4);
}

static void save_path(char *path, size_t size)
{
    snprintf(path, size, "%s/.echo/games/golf/save.bin", card);
}

static void make_course(int w, int h, const char *fill, int objects)
{
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            bool edge = x == 0 || y == 0 || x == w - 1 || y == h - 1;
            open_grid[y * w + x] = edge ? ' ' : fill[0];
        }
    }
    open_grid[(h - 3) * w + w / 2] = 'T';
    open_grid[2 * w + 2] = 'H';
    open_grid[w * h] = '\0';
    test_hole =
        (GolfHole){"Test", 3, (uint8_t)w, (uint8_t)h, (uint8_t)objects, open_grid, test_objects};
    golf_load_course(&test_course, &test_hole);
}

static void set_tile(int tx, int ty, char c)
{
    open_grid[ty * test_hole.w + tx] = c;
    golf_load_course(&test_course, &test_hole);
}

static GolfEvent roll(GolfBall *ball, int limit, int *steps)
{
    for (int i = 0; i < limit; i++) {
        GolfEvent event = golf_step(&test_course, ball);
        if (event == EVENT_STOPPED || event == EVENT_WATER || event == EVENT_HOLED) {
            if (steps != NULL) {
                *steps = i + 1;
            }
            return event;
        }
    }
    return EVENT_NONE;
}

static void trig_and_sqrt_are_accurate(void)
{
    CHECK_EQUAL(0, golf_sin(0));
    CHECK_EQUAL(16384, golf_sin(16384));
    CHECK_EQUAL(0, golf_sin(32768));
    CHECK_EQUAL(-16384, golf_sin(49152));
    CHECK_EQUAL(16384, golf_cos(0));
    CHECK(abs(golf_sin(8192) - 11585) <= 2);
    CHECK(abs(golf_cos(65536u - 8192u) - 11585) <= 2);
    CHECK_EQUAL(0, golf_isqrt(0));
    CHECK_EQUAL(1000, golf_isqrt(1000000));
    CHECK_EQUAL(65535, golf_isqrt(0xFFFFFFFFu));
    for (uint32_t a = 0; a < 65536u; a += 97u) {
        int32_t s = golf_sin(a);
        int32_t c = golf_cos(a);
        int32_t len = s * s + c * c;
        CHECK(len > 16300 * 16300 && len < 16470 * 16470);
    }
}

static void every_hole_is_well_formed(void)
{
    int par = 0;
    for (int i = 0; i < GOLF_HOLES; i++) {
        const GolfHole *hole = &golf_holes[i];
        CHECK_EQUAL(hole->w * hole->h, (int)strlen(hole->grid));
        CHECK(hole->w <= GOLF_MAX_W && hole->h <= GOLF_MAX_H);
        CHECK(hole->objects <= GOLF_MAX_OBJECTS);
        CHECK(hole->par >= 2 && hole->par <= 5);
        int tees = 0;
        int cups = 0;
        for (int j = 0; j < hole->w * hole->h; j++) {
            tees += hole->grid[j] == 'T';
            cups += hole->grid[j] == 'H';
            bool edge = j % hole->w == 0 || j % hole->w == hole->w - 1 || j < hole->w ||
                        j >= hole->w * (hole->h - 1);
            if (edge) {
                CHECK(hole->grid[j] == ' ' || hole->grid[j] == '#');
            }
        }
        CHECK_EQUAL(1, tees);
        CHECK_EQUAL(1, cups);
        golf_load_course(&test_course, hole);
        CHECK(!golf_solid(&test_course, test_course.tee_x / 16, test_course.tee_y / 16));
        CHECK(!golf_solid(&test_course, test_course.cup_x / 16, test_course.cup_y / 16));
        for (int j = 0; j < hole->objects; j++) {
            const GolfObject *o = &hole->object[j];
            CHECK(o->x > 0 && o->x < hole->w * 16 && o->y > 0 && o->y < hole->h * 16);
            int dx = o->x - test_course.tee_x;
            int dy = o->y - test_course.tee_y;
            CHECK(dx * dx + dy * dy > (o->a + 10) * (o->a + 10) || o->type == OBJ_FADER);
        }
        par += hole->par;
    }
    CHECK_EQUAL(30, par);
}

static int32_t putt_distance(char fill, int power)
{
    make_course(GOLF_MAX_W, GOLF_MAX_H, &fill, 0);
    GolfBall ball;
    golf_ball_place(&ball, 256, 700, 0);
    golf_ball_putt(&ball, 0, power);
    int steps = 0;
    CHECK_EQUAL(EVENT_STOPPED, roll(&ball, 20000, &steps));
    CHECK(steps > 0);
    CHECK_EQUAL(256 * GOLF_FIX, ball.x);
    return (700 * GOLF_FIX - ball.y) / GOLF_FIX;
}

static void friction_stops_the_ball_and_sand_slows_it(void)
{
    int32_t full = putt_distance('.', GOLF_POWER_MAX);
    int32_t half = putt_distance('.', GOLF_POWER_MAX / 2);
    int32_t soft = putt_distance('.', 0);
    int32_t sand = putt_distance('s', GOLF_POWER_MAX);
    printf("    felt full %d px, half %d px, soft %d px, sand full %d px\n", full, half, soft,
           sand);
    CHECK(full > 330 && full < 640);
    CHECK(half > full / 4 && half < full * 3 / 4);
    CHECK(soft > 4 && soft < 40);
    CHECK(sand < full / 3);
}

static void walls_reflect_and_never_let_the_ball_through(void)
{
    make_course(12, 12, ".", 0);
    GolfBall ball;
    golf_ball_place(&ball, 96, 96, 0);
    golf_ball_putt(&ball, 16384, GOLF_POWER_MAX);
    int32_t before = golf_speed(&ball);
    bool bounced = false;
    for (int i = 0; i < 400 && !bounced; i++) {
        golf_step(&test_course, &ball);
        bounced = ball.vx < 0;
    }
    CHECK(bounced);
    CHECK(golf_speed(&ball) < before);
    CHECK(ball.x <= (11 * 16 - GOLF_BALL_R) * GOLF_FIX);
    srand(7);
    for (int h = 0; h < GOLF_HOLES; h++) {
        golf_load_course(&test_course, &golf_holes[h]);
        for (int shot = 0; shot < 24; shot++) {
            golf_ball_place(&ball, test_course.tee_x, test_course.tee_y, (uint32_t)rand() % 5000u);
            golf_ball_putt(&ball, (uint16_t)(rand() & 0xFFFF), 400 + rand() % 601);
            for (int i = 0; i < 4000; i++) {
                GolfEvent event = golf_step(&test_course, &ball);
                int tx = ball.x / (16 * GOLF_FIX);
                int ty = ball.y / (16 * GOLF_FIX);
                if (golf_solid(&test_course, tx, ty)) {
                    printf("    hole %d shot %d escaped at %d,%d\n", h + 1, shot, ball.x / GOLF_FIX,
                           ball.y / GOLF_FIX);
                }
                CHECK(!golf_solid(&test_course, tx, ty));
                if (event == EVENT_STOPPED || event == EVENT_WATER || event == EVENT_HOLED) {
                    break;
                }
            }
        }
    }
}

static void corners_and_bumpers_bounce(void)
{
    make_course(12, 12, ".", 1);
    test_objects[0] = (GolfObject){OBJ_BUMPER, 96, 64, 7, 0, 0, 0};
    golf_load_course(&test_course, &test_hole);
    GolfBall ball;
    golf_ball_place(&ball, 96, 140, 0);
    golf_ball_putt(&ball, 0, 300);
    bool hit = false;
    for (int i = 0; i < 300 && !hit; i++) {
        hit = golf_step(&test_course, &ball) == EVENT_BUMPER;
    }
    CHECK(hit);
    CHECK(ball.vy > 0);
    CHECK(golf_speed(&ball) >= 800);
    make_course(12, 12, ".", 0);
    set_tile(6, 6, '#');
    golf_ball_place(&ball, 80, 80, 0);
    golf_ball_putt(&ball, 8192 + 16384, GOLF_POWER_MAX);
    for (int i = 0; i < 60; i++) {
        golf_step(&test_course, &ball);
        CHECK(!golf_solid(&test_course, ball.x / (16 * GOLF_FIX), ball.y / (16 * GOLF_FIX)));
    }
}

static void water_and_cup_end_the_shot(void)
{
    make_course(12, 16, ".", 0);
    set_tile(5, 4, 'w');
    GolfBall ball;
    golf_ball_place(&ball, 88, 200, 0);
    golf_ball_putt(&ball, 0, 600);
    CHECK_EQUAL(EVENT_WATER, roll(&ball, 5000, NULL));
    make_course(12, 16, ".", 0);
    golf_ball_place(&ball, 40, 120, 0);
    golf_ball_putt(&ball, 0, 300);
    CHECK_EQUAL(EVENT_HOLED, roll(&ball, 5000, NULL));
    CHECK_EQUAL(40 * GOLF_FIX, ball.x);
    golf_ball_place(&ball, 40, 120, 0);
    golf_ball_putt(&ball, 0, GOLF_POWER_MAX);
    GolfEvent event = roll(&ball, 5000, NULL);
    CHECK(event != EVENT_HOLED);
}

static void ramps_push_and_platters_curve(void)
{
    make_course(12, 16, ".", 0);
    for (int y = 3; y < 13; y++) {
        for (int x = 1; x < 11; x++) {
            set_tile(x, y, '>');
        }
    }
    GolfBall ball;
    golf_ball_place(&ball, 40, 200, 0);
    golf_ball_putt(&ball, 0, 300);
    for (int i = 0; i < 40; i++) {
        golf_step(&test_course, &ball);
    }
    CHECK(ball.vx > 200);
    make_course(16, 24, ".", 1);
    test_objects[0] = (GolfObject){OBJ_PLATTER, 128, 192, 60, 0, 0, 200};
    golf_load_course(&test_course, &test_hole);
    golf_ball_place(&ball, 128, 340, 0);
    golf_ball_putt(&ball, 0, 700);
    for (int i = 0; i < 400 && ball.y > 120 * GOLF_FIX; i++) {
        golf_step(&test_course, &ball);
    }
    printf("    platter moved a straight putt %d px sideways\n", ball.x / GOLF_FIX - 128);
    CHECK(abs(ball.x / GOLF_FIX - 128) > 6);
    test_objects[0].speed = -200;
    golf_ball_place(&ball, 128, 340, 0);
    golf_ball_putt(&ball, 0, 700);
    int32_t mirror = 0;
    for (int i = 0; i < 400 && ball.y > 120 * GOLF_FIX; i++) {
        golf_step(&test_course, &ball);
        mirror = ball.x / GOLF_FIX - 128;
    }
    CHECK(mirror < -6 || mirror > 6);
    golf_ball_place(&ball, 140, 192, 0);
    test_objects[0].speed = 200;
    int steps = 0;
    CHECK(roll(&ball, 6000, &steps) == EVENT_STOPPED);
    int32_t dx = ball.x / GOLF_FIX - 128;
    int32_t dy = ball.y / GOLF_FIX - 192;
    CHECK(dx * dx + dy * dy > 50 * 50);
}

static void moving_obstacles_push_the_ball(void)
{
    make_course(16, 16, ".", 1);
    test_objects[0] = (GolfObject){OBJ_TONEARM, 128, 128, 50, 0, 0, 300};
    golf_load_course(&test_course, &test_hole);
    GolfBall ball;
    golf_ball_place(&ball, 160, 100, 0);
    bool pushed = false;
    for (int i = 0; i < 400 && !pushed; i++) {
        golf_step(&test_course, &ball);
        pushed = ball.moving;
    }
    CHECK(pushed);
    test_objects[0] = (GolfObject){OBJ_FADER, 128, 128, 0, 40, 0, 300};
    golf_ball_place(&ball, 150, 128, 0);
    pushed = false;
    for (int i = 0; i < 400 && !pushed; i++) {
        golf_step(&test_course, &ball);
        pushed = ball.moving;
    }
    CHECK(pushed);
    for (int i = 0; i < 2000; i++) {
        golf_step(&test_course, &ball);
        int32_t x;
        int32_t y;
        golf_fader_at(&test_objects[0], ball.tick, &x, &y);
        CHECK(!(abs(ball.x - x) < 5 * GOLF_FIX && abs(ball.y - y) < 9 * GOLF_FIX));
    }
}

static void scoring_words_and_power(void)
{
    CHECK(strcmp("Hole in one!", golf_score_word(1, 3)) == 0);
    CHECK(strcmp("Birdie!", golf_score_word(2, 3)) == 0);
    CHECK(strcmp("Eagle!", golf_score_word(3, 5)) == 0);
    CHECK(strcmp("Par", golf_score_word(4, 4)) == 0);
    CHECK(strcmp("Bogey", golf_score_word(4, 3)) == 0);
    CHECK(strcmp("Double bogey", golf_score_word(5, 3)) == 0);
    CHECK_EQUAL(0, golf_power_at(0));
    CHECK_EQUAL(GOLF_POWER_MAX, golf_power_at(27));
    CHECK_EQUAL(0, golf_power_at(54));
    CHECK(golf_power_at(10) < golf_power_at(20));
    CHECK(golf_power_at(40) < golf_power_at(30));
    CHECK_EQUAL(36, (int)sizeof(GolfSave));
}

static int field[GOLF_MAX_W * GOLF_MAX_H];

static void build_field(const GolfCourse *course)
{
    static int queue[GOLF_MAX_W * GOLF_MAX_H * 4];
    for (int i = 0; i < GOLF_MAX_W * GOLF_MAX_H; i++) {
        field[i] = 1 << 20;
    }
    int head = 0;
    int tail = 0;
    int cup = (course->cup_y / 16) * GOLF_MAX_W + course->cup_x / 16;
    field[cup] = 0;
    queue[tail++] = cup;
    while (head < tail) {
        int at = queue[head++];
        int x = at % GOLF_MAX_W;
        int y = at / GOLF_MAX_W;
        static const int DX[4] = {1, -1, 0, 0};
        static const int DY[4] = {0, 0, 1, -1};
        for (int d = 0; d < 4; d++) {
            int nx = x + DX[d];
            int ny = y + DY[d];
            GolfKind kind = golf_kind_at(course, nx, ny);
            if (kind == KIND_OUT || kind == KIND_WALL || kind == KIND_WATER) {
                continue;
            }
            int cost = field[at] + (kind == KIND_SAND ? 3 : 1);
            int next = ny * GOLF_MAX_W + nx;
            if (cost < field[next] && tail < GOLF_MAX_W * GOLF_MAX_H * 4) {
                field[next] = cost;
                queue[tail++] = next;
            }
        }
    }
}

static int judge(const GolfCourse *course, const GolfBall *ball, GolfEvent event)
{
    if (event == EVENT_HOLED) {
        return -100000;
    }
    if (event == EVENT_WATER || event == EVENT_NONE) {
        return 1 << 24;
    }
    int tx = ball->x / (16 * GOLF_FIX);
    int ty = ball->y / (16 * GOLF_FIX);
    int dx = ball->x / GOLF_FIX - course->cup_x;
    int dy = ball->y / GOLF_FIX - course->cup_y;
    GolfKind kind = golf_kind_at(course, tx, ty);
    return field[ty * GOLF_MAX_W + tx] * 64 + (int)golf_isqrt((uint32_t)(dx * dx + dy * dy)) +
           (kind == KIND_SAND ? 40 : 0);
}

static int try_shot(const GolfCourse *course, const GolfBall *from, uint32_t wait, uint16_t angle,
                    int power)
{
    GolfBall ball = *from;
    ball.tick += wait;
    golf_ball_putt(&ball, angle, power);
    GolfEvent event = EVENT_NONE;
    for (int i = 0; i < 5000; i++) {
        event = golf_step(course, &ball);
        if (event == EVENT_STOPPED || event == EVENT_WATER || event == EVENT_HOLED) {
            break;
        }
    }
    return judge(course, &ball, event);
}

static uint16_t plan_angle(const GolfCourse *course, const GolfBall *from, uint32_t wait)
{
    int best = 1 << 30;
    uint16_t best_angle = 0;
    for (int a = 0; a < 48; a++) {
        uint16_t angle = (uint16_t)(a * 65536 / 48);
        for (int frames = 3; frames <= 27; frames += 3) {
            int score =
                try_shot(course, from, wait + (uint32_t)frames * 4u, angle, golf_power_at(frames));
            if (score < best) {
                best = score;
                best_angle = angle;
            }
        }
    }
    int center = best_angle;
    for (int d = -10; d <= 10; d++) {
        uint16_t angle = (uint16_t)(center + d * 128);
        for (int frames = 2; frames <= 27; frames++) {
            int score =
                try_shot(course, from, wait + (uint32_t)frames * 4u, angle, golf_power_at(frames));
            if (score < best) {
                best = score;
                best_angle = angle;
            }
        }
    }
    return best_angle;
}

static int plan_frames(const GolfCourse *course, const GolfBall *from, uint16_t angle)
{
    int best = 1 << 30;
    int best_frames = 2;
    for (int frames = 2; frames <= 27; frames++) {
        int score = try_shot(course, from, (uint32_t)frames * 4u, angle, golf_power_at(frames));
        if (score < best) {
            best = score;
            best_frames = frames;
        }
    }
    return best_frames;
}

static int16_t angle_diff(uint16_t target, uint16_t now)
{
    return (int16_t)(uint16_t)(target - now);
}

static void bot_turn_to(uint16_t target)
{
    for (int guard = 0; guard < 200 && abs(angle_diff(target, golf.aim)) > 3200; guard++) {
        gs_host_wheel(angle_diff(target, golf.aim) > 0 ? 4 : -4);
        gs_host_frames(1);
    }
    gs_host_frames(14);
    for (int guard = 0; guard < 400 && abs(angle_diff(target, golf.aim)) > 64; guard++) {
        gs_host_wheel(angle_diff(target, golf.aim) > 0 ? 1 : -1);
        gs_host_frames(2);
    }
}

static void bot_shot(void)
{
    build_field(&golf_course);
    uint16_t angle = plan_angle(&golf_course, &golf.ball, 80);
    bot_turn_to(angle);
    gs_host_frames(4);
    if (golf.mode != MODE_AIM) {
        return;
    }
    int frames = plan_frames(&golf_course, &golf.ball, golf.aim);
    gs_host_key(GS_BTN_OK, true);
    gs_host_frames(frames);
    gs_host_key(GS_BTN_OK, false);
    gs_host_frames(1);
}

static void bot_play_hole(void)
{
    for (int guard = 0; guard < 400 && golf.mode != MODE_CARD && golf.mode != MODE_FINAL; guard++) {
        if (golf.mode == MODE_AIM) {
            bot_shot();
        } else {
            gs_host_frames(5);
        }
    }
}

static void bot_round_scores_near_par(void)
{
    char path[512];
    char gif[512];
    save_path(path, sizeof path);
    remove(path);
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(3);
    CHECK_EQUAL(MODE_INTRO, golf.mode);
    int total = 0;
    for (int h = 0; h < GOLF_HOLES; h++) {
        CHECK_EQUAL(h, golf.hole);
        if (preview_dir != NULL) {
            snprintf(gif, sizeof gif, "%s/hole%d.gif", preview_dir, h + 1);
            gs_host_gif_begin(gif, 3);
        }
        bot_play_hole();
        if (preview_dir != NULL) {
            gs_host_frames(3);
            gs_host_gif_end();
            snprintf(gif, sizeof gif, "%s/card%d.png", preview_dir, h + 1);
            gs_host_png(gif);
        }
        int strokes = golf.strokes[h];
        total += strokes;
        printf("    hole %d %-12s par %d: %d\n", h + 1, golf_holes[h].name, golf_holes[h].par,
               strokes);
        CHECK(strokes >= 1 && strokes <= golf_holes[h].par + 2);
        if (h + 1 < GOLF_HOLES) {
            CHECK_EQUAL(MODE_CARD, golf.mode);
            gs_host_tap(GS_BTN_OK);
            gs_host_frames(2);
        }
    }
    CHECK_EQUAL(MODE_FINAL, golf.mode);
    CHECK_EQUAL(total, golf.save.best_total);
    printf("    bot round %d (par 30)\n", total);
    struct stat info;
    CHECK(stat(path, &info) == 0);
    CHECK_EQUAL((long long)sizeof(GolfSave), info.st_size);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(3);
    CHECK_EQUAL(MODE_TITLE, golf.mode);
    open_game();
    CHECK_EQUAL(total, golf.save.best_total);
    CHECK_EQUAL(0, golf.save.round_hole);
}

static void save_resumes_a_round(void)
{
    char path[512];
    save_path(path, sizeof path);
    remove(path);
    GolfSave save = {
        .magic = GOLF_SAVE_MAGIC, .version = GOLF_SAVE_VERSION, .best_total = 40, .round_hole = 3};
    save.round_strokes[0] = 2;
    save.round_strokes[1] = 4;
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    fwrite(&save, sizeof save, 1, file);
    fclose(file);
    open_game();
    CHECK_EQUAL(1, golf.menu);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK_EQUAL(2, golf.hole);
    CHECK_EQUAL(2, golf.strokes[0]);
    CHECK_EQUAL(4, golf.strokes[1]);
    gs_host_power();
    gs_host_frames(2);
    CHECK(gs_host_power());
    gs_host_quit();
    FILE *again = fopen(path, "rb");
    CHECK(again != NULL);
    GolfSave read = {0};
    CHECK_EQUAL(1, (int)fread(&read, sizeof read, 1, again));
    fclose(again);
    CHECK_EQUAL(3, read.round_hole);
    CHECK_EQUAL(40, read.best_total);
    memset(&save, 0, sizeof save);
    file = fopen(path, "wb");
    fwrite(&save, sizeof save, 1, file);
    fclose(file);
    open_game();
    CHECK_EQUAL(0, golf.save.best_total);
    CHECK_EQUAL(0, golf.menu);
}

static void aiming_redraws_only_small_rectangles(void)
{
    char path[512];
    save_path(path, sizeof path);
    remove(path);
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(40);
    CHECK_EQUAL(MODE_AIM, golf.mode);
    gs_host_frames(1);
    uint32_t idle = gs_host_stats().frame_pixels;
    gs_host_wheel(1);
    gs_host_frames(1);
    uint32_t turn = gs_host_stats().frame_pixels;
    printf("    idle frame %u px, aim frame %u px\n", idle, turn);
    CHECK(idle < GS_W * GS_H / 6);
    CHECK(turn < GS_W * GS_H / 5);
    uint16_t aim = golf.aim;
    gs_host_wheel(1);
    gs_host_frames(3);
    CHECK_EQUAL((uint16_t)(aim + 128), golf.aim);
    gs_host_wheel(12);
    gs_host_frames(1);
    gs_host_wheel(12);
    gs_host_frames(1);
    CHECK(angle_diff(golf.aim, aim) > 24 * 128 * 2);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(2);
    CHECK(golf.overview);
    CHECK(golf.view.sc < 256);
    gs_host_tap(GS_BTN_UP);
    gs_host_frames(2);
    CHECK(!golf.overview);
    gs_host_tap(GS_BTN_DOWN);
    gs_host_frames(2);
    CHECK_EQUAL(MODE_PEEK, golf.mode);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK_EQUAL(MODE_AIM, golf.mode);
}

static uint32_t screen_hash(void)
{
    uint32_t hash = 2166136261u;
    const GsColor *screen = gs_host_screen();
    for (int i = 0; i < GS_W * GS_H; i++) {
        hash = (hash ^ screen[i]) * 16777619u;
    }
    return hash;
}

static uint32_t scripted_hash(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(60);
    gs_host_wheel(-5);
    gs_host_frames(3);
    gs_host_key(GS_BTN_OK, true);
    gs_host_frames(20);
    gs_host_key(GS_BTN_OK, false);
    gs_host_frames(90);
    return screen_hash();
}

static void same_input_gives_same_frames_and_putts_count(void)
{
    char path[512];
    save_path(path, sizeof path);
    remove(path);
    uint32_t first = scripted_hash();
    CHECK_EQUAL(1, golf.shots);
    remove(path);
    CHECK_EQUAL(first, scripted_hash());
}

static void incremental_frames_match_a_full_redraw(void)
{
    char path[512];
    save_path(path, sizeof path);
    remove(path);
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    golf_begin_hole(8);
    gs_host_frames(60);
    gs_host_key(GS_BTN_OK, true);
    gs_host_frames(24);
    gs_host_key(GS_BTN_OK, false);
    for (int step = 0; step < 6; step++) {
        gs_host_frames(17);
        static GsColor copy[GS_W * GS_H];
        memcpy(copy, gs_host_screen(), sizeof copy);
        golf.view_valid = false;
        golf_render_full();
        golf_draw_hud();
        int differ = 0;
        for (int i = 0; i < GS_W * GS_H; i++) {
            differ += copy[i] != gs_host_screen()[i];
        }
        if (differ != 0) {
            printf("    step %d: %d pixels differ\n", step, differ);
        }
        CHECK_EQUAL(0, differ);
    }
}

static void power_pauses_then_quits(void)
{
    open_game();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(5);
    CHECK(!gs_host_power());
    gs_host_frames(2);
    CHECK(gs_paused());
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK(!gs_paused());
    CHECK(!gs_host_power());
    CHECK(gs_host_power());
    CHECK(gs_host_quit());
}

static void hole_pictures(void)
{
    if (preview_dir == NULL) {
        return;
    }
    char path[512];
    save_path(path, sizeof path);
    remove(path);
    open_game();
    snprintf(path, sizeof path, "%s/title.png", preview_dir);
    gs_host_png(path);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    for (int h = 0; h < GOLF_HOLES; h++) {
        golf_begin_hole(h);
        gs_host_frames(3);
        snprintf(path, sizeof path, "%s/hole%d_intro.png", preview_dir, h + 1);
        gs_host_png(path);
        gs_host_tap(GS_BTN_OK);
        gs_host_frames(30);
        snprintf(path, sizeof path, "%s/hole%d_tee.png", preview_dir, h + 1);
        gs_host_png(path);
        gs_host_tap(GS_BTN_UP);
        gs_host_frames(2);
        snprintf(path, sizeof path, "%s/hole%d_map.png", preview_dir, h + 1);
        gs_host_png(path);
        gs_host_tap(GS_BTN_UP);
        gs_host_frames(2);
    }
}

int main(void)
{
    preview_dir = getenv("GOLF_PREVIEW_DIR");
    snprintf(card, sizeof card, "/tmp/gs-test-golf-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    char folder[300];
    snprintf(folder, sizeof folder, "%s/.echo", card);
    mkdir(folder, 0755);
    snprintf(folder, sizeof folder, "%s/.echo/games", card);
    mkdir(folder, 0755);
    snprintf(folder, sizeof folder, "%s/.echo/games/golf", card);
    mkdir(folder, 0755);
    static const TestCase CASES[] = {
        TEST_CASE(trig_and_sqrt_are_accurate),
        TEST_CASE(every_hole_is_well_formed),
        TEST_CASE(friction_stops_the_ball_and_sand_slows_it),
        TEST_CASE(walls_reflect_and_never_let_the_ball_through),
        TEST_CASE(corners_and_bumpers_bounce),
        TEST_CASE(water_and_cup_end_the_shot),
        TEST_CASE(ramps_push_and_platters_curve),
        TEST_CASE(moving_obstacles_push_the_ball),
        TEST_CASE(scoring_words_and_power),
        TEST_CASE(save_resumes_a_round),
        TEST_CASE(aiming_redraws_only_small_rectangles),
        TEST_CASE(same_input_gives_same_frames_and_putts_count),
        TEST_CASE(incremental_frames_match_a_full_redraw),
        TEST_CASE(power_pauses_then_quits),
        TEST_CASE(hole_pictures),
        TEST_CASE(bot_round_scores_near_par),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "dash_internal.h"
#include "gs_host.h"

enum {
    COLS = 64,
    GROUND = 400
};

static char card[256];

static int iabs(int v)
{
    return v < 0 ? -v : v;
}
static uint16_t heights[COLS * 2];
static uint8_t styles[COLS];
static DashObjectDef objects[8];
static DashLevel level;

static void flat_level(void)
{
    for (int c = 0; c < COLS; c++) {
        heights[c * 2] = GROUND;
        heights[c * 2 + 1] = GROUND;
        styles[c] = STYLE_WAVE;
    }
    level = (DashLevel){"TEST", COLS, 0, 40, GROUND, heights, styles, objects};
}

static void set_col(int c, int h0, int h1)
{
    heights[c * 2] = (uint16_t)h0;
    heights[c * 2 + 1] = (uint16_t)h1;
}

static void add_object(int kind, int param, int x, int y)
{
    objects[level.object_count++] = (DashObjectDef){(uint8_t)kind, (uint8_t)param, (uint16_t)x, (uint16_t)y};
}

static void load(int start_x)
{
    level.start_x = (uint16_t)start_x;
    world_load_custom(&level, 0, false);
}

static void steps(int count, int wheel, bool jump)
{
    for (int i = 0; i < count; i++) {
        DashControls in = {.wheel = wheel, .jump_down = jump, .jump_pressed = jump && i == 0};
        world_step(&in);
    }
}

static Hero *hero(void)
{
    return &dash_world.hero;
}

static int hx(void)
{
    return hero()->x >> 8;
}

static int hy(void)
{
    return hero()->y >> 8;
}

static void floor_follows_the_column_slope(void)
{
    flat_level();
    set_col(10, 400, 384);
    set_col(11, 384, 384);
    set_col(12, PIT_H, PIT_H);
    load(40);
    CHECK_EQUAL(400, world_floor(5));
    CHECK_EQUAL(400, world_floor(160));
    CHECK_EQUAL(392, world_floor(168));
    CHECK_EQUAL(385, world_floor(175));
    CHECK_EQUAL(384, world_floor(180));
    CHECK_EQUAL(NONE_Y, world_floor(200));
}

static void disc_rests_on_flat_and_slopes(void)
{
    flat_level();
    for (int c = 20; c < 30; c++) {
        set_col(c, 400 - (c - 20) * 16, 400 - (c - 19) * 16);
    }
    for (int c = 30; c < COLS; c++) {
        set_col(c, 240, 240);
    }
    load(40);
    CHECK_EQUAL(GROUND - HERO_R, world_rest(100, NONE_Y));
    int x = 25 * TILE + 8;
    int rest = world_rest(x, NONE_Y);
    int expected = world_floor(x) - 14;
    CHECK(rest >= expected - 1 && rest <= expected + 1);
    CHECK_EQUAL(240 - HERO_R, world_rest(31 * TILE, NONE_Y));
}

static void wheel_spin_sets_the_run_speed(void)
{
    flat_level();
    load(40);
    steps(90, 3, false);
    CHECK(hero()->gsp >= 1900 && hero()->gsp <= 2048);
    CHECK(hx() > 40 + 300);
    CHECK_EQUAL(GROUND - HERO_R, hy());
    int fast = hero()->gsp;
    steps(20, 0, false);
    int coasting = hero()->gsp;
    CHECK(coasting > fast / 2);
    CHECK(coasting < fast);
    steps(16, -3, false);
    CHECK(hero()->gsp <= 0);
}

static void spin_at(double rate, int frames)
{
    double owed = 0;
    for (int i = 0; i < frames; i++) {
        owed += rate;
        int counts = (int)owed;
        owed -= counts;
        world_step(&(DashControls){.wheel = counts});
    }
}

static void slow_spin_gives_a_slow_roll(void)
{
    flat_level();
    load(40);
    spin_at(0.25, 90);
    CHECK(hero()->gsp > 380 && hero()->gsp < 600);
}

static void speed_follows_the_spin_rate(void)
{
    static const double RATES[4] = {0.25, 0.5, 0.75, 1.0};
    int last = 0;
    for (int i = 0; i < 4; i++) {
        flat_level();
        load(40);
        spin_at(RATES[i], 120);
        int expected = (int)(RATES[i] * (double)(int)SPIN_GAIN_STRONG);
        printf("  spin %.2f counts/frame -> %.2f px/frame\n", RATES[i], hero()->gsp / 256.0);
        CHECK(hero()->gsp > expected - 160 && hero()->gsp < expected + 160);
        CHECK(hero()->gsp > last);
        last = hero()->gsp;
    }
}

static int frames_to(int counts, int speed)
{
    flat_level();
    load(40);
    for (int i = 1; i <= 150; i++) {
        world_step(&(DashControls){.wheel = counts});
        if (hero()->gsp >= speed) {
            return i;
        }
    }
    return 999;
}

static void one_count_a_frame_reaches_top_speed_fast(void)
{
    CHECK(frames_to(1, 7 * FP) <= 15);
    CHECK(frames_to(1, 5 * FP) <= 10);
    CHECK(frames_to(3, 7 * FP) <= 11);
    CHECK(frames_to(3, 7 * FP) <= frames_to(1, 7 * FP));
}

static void a_quick_flick_kicks_hard(void)
{
    flat_level();
    load(40);
    world_step(&(DashControls){.wheel = 6});
    steps(2, 0, false);
    CHECK(hero()->gsp >= 3 * FP);
    flat_level();
    load(40);
    world_step(&(DashControls){.wheel = 2});
    steps(2, 0, false);
    CHECK(hero()->gsp < 2 * FP);
}

static void kicks_stay_below_the_cap(void)
{
    flat_level();
    load(40);
    for (int i = 0; i < 60; i++) {
        world_step(&(DashControls){.wheel = i % 3 == 0 ? 9 : 0});
        CHECK(hero()->gsp <= 14 * FP);
    }
    CHECK(hero()->gsp >= 7 * FP);
}

static void normal_spin_halves_the_gain(void)
{
    dash_spin_gain = SPIN_GAIN_NORMAL;
    flat_level();
    load(40);
    spin_at(1.0, 120);
    int normal = hero()->gsp;
    dash_spin_gain = SPIN_GAIN_STRONG;
    CHECK(normal > SPIN_GAIN_NORMAL - 160 && normal < SPIN_GAIN_NORMAL + 160);
}

static void stopping_the_wheel_coasts(void)
{
    flat_level();
    load(40);
    spin_at(1.0, 60);
    int fast = hero()->gsp;
    steps(30, 0, false);
    CHECK(hero()->gsp > fast / 2);
    CHECK(hero()->gsp < fast);
}

static void counter_spin_rolls_left(void)
{
    flat_level();
    load(400);
    steps(40, -3, false);
    CHECK(hero()->gsp < -1000);
    CHECK(hx() < 400);
    CHECK_EQUAL(-1, hero()->facing);
}

static void slopes_pull_the_disc_downhill(void)
{
    flat_level();
    for (int c = 0; c < COLS; c++) {
        set_col(c, 200 + c * 16, 200 + (c + 1) * 16);
    }
    load(160);
    steps(30, 0, false);
    CHECK(hero()->ground);
    CHECK(hero()->gsp > 3 * FP);
    CHECK(hx() > 200);
    int expected = world_rest(hx(), NONE_Y);
    CHECK(hy() >= expected - 1 && hy() <= expected + 1);
}

static void uphill_costs_speed(void)
{
    flat_level();
    for (int c = 20; c < COLS; c++) {
        set_col(c, 400 - (c - 20) * 8, 400 - (c - 19) * 8);
    }
    load(330);
    hero()->gsp = 6 * FP;
    steps(30, 0, false);
    int uphill = hx();
    flat_level();
    load(330);
    hero()->gsp = 6 * FP;
    steps(30, 0, false);
    CHECK(uphill < hx() - 20);
}

static void walls_stop_the_disc(void)
{
    flat_level();
    for (int c = 20; c < COLS; c++) {
        set_col(c, 352, 352);
    }
    load(40);
    steps(120, 4, false);
    CHECK(hx() <= 20 * TILE - HERO_R + 1);
    CHECK(hx() >= 20 * TILE - HERO_R - 4);
    CHECK_EQUAL(GROUND - HERO_R, hy());
}

static void no_tunnelling_at_top_speed(void)
{
    flat_level();
    for (int c = 20; c < COLS; c++) {
        set_col(c, 368, 368);
    }
    load(200);
    hero()->gsp = 14 * FP;
    steps(20, 4, false);
    CHECK(hx() <= 20 * TILE - HERO_R + 1);
}

static void eight_pixel_stairs_are_climbed(void)
{
    flat_level();
    for (int c = 12; c < COLS; c++) {
        int step = (c - 12) / 2 + 1;
        int h = 400 - (step > 8 ? 8 : step) * 8;
        set_col(c, h, h);
        styles[c] = STYLE_EQ;
    }
    load(40);
    steps(150, 3, false);
    CHECK(hx() > 30 * TILE);
    CHECK_EQUAL(336 - HERO_R, hy());
}

static int jump_peak(bool hold)
{
    flat_level();
    load(100);
    int top = hy();
    for (int i = 0; i < 60; i++) {
        DashControls in = {.jump_down = hold || i < 2, .jump_pressed = i == 0};
        world_step(&in);
        top = hy() < top ? hy() : top;
    }
    CHECK(hero()->ground);
    CHECK_EQUAL(GROUND - HERO_R, hy());
    return GROUND - HERO_R - top;
}

static void holding_ok_jumps_higher(void)
{
    int high = jump_peak(true);
    int low = jump_peak(false);
    CHECK(high >= 52 && high <= 72);
    CHECK(low >= 12 && low <= 30);
}

static void landing_on_a_slope_keeps_momentum(void)
{
    flat_level();
    for (int c = 0; c < COLS; c++) {
        set_col(c, 200 + c * 16, 200 + (c + 1) * 16);
    }
    load(320);
    hero()->ground = false;
    hero()->y -= 60 * FP;
    hero()->vx = 0;
    hero()->vy = 0;
    steps(30, 0, false);
    CHECK(hero()->ground);
    CHECK(hero()->gsp > FP);
}

static void subwoofer_springs_launch_high(void)
{
    flat_level();
    add_object(OBJ_SPRING, 0, 200, GROUND);
    load(150);
    int top = hy();
    for (int i = 0; i < 60; i++) {
        DashControls in = {.wheel = 2};
        world_step(&in);
        top = hy() < top ? hy() : top;
    }
    CHECK(GROUND - top > 120);
}

static void fast_disc_runs_the_cable_loop(void)
{
    flat_level();
    add_object(OBJ_LOOP, 0, 300, GROUND);
    load(150);
    hero()->gsp = 8 * FP;
    int top = hy();
    bool looped = false;
    for (int i = 0; i < 80; i++) {
        DashControls in = {.wheel = 3};
        world_step(&in);
        top = hy() < top ? hy() : top;
        looped |= hero()->loop >= 0;
    }
    CHECK(looped);
    CHECK(top < GROUND - HERO_R - 2 * LOOP_PATH_R + 4);
    CHECK(hero()->loop < 0);
    CHECK(hero()->ground);
    CHECK(hx() > 360);
    CHECK_EQUAL(GROUND - HERO_R, hy());
}

static void slow_disc_rolls_past_the_loop(void)
{
    flat_level();
    add_object(OBJ_LOOP, 0, 300, GROUND);
    load(250);
    hero()->gsp = 3 * FP;
    for (int i = 0; i < 40; i++) {
        world_step(&(DashControls){0});
        CHECK(hero()->loop < 0);
    }
    CHECK(hx() > 300);
}

static Entity *first_enemy(void)
{
    for (int i = 0; i < MAX_ENTITIES; i++) {
        if (dash_world.entities[i].kind == ENT_BUG) {
            return &dash_world.entities[i];
        }
    }
    return NULL;
}

static void stomping_a_bug_pops_it(void)
{
    flat_level();
    add_object(OBJ_BUG, 0, 200, GROUND);
    load(100);
    Entity *bug = first_enemy();
    CHECK(bug != NULL);
    hero()->x = bug->x;
    hero()->y = (GROUND - 60) * FP;
    hero()->ground = false;
    bool popped = false;
    for (int i = 0; i < 30 && !popped; i++) {
        hero()->x = bug->x;
        world_step(&(DashControls){0});
        popped = bug->kind == ENT_POOF;
    }
    CHECK(popped);
    CHECK_EQUAL(3, hero()->hp);
    CHECK(hero()->vy < 0);
}

static void rolling_into_a_bug_scratches_the_record(void)
{
    flat_level();
    add_object(OBJ_BUG, 0, 200, GROUND);
    load(120);
    for (int i = 0; i < 80 && hero()->hp == 3; i++) {
        world_step(&(DashControls){.wheel = 1});
    }
    CHECK_EQUAL(2, hero()->hp);
    CHECK(hero()->invuln > 0);
    CHECK(hero()->vx < 0);
}

static void rev_dash_breaks_through_bugs(void)
{
    flat_level();
    add_object(OBJ_BUG, 0, 260, GROUND);
    load(120);
    for (int i = 0; i < 40; i++) {
        world_step(&(DashControls){.rev_down = true});
    }
    CHECK(hero()->charging);
    world_step(&(DashControls){0});
    CHECK(hero()->gsp >= 11 * FP);
    steps(30, 0, false);
    CHECK_EQUAL(3, hero()->hp);
    CHECK(first_enemy() == NULL);
}

static void pits_cost_a_life(void)
{
    flat_level();
    for (int c = 12; c < 20; c++) {
        set_col(c, PIT_H, PIT_H);
    }
    load(100);
    for (int i = 0; i < 200 && !dash_world.died; i++) {
        world_step(&(DashControls){.wheel = 2});
    }
    CHECK(dash_world.died);
}

static void platforms_are_one_way(void)
{
    flat_level();
    add_object(OBJ_PLATFORM, 3, 80, GROUND - 40);
    load(100);
    world_rest(100, NONE_Y);
    int top = hy();
    for (int i = 0; i < 50; i++) {
        DashControls in = {.jump_down = true, .jump_pressed = i == 0};
        world_step(&in);
        top = hy() < top ? hy() : top;
    }
    CHECK(top < GROUND - 40 - HERO_R);
    CHECK(hero()->ground);
    CHECK_EQUAL(GROUND - 40 - HERO_R, hy());
}

static void checkpoint_sets_the_respawn(void)
{
    flat_level();
    add_object(OBJ_CHECKPOINT, 0, 200, GROUND);
    for (int c = 20; c < 26; c++) {
        set_col(c, PIT_H, PIT_H);
    }
    load(100);
    for (int i = 0; i < 300 && !dash_world.died; i++) {
        world_step(&(DashControls){.wheel = 2});
    }
    CHECK(dash_world.died);
    CHECK_EQUAL(200, dash_world.respawn_x);
    world_respawn();
    CHECK_EQUAL(200, hx());
    CHECK_EQUAL(3, hero()->hp);
}

static void notes_count_and_give_lives(void)
{
    flat_level();
    for (int i = 0; i < 6; i++) {
        add_object(OBJ_NOTE, 0, 150 + i * 20, GROUND - 12);
    }
    load(100);
    dash_world.notes = 97;
    dash_world.lives = 3;
    steps(60, 3, false);
    CHECK_EQUAL(103, dash_world.notes);
    CHECK_EQUAL(4, dash_world.lives);
}

static void open_game(void)
{
    gs_host_open(&dash_game, "dash", card);
    gs_host_frames(4);
}

static void spin(int frames, int counts)
{
    for (int i = 0; i < frames; i++) {
        gs_host_wheel(counts);
        gs_host_frames(1);
    }
}

static void start_act(int act)
{
    open_game();
    gs_host_wheel(1);
    gs_host_frames(1);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    for (int i = 0; i < act; i++) {
        gs_host_wheel(1);
        gs_host_frames(1);
    }
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(50);
    CHECK_EQUAL(MODE_PLAY, dash_mode());
}

static void idle_frames_draw_little(void)
{
    start_act(0);

    uint32_t total = 0;
    uint32_t peak = 0;
    for (int i = 0; i < 30; i++) {
        gs_host_frames(1);
        uint32_t px = gs_host_stats().frame_pixels;
        total += px;
        peak = px > peak ? px : peak;
    }
    printf("  idle: avg %u px/frame, peak %u px\n", total / 30, peak);
    CHECK(total / 30 < 1500);
    spin(40, 3);
    CHECK(gs_host_stats().frame_pixels < PF_W * PF_H);
    CHECK(gs_host_stats().frame_pixels > 0);
}

typedef struct Bot {
    int wall;
    uint32_t frames;
    uint64_t pixels;
    uint32_t peak;
    uint32_t over_budget;
} Bot;

static bool pit_ahead(int x, int y)
{
    for (int d = 18; d <= 58; d += 8) {
        int floor = world_floor(x + d);
        if (floor >= NONE_Y || floor > y + 40) {
            return true;
        }
    }
    return false;
}

static bool enemy_ahead(int x, int y)
{
    for (int i = 0; i < MAX_ENTITIES; i++) {
        const Entity *e = &dash_world.entities[i];
        if ((e->kind == ENT_BUG || e->kind == ENT_DRONE) && (e->x >> 8) - x > 10 && (e->x >> 8) - x < 52 &&
            iabs((e->y >> 8) - y) < 40) {
            return true;
        }
    }
    return false;
}

static void bot_frame(Bot *bot)
{
    const Hero *h = hero();
    int x = h->x >> 8;
    int y = h->y >> 8;
    bool jump = false;
    if (h->ground && h->loop < 0) {
        bot->wall = h->stuck > 0 || (h->gsp < FP && bot->frames > 20) ? bot->wall + 1 : 0;
        jump = bot->wall > 2 || pit_ahead(x, y) || enemy_ahead(x, y);
    }
    gs_host_wheel(3);
    if (jump) {
        gs_host_key(GS_BTN_OK, true);
    } else if (h->ground) {
        gs_host_key(GS_BTN_OK, false);
    }
    gs_host_frames(1);
    if (!h->ground && h->vy > 0) {
        gs_host_key(GS_BTN_OK, false);
    }
    uint32_t px = gs_host_stats().frame_pixels;
    bot->frames++;
    bot->pixels += px;
    bot->peak = px > bot->peak ? px : bot->peak;
}

static void bot_clears_every_act(void)
{
    char path[512];
    snprintf(path, sizeof path, "%s/.echo/games/dash/save.bin", card);
    remove(path);
    Bot total = {0};
    for (int act = 0; act < DASH_BOSS_LEVEL; act++) {
        start_act(act);
        Bot bot = {0};
        for (int i = 0; i < 4000 && dash_mode() != MODE_CLEAR; i++) {
            bot_frame(&bot);
        }
        printf("  act %d: %u frames, avg %llu px/frame, peak %u px, deaths-free %s\n", act + 1, bot.frames,
               (unsigned long long)(bot.pixels / (bot.frames ? bot.frames : 1)), bot.peak,
               dash_world.hero.hp == 3 ? "yes" : "no");
        CHECK_EQUAL(MODE_CLEAR, dash_mode());
        total.frames += bot.frames;
        total.pixels += bot.pixels;
        total.peak = bot.peak > total.peak ? bot.peak : total.peak;
    }
    gs_host_close();
    struct stat info;
    CHECK(stat(path, &info) == 0);
    CHECK_EQUAL((long long)sizeof(DashSave), (long long)info.st_size);
    printf("  all acts: avg %llu px/frame, peak %u px\n", (unsigned long long)(total.pixels / total.frames),
           total.peak);
}

static void same_input_gives_same_frames(void)
{
    uint32_t hashes[2];
    for (int run = 0; run < 2; run++) {
        start_act(0);
        spin(120, 3);
        uint32_t hash = 2166136261u;
        const GsColor *screen = gs_host_screen();
        for (int i = 0; i < GS_W * GS_H; i++) {
            hash = (hash ^ screen[i]) * 16777619u;
        }
        hashes[run] = hash;
    }
    CHECK_EQUAL(hashes[0], hashes[1]);
}

static void incremental_frames_match_a_full_repaint(void)
{
    start_act(2);
    for (int i = 0; i < 160; i++) {
        gs_host_wheel(3);
        if (i % 37 == 5) {
            gs_host_key(GS_BTN_OK, true);
        }
        if (i % 37 == 20) {
            gs_host_key(GS_BTN_OK, false);
        }
        gs_host_frames(1);
    }
    static GsColor incremental[GS_W * GS_H];
    memcpy(incremental, gs_host_screen(), sizeof incremental);
    draw_mark_all();
    draw_playfield();
    const GsColor *full = gs_host_screen();
    int differ = 0;
    for (int y = PF_Y; y < PF_Y + PF_H; y++) {
        for (int x = 0; x < GS_W; x++) {
            differ += incremental[y * GS_W + x] != full[y * GS_W + x];
        }
    }
    CHECK_EQUAL(0, differ);
}

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-dash-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    static const TestCase CASES[] = {
        TEST_CASE(floor_follows_the_column_slope),
        TEST_CASE(disc_rests_on_flat_and_slopes),
        TEST_CASE(wheel_spin_sets_the_run_speed),
        TEST_CASE(slow_spin_gives_a_slow_roll),
        TEST_CASE(speed_follows_the_spin_rate),
        TEST_CASE(one_count_a_frame_reaches_top_speed_fast),
        TEST_CASE(a_quick_flick_kicks_hard),
        TEST_CASE(kicks_stay_below_the_cap),
        TEST_CASE(normal_spin_halves_the_gain),
        TEST_CASE(stopping_the_wheel_coasts),
        TEST_CASE(counter_spin_rolls_left),
        TEST_CASE(slopes_pull_the_disc_downhill),
        TEST_CASE(uphill_costs_speed),
        TEST_CASE(walls_stop_the_disc),
        TEST_CASE(no_tunnelling_at_top_speed),
        TEST_CASE(eight_pixel_stairs_are_climbed),
        TEST_CASE(holding_ok_jumps_higher),
        TEST_CASE(landing_on_a_slope_keeps_momentum),
        TEST_CASE(subwoofer_springs_launch_high),
        TEST_CASE(fast_disc_runs_the_cable_loop),
        TEST_CASE(slow_disc_rolls_past_the_loop),
        TEST_CASE(stomping_a_bug_pops_it),
        TEST_CASE(rolling_into_a_bug_scratches_the_record),
        TEST_CASE(rev_dash_breaks_through_bugs),
        TEST_CASE(pits_cost_a_life),
        TEST_CASE(platforms_are_one_way),
        TEST_CASE(checkpoint_sets_the_respawn),
        TEST_CASE(notes_count_and_give_lives),
        TEST_CASE(idle_frames_draw_little),
        TEST_CASE(same_input_gives_same_frames),
        TEST_CASE(incremental_frames_match_a_full_repaint),
        TEST_CASE(bot_clears_every_act),
    };
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

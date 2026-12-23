#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "brick.h"
#include "check.h"
#include "gs_host.h"

static char card[256];
static char save_path[512];
static char art_path[512];

static void copy_art(bool present)
{
    char source[512];
    snprintf(source, sizeof source, "%s", __FILE__);
    char *cut = strstr(source, "tests/games/test_brick.c");
    if (cut == NULL) {
        return;
    }
    strcpy(cut, "src/games/brick/sd/bg.bin");
    remove(art_path);
    if (!present) {
        return;
    }
    FILE *in = fopen(source, "rb");
    FILE *out = fopen(art_path, "wb");
    if (in != NULL && out != NULL) {
        char buffer[4096];
        size_t n;
        while ((n = fread(buffer, 1, sizeof buffer, in)) > 0) {
            fwrite(buffer, 1, n, out);
        }
    }
    if (in != NULL) {
        fclose(in);
    }
    if (out != NULL) {
        fclose(out);
    }
}

static void open_game(void)
{
    gs_host_open(&brick_game, "brick", card);
    gs_host_frames(4);
}

static void fresh(void)
{
    remove(save_path);
    open_game();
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

static int live_balls(void)
{
    int count = 0;
    for (int i = 0; i < MAX_BALLS; i++) {
        count += brick.balls[i].live;
    }
    return count;
}

static void empty_field(int level)
{
    brick_begin(level);
    brick_clear_grid();
    brick_set_cell(0, 0, 'H');
}

static Ball *throw_ball(int x, int y, int angle, int ydir)
{
    brick.mode = MODE_RUN;
    for (int i = 0; i < MAX_BALLS; i++) {
        brick.balls[i].live = false;
        brick.balls[i].stuck = false;
    }
    Ball *ball = &brick.balls[0];
    ball->live = true;
    ball->stuck = false;
    ball->x = x * 256;
    ball->y = y * 256;
    ball->angle = (int8_t)angle;
    ball->ydir = (int8_t)ydir;
    return ball;
}

static bool read_save(Save *save)
{
    FILE *file = fopen(save_path, "rb");
    if (file == NULL) {
        return false;
    }
    size_t n = fread(save, 1, sizeof *save, file);
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fclose(file);
    return n == sizeof *save && size == SAVE_BYTES;
}

static void title_shows_only_unlocked_levels(void)
{
    fresh();
    CHECK_EQUAL(MODE_TITLE, brick.mode);
    CHECK_EQUAL(1, brick.unlocked);
    gs_host_wheel(5);
    gs_host_frames(2);
    CHECK_EQUAL(0, brick.selected);
    Save save = {0};
    save.magic = BRICK_SAVE_MAGIC;
    save.unlocked = 5;
    save.best = 4321;
    FILE *file = fopen(save_path, "wb");
    fwrite(&save, 1, sizeof save, file);
    fclose(file);
    open_game();
    CHECK_EQUAL(5, brick.unlocked);
    CHECK_EQUAL(4, brick.selected);
    CHECK_EQUAL(4321, brick.best);
    for (int i = 0; i < 10; i++) {
        gs_host_wheel(-1);
        gs_host_frames(1);
    }
    CHECK_EQUAL(0, brick.selected);
    for (int i = 0; i < 10; i++) {
        gs_host_wheel(1);
        gs_host_frames(1);
    }
    CHECK_EQUAL(4, brick.selected);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK_EQUAL(MODE_SERVE, brick.mode);
    CHECK_EQUAL(4, brick.level);
}

static void every_level_is_well_formed(void)
{
    fresh();
    for (int level = 0; level < LEVEL_COUNT; level++) {
        size_t length = strlen(BRICK_LEVELS[level]);
        CHECK(length % BRICK_COLS == 0);
        CHECK(length <= BRICK_COLS * BRICK_ROWS);
        CHECK(strspn(BRICK_LEVELS[level], ".rygcvoRYGCVO123456HM") == length);
        CHECK(strlen(BRICK_LEVEL_NAMES[level]) <= 14);
        brick_begin(level);
        CHECK(brick.remaining >= 20);
        CHECK_EQUAL(720 + 24 * level, brick.base_speed);
    }
}

static void ball_breaks_a_brick_and_bounces_back(void)
{
    fresh();
    empty_field(0);
    brick_set_cell(3, 5, 'r');
    int cell_bottom = GRID_Y + 6 * BRICK_H;
    Ball *ball = throw_ball(GRID_X + 3 * BRICK_W + 11, cell_bottom + 30, 0, -1);
    for (int i = 0; i < 30 && brick.cells[5][3].kind != KIND_NONE; i++) {
        gs_host_frames(1);
    }
    CHECK_EQUAL(KIND_NONE, brick.cells[5][3].kind);
    CHECK_EQUAL(1, ball->ydir);
    CHECK(ball->y >= cell_bottom * 256 - 256);
    CHECK_EQUAL(50, (int)brick.score);
}

static void side_hit_turns_the_ball_around(void)
{
    fresh();
    empty_field(0);
    brick_set_cell(4, 8, 'M');
    int left = GRID_X + 4 * BRICK_W;
    Ball *ball = throw_ball(left - 10, GRID_Y + 8 * BRICK_H + 1, 14, 1);
    brick.speed = 256;
    for (int i = 0; i < 40 && ball->angle > 0; i++) {
        gs_host_frames(1);
    }
    CHECK(ball->angle < 0);
    CHECK(ball->x / 256 + BALL_SIZE <= left);
    CHECK_EQUAL(KIND_METAL, brick.cells[8][4].kind);
}

static void crates_take_two_hits_hard_cases_three_and_metal_none(void)
{
    fresh();
    empty_field(0);
    brick_set_cell(2, 6, '3');
    brick_set_cell(5, 6, 'H');
    brick_set_cell(7, 6, 'M');
    int remaining = brick.remaining;
    int y = GRID_Y + 7 * BRICK_H + 20;
    for (int hit = 1; hit <= 3; hit++) {
        for (int col = hit < 3 ? 2 : 5; col <= 7; col += (col == 2 ? 3 : 2)) {
            Ball *ball = throw_ball(GRID_X + col * BRICK_W + 11, y, 0, -1);
            for (int i = 0; i < 20 && ball->ydir < 0; i++) {
                gs_host_frames(1);
            }
            CHECK_EQUAL(1, ball->ydir);
        }
        if (hit == 1) {
            CHECK_EQUAL(KIND_CRATE, brick.cells[6][2].kind);
            CHECK_EQUAL(1, brick.cells[6][2].hits);
        }
        if (hit == 2) {
            CHECK_EQUAL(KIND_NONE, brick.cells[6][2].kind);
            CHECK_EQUAL(KIND_HARD, brick.cells[6][5].kind);
        }
    }
    CHECK_EQUAL(KIND_NONE, brick.cells[6][5].kind);
    CHECK_EQUAL(KIND_METAL, brick.cells[6][7].kind);
    CHECK_EQUAL(remaining - 2, brick.remaining);
}

static void fast_balls_never_tunnel(void)
{
    fresh();
    empty_field(0);
    for (int c = 0; c < BRICK_COLS; c++) {
        brick_set_cell(c, 8, 'g');
    }
    int row_top = GRID_Y + 8 * BRICK_H;
    for (int angle = -14; angle <= 14; angle += 4) {
        for (int c = 0; c < BRICK_COLS; c++) {
            brick_set_cell(c, 8, 'g');
        }
        Ball *ball = throw_ball(110, 250, angle, -1);
        brick.speed = 14 * 256;
        int before = brick.remaining;
        for (int i = 0; i < 30 && brick.remaining == before; i++) {
            gs_host_frames(1);
            CHECK(ball->y >= row_top * 256);
        }
        CHECK_EQUAL(before - 1, brick.remaining);
    }
    for (int angle = -7; angle <= 7; angle += 7) {
        Ball *ball = throw_ball(brick.paddle_x + 13, 268, angle, 1);
        brick.speed = 14 * 256;
        for (int i = 0; i < 10 && ball->ydir > 0; i++) {
            gs_host_frames(1);
        }
        CHECK(ball->live);
        CHECK_EQUAL(-1, ball->ydir);
    }
}

static int bounce_angle(int offset)
{
    Ball *ball = throw_ball(brick.paddle_x + offset, PADDLE_Y - 20, 0, 1);
    for (int i = 0; i < 20 && ball->ydir > 0; i++) {
        gs_host_frames(1);
    }
    CHECK_EQUAL(-1, ball->ydir);
    return ball->angle;
}

static void paddle_hit_position_sets_the_angle(void)
{
    fresh();
    empty_field(0);
    int left = bounce_angle(-4);
    int centre = bounce_angle(PADDLE_NORMAL_W / 2 - BALL_SIZE / 2);
    int right = bounce_angle(PADDLE_NORMAL_W - 2);
    CHECK(left <= -10);
    CHECK(right >= 10);
    CHECK(centre >= -1 && centre <= 1);
    CHECK(bounce_angle(8) < bounce_angle(20));
    CHECK(brick_ball_vx(&brick.balls[0]) > 0);
}

static void catch_capsule(PowerType type)
{
    brick_drop_capsule(type, brick.paddle_x + 8, PADDLE_Y - 30);
    for (int i = 0; i < 40 && brick.capsules[0].live; i++) {
        gs_host_frames(1);
    }
    CHECK(!brick.capsules[0].live);
}

static void power_ups_change_the_game(void)
{
    fresh();
    empty_field(0);
    brick_set_cell(3, 2, 'r');
    throw_ball(20, 100, 6, -1);
    catch_capsule(POWER_WIDE);
    CHECK_EQUAL(PADDLE_WIDE_W, brick.paddle_w);
    CHECK_EQUAL(PADDLE_WIDE, brick.paddle_mode);
    catch_capsule(POWER_MULTI);
    CHECK_EQUAL(3, live_balls());
    int speed = brick.speed;
    catch_capsule(POWER_SLOW);
    CHECK(brick.speed < speed);
    CHECK_EQUAL(4, brick.lives + 1);
    catch_capsule(POWER_LIFE);
    CHECK_EQUAL(4, brick.lives);
    catch_capsule(POWER_LASER);
    CHECK_EQUAL(PADDLE_LASER, brick.paddle_mode);
    CHECK_EQUAL(PADDLE_NORMAL_W, brick.paddle_w);
    throw_ball(20, 100, 6, -1);
    brick.paddle_x = GRID_X + 3 * BRICK_W - 2;
    gs_host_tap(GS_BTN_UP);
    int shots = 0;
    for (int i = 0; i < MAX_SHOTS; i++) {
        shots += brick.shots[i].live;
    }
    CHECK_EQUAL(2, shots);
    for (int i = 0; i < 40 && brick.cells[2][3].kind != KIND_NONE; i++) {
        gs_host_frames(1);
    }
    CHECK_EQUAL(KIND_NONE, brick.cells[2][3].kind);
    catch_capsule(POWER_STICKY);
    CHECK_EQUAL(PADDLE_STICKY, brick.paddle_mode);
    Ball *ball = throw_ball(brick.paddle_x + 10, PADDLE_Y - 30, 3, 1);
    for (int i = 0; i < 20 && !ball->stuck; i++) {
        gs_host_frames(1);
    }
    CHECK(ball->stuck);
    gs_host_wheel(-6);
    gs_host_frames(3);
    CHECK_EQUAL((brick.paddle_x + ball->stick) * 256, ball->x);
    gs_host_tap(GS_BTN_OK);
    CHECK(!ball->stuck);
    CHECK_EQUAL(-1, ball->ydir);
}

static void sticky_ball_leaves_on_its_own(void)
{
    fresh();
    empty_field(0);
    brick_set_cell(3, 2, 'r');
    throw_ball(20, 100, 6, -1);
    catch_capsule(POWER_STICKY);
    Ball *ball = throw_ball(brick.paddle_x + 10, PADDLE_Y - 30, 3, 1);
    for (int i = 0; i < 20 && !ball->stuck; i++) {
        gs_host_frames(1);
    }
    CHECK(ball->stuck);
    gs_host_frames(125);
    CHECK(!ball->stuck);
}

static void clearing_a_level_unlocks_the_next(void)
{
    fresh();
    empty_field(0);
    brick_set_cell(3, 5, 'r');
    brick_set_cell(0, 0, '.');
    throw_ball(GRID_X + 3 * BRICK_W + 11, 150, 0, -1);
    for (int i = 0; i < 40 && brick.mode == MODE_RUN; i++) {
        gs_host_frames(1);
    }
    CHECK_EQUAL(MODE_CLEAR, brick.mode);
    CHECK_EQUAL(2, brick.unlocked);
    Save save = {0};
    CHECK(read_save(&save));
    CHECK_EQUAL(BRICK_SAVE_MAGIC, save.magic);
    CHECK_EQUAL(2, save.unlocked);
    CHECK_EQUAL(1, save.best_level);
    CHECK_EQUAL((int)brick.score, (int)save.best);
    gs_host_frames(70);
    CHECK_EQUAL(MODE_SERVE, brick.mode);
    CHECK_EQUAL(1, brick.level);
    CHECK_EQUAL(START_LIVES, brick.lives);
    CHECK(brick.remaining > 20);
}

static void clearing_the_last_level_wins(void)
{
    fresh();
    empty_field(LEVEL_COUNT - 1);
    brick_set_cell(3, 5, 'r');
    brick_set_cell(0, 0, '.');
    throw_ball(GRID_X + 3 * BRICK_W + 11, 150, 0, -1);
    gs_host_frames(120);
    CHECK_EQUAL(MODE_WIN, brick.mode);
    CHECK_EQUAL(LEVEL_COUNT, brick.unlocked);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK_EQUAL(MODE_TITLE, brick.mode);
    CHECK_EQUAL(LEVEL_COUNT - 1, brick.selected);
}

static void losing_every_ball_ends_the_game_and_keeps_the_best(void)
{
    fresh();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK_EQUAL(MODE_SERVE, brick.mode);
    brick.score = 777;
    brick.best = 777;
    brick.save_dirty = true;
    for (int life = START_LIVES; life > 0; life--) {
        throw_ball(20, 280, 0, 1);
        brick.paddle_x = 200;
        gs_host_frames(20);
        CHECK_EQUAL(life - 1, brick.lives);
        gs_host_frames(50);
    }
    CHECK_EQUAL(MODE_OVER, brick.mode);
    Save save = {0};
    CHECK(read_save(&save));
    CHECK_EQUAL(777, (int)save.best);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(2);
    CHECK_EQUAL(MODE_TITLE, brick.mode);
    open_game();
    CHECK_EQUAL(777, (int)brick.best);
}

static void bad_saves_are_ignored(void)
{
    FILE *file = fopen(save_path, "wb");
    char junk[SAVE_BYTES];
    memset(junk, 0x5A, sizeof junk);
    fwrite(junk, 1, sizeof junk, file);
    fclose(file);
    open_game();
    CHECK_EQUAL(1, brick.unlocked);
    CHECK_EQUAL(0, (int)brick.best);
    file = fopen(save_path, "wb");
    fwrite(junk, 1, 4, file);
    fclose(file);
    open_game();
    CHECK_EQUAL(1, brick.unlocked);
    brick.best = 99;
    brick.save_dirty = true;
    gs_host_power();
    CHECK(gs_host_power());
    CHECK(gs_host_quit());
    remove(save_path);
    open_game();
    brick.best = 99;
    brick.save_dirty = true;
    gs_host_power();
    gs_host_power();
    Save save = {0};
    CHECK(read_save(&save));
    CHECK_EQUAL(99, (int)save.best);
    CHECK_EQUAL(32, (int)sizeof(Save));
}

static void sound_toggle_is_remembered(void)
{
    fresh();
    CHECK(gs_sound_enabled());
    gs_host_key(GS_BTN_DOWN, true);
    gs_host_frames(20);
    gs_host_key(GS_BTN_DOWN, false);
    gs_host_frames(1);
    CHECK(!gs_sound_enabled());
    gs_host_power();
    gs_host_power();
    open_game();
    CHECK(!gs_sound_enabled());
    gs_sound_enable(true);
}

static void play_redraws_only_what_moves(void)
{
    fresh();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(6);
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(3);
    CHECK_EQUAL(MODE_RUN, brick.mode);
    uint32_t most = 0;
    for (int i = 0; i < 60; i++) {
        gs_host_wheel(i % 20 < 10 ? 2 : -2);
        gs_host_frames(1);
        uint32_t pixels = gs_host_stats().frame_pixels;
        most = pixels > most ? pixels : most;
    }
    CHECK(most < GS_W * GS_H / 8);
}

static void wheel_accelerates_the_paddle(void)
{
    fresh();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(4);
    int x = brick.paddle_x;
    gs_host_wheel(1);
    gs_host_frames(1);
    CHECK_EQUAL(x + 2, brick.paddle_x);
    gs_host_frames(5);
    x = brick.paddle_x;
    gs_host_wheel(-1);
    gs_host_frames(1);
    CHECK_EQUAL(x - 2, brick.paddle_x);
    gs_host_frames(5);
    x = brick.paddle_x;
    for (int i = 0; i < 4; i++) {
        gs_host_wheel(6);
        gs_host_frames(1);
    }
    CHECK(brick.paddle_x - x > 4 * 6 * 3);
    gs_host_wheel(400);
    gs_host_frames(1);
    CHECK_EQUAL(FIELD_RIGHT - PADDLE_NORMAL_W, brick.paddle_x);
}

static void stuck_loops_get_nudged(void)
{
    fresh();
    empty_field(0);
    brick_set_cell(3, 2, 'r');
    Ball *ball = throw_ball(100, 100, 14, 1);
    brick.stall = 1000;
    ball->x = (FIELD_RIGHT - BALL_SIZE - 1) * 256;
    gs_host_frames(1);
    CHECK(ball->angle < 0);
    CHECK(ball->angle > -14);
    CHECK(brick.stall < 10);
}

static void same_input_gives_same_frames(void)
{
    uint32_t hashes[2];
    for (int run = 0; run < 2; run++) {
        fresh();
        gs_host_tap(GS_BTN_OK);
        gs_host_frames(3);
        gs_host_wheel(5);
        gs_host_tap(GS_BTN_OK);
        gs_host_frames(200);
        hashes[run] = screen_hash();
    }
    CHECK_EQUAL(hashes[0], hashes[1]);
}

static void pause_sleep_and_wake_repaint(void)
{
    fresh();
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(5);
    CHECK(!gs_host_power());
    gs_host_frames(2);
    CHECK(gs_paused());
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(3);
    CHECK(!gs_paused());
    uint32_t before = screen_hash();
    gs_host_sleep();
    gs_host_frames(5);
    gs_host_wake();
    gs_host_frames(4);
    CHECK(gs_paused());
    gs_host_tap(GS_BTN_OK);
    gs_host_frames(3);
    CHECK_EQUAL(before, screen_hash());
}

static void art_comes_from_the_card_with_a_fallback(void)
{
    copy_art(true);
    fresh();
    CHECK(brick.bg_ok);
    GsColor with_art = gs_host_pixel(20, 250);
    copy_art(false);
    FILE *file = fopen(art_path, "wb");
    fwrite("BKBG\x04\0\0\0garbage", 1, 15, file);
    fclose(file);
    fresh();
    CHECK(!brick.bg_ok);
    CHECK(gs_host_pixel(20, 250) != with_art);
    CHECK_EQUAL(GS_RGB(24, 20, 41), gs_host_pixel(60, 300));
    remove(art_path);
}

static const char *preview_dir;

static void out_path(char *path, size_t size, const char *name)
{
    snprintf(path, size, "%s/%s", preview_dir, name);
}

static void autopilot(int frames, bool shoot)
{
    for (int i = 0; i < frames; i++) {
        int target = -1;
        int lowest = -1;
        for (int b = 0; b < MAX_BALLS; b++) {
            const Ball *ball = &brick.balls[b];
            if (ball->live && !ball->stuck && ball->ydir > 0 && ball->y > lowest) {
                lowest = ball->y;
                target = ball->x / 256 + BALL_SIZE / 2;
            }
        }
        for (int c = 0; c < MAX_CAPSULES && (target < 0 || lowest < 200 * 256); c++) {
            if (brick.capsules[c].live) {
                target = brick.capsules[c].x + 8;
            }
        }
        if (target < 0) {
            target = 120;
        }
        int aim = target - (brick.paddle_x + brick.paddle_w / 2) + ((i / 90) % 3 - 1) * 7;
        int wheel = aim / 3;
        wheel = wheel > 6 ? 6 : wheel < -6 ? -6 : wheel;
        if (wheel != 0) {
            gs_host_wheel(wheel);
        }
        if ((brick.mode == MODE_SERVE || brick.balls[0].stuck) && i % 20 == 10) {
            gs_host_key(GS_BTN_OK, true);
            gs_host_frames(1);
            gs_host_key(GS_BTN_OK, false);
            continue;
        }
        if (shoot && i % 10 == 0) {
            gs_host_key(GS_BTN_UP, true);
            gs_host_frames(1);
            gs_host_key(GS_BTN_UP, false);
            continue;
        }
        gs_host_frames(1);
        if (brick.mode == MODE_LOST) {
            brick.lives = START_LIVES;
        }
    }
}

static void write_previews(void)
{
    char path[600];
    char name[64];
    copy_art(true);
    remove(save_path);
    Save save = {0};
    save.magic = BRICK_SAVE_MAGIC;
    save.unlocked = 12;
    save.best = 48250;
    FILE *file = fopen(save_path, "wb");
    fwrite(&save, 1, sizeof save, file);
    fclose(file);
    open_game();
    out_path(path, sizeof path, "title.gif");
    gs_host_gif_begin(path, 2);
    gs_host_frames(10);
    for (int i = 0; i < 11; i++) {
        gs_host_wheel(-1);
        gs_host_frames(6);
    }
    for (int i = 0; i < 4; i++) {
        gs_host_wheel(1);
        gs_host_frames(8);
    }
    gs_host_gif_end();
    out_path(path, sizeof path, "title.png");
    gs_host_png(path);
    for (int level = 0; level < LEVEL_COUNT; level++) {
        brick_begin(level);
        gs_host_frames(2);
        snprintf(name, sizeof name, "level_%02d.png", level + 1);
        out_path(path, sizeof path, name);
        gs_host_png(path);
    }
    static const int GIF_LEVELS[4] = {1, 3, 10, 19};
    for (int k = 0; k < 4; k++) {
        brick_begin(GIF_LEVELS[k]);
        snprintf(name, sizeof name, "play_level_%02d.gif", GIF_LEVELS[k] + 1);
        out_path(path, sizeof path, name);
        gs_host_gif_begin(path, 2);
        autopilot(420, false);
        gs_host_gif_end();
        snprintf(name, sizeof name, "play_level_%02d.png", GIF_LEVELS[k] + 1);
        out_path(path, sizeof path, name);
        gs_host_png(path);
    }
    brick_begin(6);
    out_path(path, sizeof path, "powerups.gif");
    gs_host_gif_begin(path, 2);
    autopilot(40, false);
    static const PowerType ORDER[6] = {POWER_WIDE, POWER_MULTI, POWER_LASER, POWER_SLOW, POWER_STICKY, POWER_LIFE};
    for (int k = 0; k < 6; k++) {
        brick_drop_capsule(ORDER[k], brick.paddle_x + 8, 200);
        autopilot(70, ORDER[k] == POWER_LASER);
        if (k == 2) {
            out_path(path, sizeof path, "laser.png");
            gs_host_png(path);
        }
        if (k == 1) {
            out_path(path, sizeof path, "multiball.png");
            gs_host_png(path);
        }
        out_path(path, sizeof path, "powerups.gif");
    }
    gs_host_gif_end();
    empty_field(4);
    brick_set_cell(3, 5, 'r');
    brick_set_cell(0, 0, '.');
    throw_ball(GRID_X + 3 * BRICK_W + 11, 150, 0, -1);
    gs_host_frames(14);
    out_path(path, sizeof path, "stage_clear.png");
    gs_host_png(path);
    brick_begin(2);
    brick.lives = 1;
    throw_ball(20, 280, 0, 1);
    brick.paddle_x = 200;
    gs_host_frames(20);
    out_path(path, sizeof path, "game_over.png");
    gs_host_png(path);
    remove(save_path);
    remove(art_path);
}

int main(void)
{
    snprintf(card, sizeof card, "/tmp/gs-test-brick-XXXXXX");
    if (mkdtemp(card) == NULL) {
        return 1;
    }
    char folder[512];
    snprintf(folder, sizeof folder, "%s/.echo", card);
    mkdir(folder, 0755);
    snprintf(folder, sizeof folder, "%s/.echo/games", card);
    mkdir(folder, 0755);
    snprintf(folder, sizeof folder, "%s/.echo/games/brick", card);
    mkdir(folder, 0755);
    snprintf(save_path, sizeof save_path, "%s/save.bin", folder);
    snprintf(art_path, sizeof art_path, "%s/bg.bin", folder);
    static const TestCase CASES[] = {
        TEST_CASE(title_shows_only_unlocked_levels),
        TEST_CASE(every_level_is_well_formed),
        TEST_CASE(ball_breaks_a_brick_and_bounces_back),
        TEST_CASE(side_hit_turns_the_ball_around),
        TEST_CASE(crates_take_two_hits_hard_cases_three_and_metal_none),
        TEST_CASE(fast_balls_never_tunnel),
        TEST_CASE(paddle_hit_position_sets_the_angle),
        TEST_CASE(power_ups_change_the_game),
        TEST_CASE(sticky_ball_leaves_on_its_own),
        TEST_CASE(clearing_a_level_unlocks_the_next),
        TEST_CASE(clearing_the_last_level_wins),
        TEST_CASE(losing_every_ball_ends_the_game_and_keeps_the_best),
        TEST_CASE(bad_saves_are_ignored),
        TEST_CASE(sound_toggle_is_remembered),
        TEST_CASE(play_redraws_only_what_moves),
        TEST_CASE(wheel_accelerates_the_paddle),
        TEST_CASE(stuck_loops_get_nudged),
        TEST_CASE(same_input_gives_same_frames),
        TEST_CASE(pause_sleep_and_wake_repaint),
        TEST_CASE(art_comes_from_the_card_with_a_fallback),
    };
    int failed = test_run_all(CASES, TEST_CASE_COUNT(CASES));
    preview_dir = getenv("BRICK_PREVIEW");
    if (failed == 0 && preview_dir != NULL && preview_dir[0] != '\0') {
        write_previews();
    }
    return failed;
}

#include <string.h>

#include "check.h"
#include "fonts/fonts.h"
#include "gc_internal.h"

static Color full[GC_W * GC_H];
static Color panel[GC_W * GC_H];
static Color tile[GC_W * GC_H];

static void boot(void)
{
    gc_boot(&FONT_INTER_REGULAR_12, &FONT_INTER_SEMIBOLD_16, 1);
    gc_title();
}

static void straight_track(int32_t speed_px)
{
    static const int16_t LINE[3][2] = {{-40, 160}, {120, 160}, {440, 160}};
    gc.track_count = 1;
    GcTrack *track = &gc.tracks[0];
    *track = (GcTrack){.last_color = GC_COLORS};
    CHECK(gc_sample_path(LINE, 3, 0, &track->count, &track->length));
    gc.mode = GC_PLAY;
    gc.colors = 4;
    gc.speed = (speed_px << GC_Q) / 60;
    gc.rush = gc.speed;
    gc.lives = 3;
}

static void place(const uint8_t *colors, const int32_t *gaps, int count, int32_t start_px)
{
    GcTrack *track = &gc.tracks[0];
    int32_t s = start_px << GC_Q;
    track->n = 0;
    for (int i = 0; i < count; i++) {
        s += gaps != NULL ? gaps[i] << GC_Q : 0;
        gc_track_insert(track, i, s, colors[i]);
        s += GC_D;
    }
    gc_track_place(track);
}

static void math_is_close(void)
{
    CHECK_EQUAL(0, gc_sin(0));
    CHECK(gc_sin(256) >= 16380 && gc_sin(256) <= 16388);
    CHECK(gc_cos(512) <= -16380);
    CHECK(gc_sin(128) > 11580 && gc_sin(128) < 11590);
    CHECK_EQUAL(100, gc_isqrt(10000));
    CHECK_EQUAL(99, gc_isqrt(9999));
}

static void path_samples_by_arc_length(void)
{
    static const int16_t LINE[2][2] = {{0, 100}, {200, 100}};
    GcTrack track = {0};
    CHECK(gc_sample_path(LINE, 2, 0, &track.count, &track.length));
    CHECK(track.length >= (196 << GC_Q) && track.length <= (200 << GC_Q));
    int32_t x;
    int32_t y;
    gc_path_point(&track, 100 << GC_Q, &x, &y);
    CHECK(x >= 99 * 16 && x <= 101 * 16);
    CHECK_EQUAL(100 * 16, y);
}

static void chain_spawns_touching_and_moves(void)
{
    boot();
    straight_track(30);
    gc.tracks[0].to_spawn = 6;
    for (int i = 0; i < 240; i++) {
        gc_track_step(&gc.tracks[0], gc.speed);
    }
    GcTrack *track = &gc.tracks[0];
    CHECK_EQUAL(6, track->n);
    CHECK_EQUAL(0, track->to_spawn);
    for (int i = 1; i < track->n; i++) {
        CHECK(gc_touching(track, i));
        CHECK(track->d[i].s - track->d[i - 1].s >= GC_D - 2);
    }
    CHECK(track->d[track->n - 1].s > (100 << GC_Q));
}

static void insertion_pushes_the_chain(void)
{
    boot();
    straight_track(0);
    static const uint8_t COLORS[4] = {0, 1, 2, 3};
    place(COLORS, NULL, 4, 40);
    GcTrack *track = &gc.tracks[0];
    int32_t front = track->d[3].s;
    gc_track_insert(track, 2, track->d[2].s, 1);
    for (int i = 0; i < 20; i++) {
        gc_track_step(track, 0);
    }
    CHECK_EQUAL(5, track->n);
    CHECK(track->d[4].s >= front + GC_D - 8);
    for (int i = 1; i < track->n; i++) {
        CHECK(gc_touching(track, i));
    }
}

static void three_in_a_row_pop_and_score(void)
{
    boot();
    straight_track(0);
    static const uint8_t COLORS[5] = {3, 2, 2, 1, 0};
    place(COLORS, NULL, 5, 40);
    GcTrack *track = &gc.tracks[0];
    gc_track_insert(track, 3, track->d[3].s, 2);
    track->d[3].flags = GC_FLAG_CHECK;
    int low = 0;
    CHECK_EQUAL(3, gc_track_run(track, 3, &low));
    CHECK_EQUAL(1, low);
    gc.tracks[0].to_spawn = 0;
    gc_step();
    CHECK_EQUAL(3, track->n);
    CHECK_EQUAL(30, gc.score);
    CHECK_EQUAL(1, gc.combo);
}

static void gap_closes_and_chains_a_combo(void)
{
    boot();
    straight_track(0);
    static const uint8_t COLORS[5] = {0, 2, 2, 2, 1};
    static const int32_t GAPS[5] = {0, 0, 40, 0, 0};
    place(COLORS, GAPS, 5, 30);
    GcTrack *track = &gc.tracks[0];
    track->to_spawn = 0;
    gc.combo = 1;
    for (int i = 0; i < 60 && track->n == 5; i++) {
        gc_step();
    }
    CHECK_EQUAL(2, track->n);
    CHECK_EQUAL(2, gc.combo);
    CHECK_EQUAL(60, gc.score);
}

static void different_colors_do_not_attract(void)
{
    boot();
    straight_track(0);
    static const uint8_t COLORS[4] = {0, 1, 2, 3};
    static const int32_t GAPS[4] = {0, 0, 40, 0};
    place(COLORS, GAPS, 4, 30);
    GcTrack *track = &gc.tracks[0];
    track->to_spawn = 0;
    int32_t before = track->d[2].s;
    for (int i = 0; i < 30; i++) {
        gc_step();
    }
    CHECK_EQUAL(before, track->d[2].s);
    CHECK(!gc_touching(track, 2));
}

static void shot_lands_in_the_chain(void)
{
    boot();
    straight_track(0);
    static const uint8_t COLORS[6] = {0, 1, 0, 1, 0, 1};
    place(COLORS, NULL, 6, 60);
    GcTrack *track = &gc.tracks[0];
    track->to_spawn = 0;
    gc.shooter_x = (int16_t)(track->d[3].x >> 4);
    gc.shooter_y = 260;
    gc.angle = 768;
    gc.aim_q8 = 768 << 8;
    gc.current = 3;
    gc.next = 3;
    gc_key(GC_KEY_FIRE);
    CHECK(gc.shots[0].live);
    for (int i = 0; i < 40 && track->n == 6; i++) {
        gc_step();
    }
    CHECK_EQUAL(7, track->n);
    bool found = false;
    for (int i = 0; i < track->n; i++) {
        found = found || track->d[i].color == 3;
    }
    CHECK(found);
}

static void swap_exchanges_current_and_next(void)
{
    boot();
    straight_track(0);
    gc.current = 1;
    gc.next = 2;
    gc_key(GC_KEY_SWAP);
    CHECK_EQUAL(2, gc.current);
    CHECK_EQUAL(1, gc.next);
}

static void powers_activate_when_popped(void)
{
    boot();
    straight_track(0);
    static const uint8_t COLORS[3] = {2, 2, 2};
    place(COLORS, NULL, 3, 60);
    GcTrack *track = &gc.tracks[0];
    track->to_spawn = 0;
    track->d[1].power = GC_POWER_SLOW;
    track->d[1].flags = GC_FLAG_CHECK;
    gc_step();
    CHECK(gc.slow > 0);
    boot();
    straight_track(0);
    static const uint8_t MIXED[7] = {1, 0, 2, 2, 2, 0, 1};
    place(MIXED, NULL, 7, 60);
    track->to_spawn = 0;
    track->d[3].power = GC_POWER_BOMB;
    track->d[3].flags = GC_FLAG_CHECK;
    gc_step();
    CHECK(track->n <= 2);
}

static void reverse_moves_the_chain_back(void)
{
    boot();
    straight_track(30);
    static const uint8_t COLORS[3] = {0, 1, 2};
    place(COLORS, NULL, 3, 100);
    GcTrack *track = &gc.tracks[0];
    track->to_spawn = 0;
    gc.reverse = 60;
    int32_t before = track->d[0].s;
    gc_step();
    CHECK(track->d[0].s < before);
}

static void reaching_the_hole_costs_a_life(void)
{
    boot();
    straight_track(60);
    static const uint8_t COLORS[3] = {0, 1, 2};
    GcTrack *track = &gc.tracks[0];
    place(COLORS, NULL, 3, (track->length >> GC_Q) - 50);
    track->to_spawn = 0;
    for (int i = 0; i < 400 && gc.mode != GC_INTRO; i++) {
        gc_step();
    }
    CHECK_EQUAL(GC_INTRO, gc.mode);
    CHECK_EQUAL(2, gc.lives);
}

static void clearing_the_chain_finishes_the_level(void)
{
    boot();
    gc_start_level(0);
    gc.mode = GC_PLAY;
    for (int t = 0; t < gc.track_count; t++) {
        gc.tracks[t].n = 0;
        gc.tracks[t].to_spawn = 0;
    }
    gc_step();
    CHECK_EQUAL(GC_CLEAR, gc.mode);
    for (int i = 0; i < 200 && gc.mode == GC_CLEAR; i++) {
        gc_step();
    }
    CHECK_EQUAL(GC_INTRO, gc.mode);
    CHECK_EQUAL(1, gc.level);
    CHECK_EQUAL(2, gc.unlocked);
    CHECK(gc.save_dirty);
}

static void save_round_trips(void)
{
    boot();
    gc.best = 123456;
    gc.unlocked = 7;
    gc.start_level = 4;
    gc.sound_on = false;
    uint8_t bytes[GC_SAVE_BYTES];
    gc_save(bytes);
    boot();
    gc_load_save(bytes, GC_SAVE_BYTES);
    CHECK_EQUAL(123456, gc.best);
    CHECK_EQUAL(7, gc.unlocked);
    CHECK_EQUAL(4, gc.start_level);
    CHECK(!gc.sound_on);
    bytes[5] ^= 0x10;
    boot();
    gc_load_save(bytes, GC_SAVE_BYTES);
    CHECK_EQUAL(0, gc.best);
}

static void pause_menu_resumes_and_quits(void)
{
    boot();
    gc_start_level(0);
    gc.mode = GC_PLAY;
    gc_key(GC_KEY_BACK);
    CHECK_EQUAL(GC_PAUSE, gc.mode);
    gc_key(GC_KEY_FIRE);
    CHECK_EQUAL(GC_PLAY, gc.mode);
    gc_key(GC_KEY_BACK);
    gc_wheel(-1, 16);
    CHECK_EQUAL(5, gc.menu);
    gc_key(GC_KEY_FIRE);
    CHECK(gc.exit_requested);
    boot();
    gc_start_level(0);
    gc.mode = GC_PLAY;
    gc_key(GC_KEY_BACK);
    gc_key(GC_KEY_BACK);
    CHECK(gc.exit_requested);
}

static void turn_wheel(int counts, int per_frame, uint32_t frame_ms)
{
    int step = counts > 0 ? per_frame : -per_frame;
    for (int done = 0; done != counts; done += step) {
        gc_wheel(step, frame_ms);
    }
}

static void one_wheel_turn_is_one_arm_turn(void)
{
    boot();
    gc_start_level(0);
    gc.mode = GC_PLAY;
    int32_t start = gc_aim();
    turn_wheel(GC_WHEEL_COUNTS_PER_TURN, 1, 100);
    CHECK_EQUAL(start, gc_aim());
    turn_wheel(GC_WHEEL_COUNTS_PER_TURN / 4, 1, 100);
    CHECK_EQUAL((start + 256) & 1023, gc_aim());
    turn_wheel(-GC_WHEEL_COUNTS_PER_TURN / 2, 1, 100);
    CHECK_EQUAL((start - 256) & 1023, gc_aim());
}

static void slow_nudges_are_finer_and_fast_spins_reach_further(void)
{
    boot();
    gc_start_level(0);
    gc.mode = GC_PLAY;
    CHECK_EQUAL(256, gc_aim_gain(1, 100, 0));
    CHECK_EQUAL(128, gc_aim_gain(1, 16, 400));
    CHECK_EQUAL(256, gc_aim_gain(1, 16, 300));
    CHECK_EQUAL(320, gc_aim_gain(2, 16, 0));
    gc.aim_fast = true;
    CHECK_EQUAL(512, gc_aim_gain(1, 100, 0));
    int32_t start = gc_aim();
    turn_wheel(GC_WHEEL_COUNTS_PER_TURN / 2, 1, 100);
    CHECK_EQUAL(start, gc_aim());
    gc.aim_fast = false;
    gc_wheel(0, 450);
    gc_wheel(1, 16);
    CHECK_EQUAL((start + 13) & 1023, gc_aim());
}

static void the_arm_catches_up_within_a_few_steps(void)
{
    boot();
    gc_start_level(0);
    gc.mode = GC_PLAY;
    gc.angle = gc_aim();
    gc_wheel(3, 100);
    CHECK(gc.angle != gc_aim());
    for (int i = 0; i < 4; i++) {
        gc_step();
    }
    CHECK_EQUAL(gc_aim(), gc.angle);
    gc_wheel(-GC_WHEEL_COUNTS_PER_TURN / 2 + 1, 100);
    int32_t before = gc.angle;
    gc_step();
    int32_t delta = ((gc_aim() - before + 512) & 1023) - 512;
    int32_t left = ((gc_aim() - gc.angle + 512) & 1023) - 512;
    CHECK(left * 3 <= delta || -left * 3 <= -delta);
}

static int guide_dots(uint8_t guide, uint16_t laser)
{
    boot();
    gc_start_level(0);
    gc.mode = GC_PLAY;
    for (int t = 0; t < gc.track_count; t++) {
        gc.tracks[t].n = 0;
        gc.tracks[t].to_spawn = 0;
    }
    gc.guide = guide;
    gc.aim = laser;
    gc.aim_q8 = 768 << 8;
    gc.angle = 768;
    gc_collect_dirty();
    gc.dirty_count = 0;
    return gc.dot_count;
}

static void the_aim_guide_follows_its_setting(void)
{
    CHECK_EQUAL(0, guide_dots(GC_GUIDE_OFF, 0));
    int shorter = guide_dots(GC_GUIDE_SHORT, 0);
    int longest = guide_dots(GC_GUIDE_FULL, 0);
    CHECK(shorter >= 5 && shorter <= 8);
    CHECK(longest > shorter);
    CHECK_EQUAL(longest, guide_dots(GC_GUIDE_OFF, 200));
    boot();
    CHECK_EQUAL(GC_GUIDE_SHORT, gc.guide);
    gc_start_level(0);
    gc.mode = GC_PLAY;
    gc_key(GC_KEY_BACK);
    gc.menu = 4;
    gc_key(GC_KEY_FIRE);
    CHECK_EQUAL(GC_GUIDE_FULL, gc.guide);
    gc_key(GC_KEY_FIRE);
    CHECK_EQUAL(GC_GUIDE_OFF, gc.guide);
    gc.menu = 3;
    gc_key(GC_KEY_FIRE);
    CHECK(gc.aim_fast);
    CHECK(gc.save_dirty);
}

static void aim_settings_are_saved_and_old_saves_still_load(void)
{
    boot();
    gc.guide = GC_GUIDE_FULL;
    gc.aim_fast = true;
    gc.best = 777;
    uint8_t bytes[GC_SAVE_BYTES];
    gc_save(bytes);
    CHECK_EQUAL(GC_SAVE_VERSION, bytes[12]);
    boot();
    gc_load_save(bytes, GC_SAVE_BYTES);
    CHECK_EQUAL(GC_GUIDE_FULL, gc.guide);
    CHECK(gc.aim_fast);
    CHECK_EQUAL(777, gc.best);
    bytes[12] = 0;
    bytes[13] = 0;
    bytes[14] = 0;
    uint32_t sum = 0;
    for (int i = 0; i < GC_SAVE_BYTES - 1; i++) {
        sum += bytes[i];
    }
    bytes[GC_SAVE_BYTES - 1] = (uint8_t)sum;
    boot();
    gc_load_save(bytes, GC_SAVE_BYTES);
    CHECK_EQUAL(777, gc.best);
    CHECK_EQUAL(GC_GUIDE_SHORT, gc.guide);
    CHECK(!gc.aim_fast);
}

static void every_builtin_level_samples(void)
{
    for (uint8_t level = 0; level < GC_BUILTIN_LEVELS; level++) {
        boot();
        gc_start_level(level);
        CHECK(gc.track_count >= 1);
        CHECK(gc_bg_valid());
        for (int t = 0; t < gc.track_count; t++) {
            CHECK(gc.tracks[t].length > (400 << GC_Q));
        }
    }
}

static int render_mismatch(void)
{
    int count = gc_collect_dirty();
    for (int i = 0; i < count; i++) {
        GcBox box = gc.dirty[i];
        gc_render(tile, box);
        for (int y = 0; y < box.h; y++) {
            memcpy(&panel[(box.y + y) * GC_W + box.x], &tile[y * box.w], (size_t)box.w * sizeof(Color));
        }
    }
    gc.dirty_count = 0;
    gc_render(full, (GcBox){0, 0, GC_W, GC_H});
    int wrong = 0;
    for (int i = 0; i < GC_W * GC_H; i++) {
        wrong += panel[i] != full[i];
    }
    memcpy(panel, full, sizeof panel);
    return wrong;
}

static void incremental_frames_match_full_redraws(void)
{
    boot();
    gc_start_level(4);
    int wrong = 0;
    for (int frame = 0; frame < 400; frame++) {
        if (gc.mode == GC_PLAY && frame % 9 == 0) {
            gc_wheel(frame % 2 == 0 ? 7 : -5, 16);
            gc_key(GC_KEY_FIRE);
        }
        gc_step();
        gc_step();
        wrong += render_mismatch() != 0;
    }
    CHECK_EQUAL(0, wrong);
}

static void background_strips_match_decoded_rows(void)
{
    boot();
    gc_start_level(2);
    static Color strip[GC_W * 34];
    uint8_t line[GC_W];
    int wrong = 0;
    for (int shift = 0; shift <= 60; shift += 60) {
        for (int top = 0; top < GC_H; top += 34) {
            int height = GC_H - top < 34 ? GC_H - top : 34;
            Canvas base = canvas_make(strip, (Rect){0, top, GC_W, height});
            Canvas canvas = canvas_shifted(&base, shift, (Rect){0, 0, GC_W, GC_H});
            gc_draw_bg(&canvas);
            for (int y = top; y < top + height; y++) {
                for (int band = y & ~(GC_BG_BAND - 1); band <= y; band++) {
                    gc_bg_row(band, GC_W, line);
                }
                for (int x = shift; x < GC_W; x++) {
                    wrong += strip[(y - top) * GC_W + x] != gc_bg_palette()[line[x - shift]];
                }
            }
        }
    }
    CHECK_EQUAL(0, wrong);
}

static void sounds_decay_to_silence(void)
{
    boot();
    gc_sfx(GC_SFX_POP, 3);
    int32_t peak = 0;
    int samples = 0;
    while (samples < 44100) {
        int32_t value = gc_sound_sample();
        peak = value > peak ? value : peak;
        samples++;
        if (!gc.voices[0].live && !gc.voices[1].live) {
            break;
        }
    }
    CHECK(peak > 1000);
    CHECK(samples < 44100);
    gc.sound_on = false;
    gc_sfx(GC_SFX_POP, 0);
    CHECK_EQUAL(0, gc_sound_sample());
}

static uint8_t blob[4096];

static bool read_blob(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    (void)context;
    memcpy(buffer, blob + offset, length);
    return true;
}

static void put32(uint8_t *at, uint32_t value)
{
    for (int i = 0; i < 4; i++) {
        at[i] = (uint8_t)(value >> (8 * i));
    }
}

static void asset_levels_override_builtins(void)
{
    boot();
    GcLevel level;
    gc_builtin_level(2, &level);
    memcpy(level.name, "Test Groove", 12);
    level.colors = 5;
    memset(blob, 0, sizeof blob);
    memcpy(blob, "GCA1", 4);
    put32(blob + 4, 1);
    memcpy(blob + 8, "LEVL", 4);
    put32(blob + 12, 20);
    put32(blob + 16, 4 + sizeof level);
    put32(blob + 20, 1);
    memcpy(blob + 24, &level, sizeof level);
    CHECK(gc_use_assets((GcReader){read_blob, NULL, 24 + (uint32_t)sizeof level}));
    CHECK_EQUAL(1, gc.asset_levels);
    gc_start_level(0);
    CHECK(strcmp(gc.def.name, "Test Groove") == 0);
    CHECK_EQUAL(5, gc.colors);
    gc_start_level(1);
    CHECK_EQUAL(6, gc.colors);
}

static const TestCase CASES[] = {
    TEST_CASE(math_is_close),
    TEST_CASE(path_samples_by_arc_length),
    TEST_CASE(chain_spawns_touching_and_moves),
    TEST_CASE(insertion_pushes_the_chain),
    TEST_CASE(three_in_a_row_pop_and_score),
    TEST_CASE(gap_closes_and_chains_a_combo),
    TEST_CASE(different_colors_do_not_attract),
    TEST_CASE(shot_lands_in_the_chain),
    TEST_CASE(swap_exchanges_current_and_next),
    TEST_CASE(powers_activate_when_popped),
    TEST_CASE(reverse_moves_the_chain_back),
    TEST_CASE(reaching_the_hole_costs_a_life),
    TEST_CASE(clearing_the_chain_finishes_the_level),
    TEST_CASE(save_round_trips),
    TEST_CASE(pause_menu_resumes_and_quits),
    TEST_CASE(one_wheel_turn_is_one_arm_turn),
    TEST_CASE(slow_nudges_are_finer_and_fast_spins_reach_further),
    TEST_CASE(the_arm_catches_up_within_a_few_steps),
    TEST_CASE(the_aim_guide_follows_its_setting),
    TEST_CASE(aim_settings_are_saved_and_old_saves_still_load),
    TEST_CASE(every_builtin_level_samples),
    TEST_CASE(incremental_frames_match_full_redraws),
    TEST_CASE(background_strips_match_decoded_rows),
    TEST_CASE(sounds_decay_to_silence),
    TEST_CASE(asset_levels_override_builtins),
};

int main(void)
{
    return test_run_all(CASES, TEST_CASE_COUNT(CASES));
}

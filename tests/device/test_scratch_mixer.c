#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "device/scratch_mixer.h"

enum {
    RATE = 44100,
    SAMPLE_RATE = 22050,
    SAMPLE_FRAMES = 11025,
    RING_FRAMES = 2048,
    MS = RATE / 1000,
    TRACE_MS = 4000
};

static uint32_t words[SAMPLE_FRAMES / 2 + 1];
static uint32_t ring[RING_FRAMES * 2];
static int16_t trace[TRACE_MS * MS];

static void fill_tone_sample(void)
{
    for (uint32_t i = 0; i < SAMPLE_FRAMES; i += 2) {
        int16_t low = (int16_t)((i % 50) * 400 - 10000);
        int16_t high = (int16_t)(((i + 1) % 50) * 400 - 10000);
        words[i / 2] = (uint32_t)(uint16_t)low | ((uint32_t)(uint16_t)high << 16);
    }
}

static void clear_ring(uint32_t value)
{
    for (uint32_t i = 0; i < RING_FRAMES * 2; i++) {
        ring[i] = value;
    }
}

static ScratchMixer make_mixer(bool motor)
{
    ScratchMixer mixer;
    scratch_mixer_init(&mixer);
    scratch_mixer_set_rate(&mixer, RATE);
    fill_tone_sample();
    CHECK(scratch_mixer_add_sample(&mixer, words, SAMPLE_FRAMES, SAMPLE_RATE));
    scratch_mixer_set_motor(&mixer, motor);
    return mixer;
}

static bool ring_untouched(uint32_t value)
{
    for (uint32_t i = 0; i < RING_FRAMES * 2; i++) {
        if (ring[i] != value) {
            return false;
        }
    }
    return true;
}

static int64_t frame_of(const ScratchMixer *mixer)
{
    return mixer->position >> 16;
}

static void run_ms(ScratchMixer *mixer, uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        scratch_mixer_render(mixer, ring, RING_FRAMES, 0, MS);
    }
}

static void closed_cut_leaves_the_music_alone(void)
{
    ScratchMixer mixer = make_mixer(true);
    clear_ring(0x12345600u);
    scratch_mixer_set_wheel(&mixer, 5);
    scratch_mixer_render(&mixer, ring, RING_FRAMES, 100, 1500);
    CHECK(ring_untouched(0x12345600u));
}

static void the_motor_starts_quickly_and_plays_at_unit_speed(void)
{
    ScratchMixer mixer = make_mixer(true);
    int32_t unit = scratch_mixer_unit_speed(&mixer);
    CHECK_EQUAL(32768, unit);
    run_ms(&mixer, SCRATCH_START_MS + 20);
    CHECK(mixer.velocity > unit * 98 / 100);
    int64_t before = frame_of(&mixer);
    run_ms(&mixer, 100);
    int64_t moved = frame_of(&mixer) - before;
    CHECK(moved > SAMPLE_RATE / 10 * 99 / 100 && moved < SAMPLE_RATE / 10 * 101 / 100);
}

static void the_record_loops_with_a_pause_between_plays(void)
{
    ScratchMixer mixer = make_mixer(true);
    scratch_mixer_cut(&mixer, true);
    clear_ring(0);
    uint32_t total = 2 * (SAMPLE_FRAMES + SAMPLE_RATE * SCRATCH_PAUSE_MS / 1000) * 2 + RATE;
    uint32_t loud = 0;
    uint32_t silent_run = 0;
    uint32_t longest_silence = 0;
    uint32_t restarts = 0;
    int64_t last = 0;
    for (uint32_t done = 0; done < total; done += MS) {
        clear_ring(0);
        scratch_mixer_render(&mixer, ring, RING_FRAMES, 0, MS);
        if (frame_of(&mixer) < last) {
            restarts++;
        }
        last = frame_of(&mixer);
        int32_t peak = 0;
        for (uint32_t i = 0; i < MS; i++) {
            int32_t value = (int32_t)ring[i * 2] >> 8;
            peak = abs(value) > peak ? abs(value) : peak;
        }
        if (peak > 256 * 200) {
            loud++;
            silent_run = 0;
        } else if (++silent_run > longest_silence) {
            longest_silence = silent_run;
        }
    }
    CHECK(restarts >= 2);
    CHECK(longest_silence >= SCRATCH_PAUSE_MS - 30 && longest_silence <= SCRATCH_PAUSE_MS + 30);
    CHECK(loud > 2 * 450);
}

static void slow_drag_between_detents_stays_continuous(void)
{
    ScratchMixer mixer = make_mixer(false);
    int32_t wheel = 0;
    uint32_t moving = 0;
    int32_t lowest = INT32_MAX;
    int32_t highest = 0;
    for (uint32_t ms = 0; ms < 1500; ms++) {
        if (ms % 100 == 0) {
            scratch_mixer_set_wheel(&mixer, ++wheel);
        }
        scratch_mixer_skip(&mixer, MS);
        if (ms >= 300) {
            lowest = mixer.velocity < lowest ? mixer.velocity : lowest;
            highest = mixer.velocity > highest ? mixer.velocity : highest;
            moving += mixer.velocity > 0 ? 1u : 0u;
        }
    }
    int32_t expected = (int32_t)((int64_t)SAMPLE_RATE * SCRATCH_STEP_MS / 1000 * 65536 / (RATE / 10));
    CHECK_EQUAL(1200u, moving);
    CHECK(lowest > expected * 6 / 10);
    CHECK(highest < expected * 14 / 10);
}

static void a_held_record_stops_and_the_motor_takes_it_back(void)
{
    ScratchMixer mixer = make_mixer(true);
    int32_t unit = scratch_mixer_unit_speed(&mixer);
    run_ms(&mixer, 300);
    scratch_mixer_set_wheel(&mixer, -1);
    run_ms(&mixer, 30);
    CHECK(mixer.held);
    CHECK(mixer.velocity < 0);
    run_ms(&mixer, SCRATCH_GRAB_RELEASE_MS - 60);
    CHECK(mixer.held);
    CHECK(abs(mixer.velocity) < unit / 20);
    run_ms(&mixer, 40);
    CHECK(!mixer.held);
    run_ms(&mixer, SCRATCH_START_MS + 30);
    CHECK(mixer.velocity > unit * 95 / 100);
}

static void the_stop_button_brakes_like_a_deck(void)
{
    ScratchMixer mixer = make_mixer(true);
    int32_t unit = scratch_mixer_unit_speed(&mixer);
    run_ms(&mixer, 300);
    scratch_mixer_set_motor(&mixer, false);
    run_ms(&mixer, SCRATCH_STOP_MS / 2);
    CHECK(mixer.velocity > unit / 3 && mixer.velocity < unit * 2 / 3);
    run_ms(&mixer, SCRATCH_STOP_MS / 2 + 20);
    CHECK_EQUAL(0, mixer.velocity);
    int64_t parked = mixer.position;
    run_ms(&mixer, 200);
    CHECK(mixer.position == parked);
}

static void a_quick_flick_back_and_forth_follows_the_hand(void)
{
    ScratchMixer mixer = make_mixer(false);
    int32_t unit = scratch_mixer_unit_speed(&mixer);
    int32_t wheel = 0;
    for (int i = 0; i < 6; i++) {
        scratch_mixer_set_wheel(&mixer, ++wheel);
        run_ms(&mixer, 25);
    }
    CHECK(mixer.velocity > unit);
    int64_t far = mixer.travel;
    for (int i = 0; i < 6; i++) {
        scratch_mixer_set_wheel(&mixer, --wheel);
        run_ms(&mixer, 25);
    }
    CHECK(mixer.velocity < -unit);
    run_ms(&mixer, 150);
    int64_t step = (int64_t)SAMPLE_RATE * SCRATCH_STEP_MS / 1000 << 16;
    CHECK(mixer.travel < far - 4 * step);
    CHECK(mixer.travel > -3 * step && mixer.travel < 0);
    CHECK_EQUAL(0, mixer.velocity);
}

static void split_calls_render_the_same_audio(void)
{
    static uint32_t whole[RING_FRAMES * 2];
    ScratchMixer first = make_mixer(true);
    ScratchMixer second = make_mixer(true);
    scratch_mixer_cut(&first, true);
    scratch_mixer_cut(&second, true);
    clear_ring(0);
    scratch_mixer_set_wheel(&first, 3);
    scratch_mixer_render(&first, ring, RING_FRAMES, 0, RING_FRAMES);
    memcpy(whole, ring, sizeof ring);
    clear_ring(0);
    scratch_mixer_set_wheel(&second, 3);
    uint32_t at = 0;
    uint32_t sizes[] = {1, 7, 44, 13, 300, 90, 2};
    for (uint32_t i = 0; at < RING_FRAMES; i = (i + 1) % 7) {
        uint32_t count = sizes[i] < RING_FRAMES - at ? sizes[i] : RING_FRAMES - at;
        scratch_mixer_render(&second, ring, RING_FRAMES, at, count);
        at += count;
    }
    CHECK(memcmp(whole, ring, sizeof ring) == 0);
}

static void open_cut_ramps_instead_of_clicking(void)
{
    ScratchMixer mixer = make_mixer(true);
    clear_ring(0);
    run_ms(&mixer, 200);
    scratch_mixer_cut(&mixer, true);
    scratch_mixer_render(&mixer, ring, RING_FRAMES, 0, 20);
    CHECK(mixer.gain > 0);
    CHECK(mixer.gain < SCRATCH_UNITY);
    int32_t first = (int32_t)ring[0] >> 8;
    CHECK(first > -51200 && first < 51200);
    scratch_mixer_render(&mixer, ring, RING_FRAMES, 200, 200);
    CHECK_EQUAL(SCRATCH_UNITY, mixer.gain);
    scratch_mixer_cut(&mixer, false);
    scratch_mixer_render(&mixer, ring, RING_FRAMES, 400, 10);
    CHECK(mixer.gain > 0);
    scratch_mixer_render(&mixer, ring, RING_FRAMES, 410, 200);
    CHECK_EQUAL(0, mixer.gain);
}

static void cue_fades_out_jumps_to_the_start_and_keeps_spinning(void)
{
    ScratchMixer mixer = make_mixer(true);
    clear_ring(0);
    scratch_mixer_cut(&mixer, true);
    run_ms(&mixer, 300);
    CHECK(frame_of(&mixer) > 3000);
    scratch_mixer_cue(&mixer);
    scratch_mixer_render(&mixer, ring, RING_FRAMES, 0, 100);
    CHECK(!mixer.cue_pending);
    CHECK(frame_of(&mixer) < 60);
    run_ms(&mixer, 10);
    CHECK_EQUAL(SCRATCH_UNITY, mixer.gain);
    CHECK(frame_of(&mixer) > 200);
}

static void mixing_saturates_at_full_scale(void)
{
    ScratchMixer mixer = make_mixer(true);
    clear_ring(0x7FFFFF00u);
    scratch_mixer_cut(&mixer, true);
    for (int i = 0; i < 40; i++) {
        scratch_mixer_render(&mixer, ring, RING_FRAMES, (uint32_t)i * MS, MS);
    }
    for (uint32_t i = 0; i < RING_FRAMES * 2; i++) {
        CHECK_EQUAL(0u, ring[i] & 0xFFu);
        CHECK((int32_t)ring[i] >= 0);
    }
}

static void select_switches_sample_at_the_cue(void)
{
    ScratchMixer mixer = make_mixer(true);
    CHECK(scratch_mixer_add_sample(&mixer, words, SAMPLE_FRAMES / 2, RATE / 2));
    scratch_mixer_select(&mixer, 1);
    scratch_mixer_select(&mixer, 7);
    scratch_mixer_render(&mixer, ring, RING_FRAMES, 0, 10);
    CHECK_EQUAL(1u, mixer.slot);
    CHECK(!mixer.cue_pending);
}

static void write_le(FILE *file, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; i++) {
        fputc((int)(value >> (8 * i)) & 0xFF, file);
    }
}

static void save_wav(const char *name, uint32_t frames)
{
    const char *directory = getenv("SCRATCH_WAV_DIR");
    if (directory == NULL) {
        return;
    }
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.wav", directory, name);
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return;
    }
    fwrite("RIFF", 1, 4, file);
    write_le(file, 36 + frames * 2, 4);
    fwrite("WAVEfmt ", 1, 8, file);
    write_le(file, 16, 4);
    write_le(file, 1, 2);
    write_le(file, 1, 2);
    write_le(file, RATE, 4);
    write_le(file, RATE * 2, 4);
    write_le(file, 2, 2);
    write_le(file, 16, 2);
    fwrite("data", 1, 4, file);
    write_le(file, frames * 2, 4);
    fwrite(trace, 2, frames, file);
    fclose(file);
}

static void a_whole_session_has_no_gaps_while_the_record_moves(void)
{
    ScratchMixer mixer = make_mixer(true);
    scratch_mixer_cut(&mixer, true);
    int32_t wheel = 0;
    uint32_t gaps = 0;
    for (uint32_t ms = 0; ms < TRACE_MS; ms++) {
        bool dragging = ms >= 1200 && ms < 2400;
        uint32_t phase = (ms - 1200) % 400;
        if (dragging && phase % (phase < 200 ? 40 : 25) == 0) {
            wheel += phase < 200 ? 1 : -1;
        }
        if (ms == 3000) {
            scratch_mixer_set_motor(&mixer, false);
        }
        scratch_mixer_set_wheel(&mixer, wheel);
        clear_ring(0);
        int32_t before = mixer.velocity;
        scratch_mixer_render(&mixer, ring, RING_FRAMES, 0, MS);
        int32_t peak = 0;
        for (uint32_t i = 0; i < MS; i++) {
            int32_t value = (int32_t)ring[i * 2] >> 8;
            trace[ms * MS + i] = (int16_t)(value >> 8);
            peak = abs(value) > peak ? abs(value) : peak;
        }
        bool in_sample = frame_of(&mixer) > 200 && frame_of(&mixer) < SAMPLE_FRAMES - 200;
        bool moving = abs(before) > 4000 && abs(mixer.velocity) > 4000;
        if (in_sample && moving && peak < 64) {
            gaps++;
        }
    }
    CHECK_EQUAL(0u, gaps);
    save_wav("scratch-test-tone", TRACE_MS * MS);
}

static int32_t loudest_after(int32_t level, uint32_t music)
{
    ScratchMixer mixer = make_mixer(true);
    mixer.level = level;
    scratch_mixer_cut(&mixer, true);
    run_ms(&mixer, 100);
    clear_ring(music);
    scratch_mixer_render(&mixer, ring, RING_FRAMES, 0, RING_FRAMES);
    int32_t loudest = 0;
    for (uint32_t i = 0; i < RING_FRAMES * 2; i++) {
        int32_t value = abs((int32_t)ring[i] >> 8);
        loudest = value > loudest ? value : loudest;
    }
    return loudest;
}

static void full_level_is_twice_unity_and_soft_limited(void)
{
    int32_t unity = loudest_after(SCRATCH_UNITY, 0);
    int32_t full = loudest_after(2 * SCRATCH_UNITY, 0);
    CHECK(full > unity * 19 / 10);
    int32_t over_music = loudest_after(2 * SCRATCH_UNITY, 0x60000000u);
    CHECK(over_music > SCRATCH_KNEE && over_music < 8388607);
}

static void the_silent_bed_clears_ahead_without_touching_mixed_frames(void)
{
    clear_ring(0x12345678u);
    uint32_t produced = 100;
    uint32_t ahead = RING_FRAMES - RING_FRAMES / SCRATCH_BED_MARGIN;
    CHECK_EQUAL(ahead, scratch_bed_clear(ring, RING_FRAMES, 5000, &produced));
    CHECK_EQUAL(5000u + ahead, produced);
    uint32_t zeros = 0;
    for (uint32_t i = 0; i < RING_FRAMES * 2; i++) {
        zeros += ring[i] == 0;
    }
    CHECK_EQUAL(ahead * 2, zeros);
    ring[(5000 + ahead - 1) % RING_FRAMES * 2] = 7;
    CHECK_EQUAL(ahead, scratch_bed_clear(ring, RING_FRAMES, 5010, &produced));
    CHECK_EQUAL(7u, ring[(5000 + ahead - 1) % RING_FRAMES * 2]);
    CHECK_EQUAL(0u, ring[(5000 + ahead) % RING_FRAMES * 2 + 1]);
}

static void a_click_mixes_once_inside_the_room_and_saturates(void)
{
    clear_ring(0);
    scratch_click_mix(ring, RING_FRAMES, RING_FRAMES - 4, 1000, 44100);
    uint32_t touched = 0;
    for (uint32_t i = 0; i < RING_FRAMES * 2; i++) {
        touched += ring[i] != 0;
    }
    CHECK(touched > 100 && touched <= 140);
    CHECK_EQUAL(ring[2], ring[3]);
    clear_ring(0);
    scratch_click_mix(ring, RING_FRAMES, 0, 10, 44100);
    CHECK_EQUAL(0u, ring[2]);
    clear_ring(0x7FFFFF00u);
    scratch_click_mix(ring, RING_FRAMES, 0, 1000, 192000);
    for (uint32_t i = 0; i < 200; i++) {
        CHECK((int32_t)ring[i] >= 0x50000000);
    }
}

static void a_bed_session_plays_the_record_and_never_stale_frames(void)
{
    enum { BED_FRAMES = 1024, GUARD = RATE / 333, LEAD = RATE / 166 };
    fill_tone_sample();
    clear_ring(0x7FFF0000u);
    ScratchMixer mixer = make_mixer(true);
    scratch_mixer_cut(&mixer, true);
    uint32_t consumed = 777;
    uint32_t produced = consumed;
    uint32_t mixed_until = consumed;
    uint32_t loud = 0;
    for (uint32_t ms = 0; ms < 1000; ms++) {
        uint32_t buffered = scratch_bed_clear(ring, BED_FRAMES, consumed, &produced);
        uint32_t from = consumed + GUARD > mixed_until ? consumed + GUARD : mixed_until;
        uint32_t to = consumed + (buffered < GUARD + LEAD ? buffered : GUARD + LEAD);
        if (to > from) {
            scratch_mixer_render(&mixer, ring, BED_FRAMES, from % BED_FRAMES, to - from);
            mixed_until = to;
        }
        int32_t peak = 0;
        for (uint32_t i = consumed; i < consumed + MS; i++) {
            CHECK(ring[i % BED_FRAMES * 2] != 0x7FFF0000u);
            int32_t value = (int32_t)ring[i % BED_FRAMES * 2] >> 8;
            peak = abs(value) > peak ? abs(value) : peak;
        }
        loud += peak > 256 * 200;
        consumed += MS;
    }
    CHECK(loud > 250);
}

static void a_quick_release_restarts_the_record_sooner_than_before(void)
{
    ScratchMixer mixer = make_mixer(true);
    int32_t unit = scratch_mixer_unit_speed(&mixer);
    run_ms(&mixer, 300);
    int32_t wheel = 0;
    for (int i = 0; i < 12; i++) {
        scratch_mixer_set_wheel(&mixer, wheel += i % 4 < 2 ? 1 : -1);
        run_ms(&mixer, 25);
    }
    uint32_t waited = 25;
    while (mixer.velocity < unit / 2 && waited < 1000) {
        run_ms(&mixer, 1);
        waited++;
    }
    CHECK(waited <= SCRATCH_RELEASE_MIN_MS + SCRATCH_START_MS);
}

static void a_slow_drag_glides_between_detents(void)
{
    ScratchMixer mixer = make_mixer(true);
    int32_t unit = scratch_mixer_unit_speed(&mixer);
    run_ms(&mixer, 300);
    static const uint32_t gaps[] = {260, 300, 210, 260, 300, 210, 260, 300};
    uint32_t still = 0;
    uint32_t forward = 0;
    uint32_t released = 0;
    uint32_t watched = 0;
    for (int i = 0; i < 9; i++) {
        scratch_mixer_set_wheel(&mixer, -1 - i);
        uint32_t gap = i < 8 ? gaps[i] : 0;
        for (uint32_t ms = 0; ms < gap; ms++) {
            run_ms(&mixer, 1);
            if (i >= 2) {
                watched++;
                still += abs(mixer.velocity) < unit / 20 ? 1u : 0u;
                forward += mixer.velocity > unit / 50 ? 1u : 0u;
                released += mixer.held ? 0u : 1u;
            }
        }
    }
    CHECK(still * 20 < watched);
    CHECK_EQUAL(0u, forward);
    CHECK_EQUAL(0u, released);
}

static void tuning_text_sets_clamps_and_ignores_the_rest(void)
{
    static const char text[] =
        "# commento\n step_ms = 30\nfollower_ms=12 # in linea\nrelease_factor=1,5\r\n"
        "spinup_ms=99999\nloop_pause_ms=abc\ngain_pct=150\nunknown=3\nrelease_min_ms=300\n"
        "release_max_ms=100\nstep_ms";
    ScratchTuning tuning = scratch_tuning_defaults();
    ScratchTuningReader reader = {0};
    for (uint32_t i = 0; i < sizeof text - 1; i += 7) {
        uint32_t left = sizeof text - 1 - i;
        scratch_tuning_read(&tuning, &reader, text + i, left < 7 ? left : 7);
    }
    scratch_tuning_finish(&tuning, &reader);
    CHECK_EQUAL(30u, tuning.step_ms);
    CHECK_EQUAL(12u, tuning.correct_ms);
    CHECK_EQUAL(15u, tuning.release_tenths);
    CHECK_EQUAL(2000u, tuning.start_ms);
    CHECK_EQUAL((uint32_t)SCRATCH_PAUSE_MS, tuning.pause_ms);
    CHECK_EQUAL(150u, tuning.gain_percent);
    CHECK_EQUAL(300u, tuning.release_min_ms);
    CHECK_EQUAL(300u, tuning.release_max_ms);
}

static void tuned_step_and_pause_reach_the_samples(void)
{
    ScratchMixer mixer;
    scratch_mixer_init(&mixer);
    mixer.tuning.step_ms = 20;
    mixer.tuning.pause_ms = 0;
    fill_tone_sample();
    CHECK(scratch_mixer_add_sample(&mixer, words, SAMPLE_FRAMES, SAMPLE_RATE));
    CHECK_EQUAL((uint32_t)SAMPLE_FRAMES, mixer.samples[0].loop);
    CHECK_EQUAL((int64_t)SAMPLE_RATE * 20 * 65536 / 1000, mixer.samples[0].step);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(closed_cut_leaves_the_music_alone),
        TEST_CASE(full_level_is_twice_unity_and_soft_limited),
        TEST_CASE(the_silent_bed_clears_ahead_without_touching_mixed_frames),
        TEST_CASE(a_click_mixes_once_inside_the_room_and_saturates),
        TEST_CASE(a_bed_session_plays_the_record_and_never_stale_frames),
        TEST_CASE(a_quick_release_restarts_the_record_sooner_than_before),
        TEST_CASE(a_slow_drag_glides_between_detents),
        TEST_CASE(tuning_text_sets_clamps_and_ignores_the_rest),
        TEST_CASE(tuned_step_and_pause_reach_the_samples),
        TEST_CASE(the_motor_starts_quickly_and_plays_at_unit_speed),
        TEST_CASE(the_record_loops_with_a_pause_between_plays),
        TEST_CASE(slow_drag_between_detents_stays_continuous),
        TEST_CASE(a_held_record_stops_and_the_motor_takes_it_back),
        TEST_CASE(the_stop_button_brakes_like_a_deck),
        TEST_CASE(a_quick_flick_back_and_forth_follows_the_hand),
        TEST_CASE(split_calls_render_the_same_audio),
        TEST_CASE(open_cut_ramps_instead_of_clicking),
        TEST_CASE(cue_fades_out_jumps_to_the_start_and_keeps_spinning),
        TEST_CASE(mixing_saturates_at_full_scale),
        TEST_CASE(select_switches_sample_at_the_cue),
        TEST_CASE(a_whole_session_has_no_gaps_while_the_record_moves),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

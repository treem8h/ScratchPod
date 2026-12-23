#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    SCRATCH_SLOTS = 5,
    SCRATCH_STEP_MS = 45,
    SCRATCH_PAUSE_MS = 500,
    SCRATCH_RELEASE_MS = 500,
    SCRATCH_DRAG_MAX_MS = 600,
    SCRATCH_GRAB_RELEASE_MS = 200,
    SCRATCH_GLIDE_FROM_MS = 50,
    SCRATCH_GLIDE_TENTHS = 15,
    SCRATCH_RELEASE_MIN_MS = 60,
    SCRATCH_RELEASE_TENTHS = 15,
    SCRATCH_START_MS = 50,
    SCRATCH_STOP_MS = 400,
    SCRATCH_GRAB_MS = 60,
    SCRATCH_CORRECT_MS = 30,
    SCRATCH_GAIN_PERCENT = 200,
    SCRATCH_TUNING_LINE = 48,
    SCRATCH_SMOOTH = 4,
    SCRATCH_EDGE_FRAMES = 64,
    SCRATCH_MAX_SPEED = 6,
    SCRATCH_RAMP_US = 1500,
    SCRATCH_UNITY = 32768,
    SCRATCH_KNEE = 6291456,
    SCRATCH_MOTOR_FULL = 65536,
    SCRATCH_DEFAULT_LEVEL = 23170,
    SCRATCH_BED_MARGIN = 16
};

typedef struct ScratchTuning {
    uint32_t step_ms;
    uint32_t correct_ms;
    uint32_t release_min_ms;
    uint32_t release_max_ms;
    uint32_t release_tenths;
    uint32_t glide_from_ms;
    uint32_t glide_tenths;
    uint32_t drag_max_ms;
    uint32_t start_ms;
    uint32_t stop_ms;
    uint32_t pause_ms;
    uint32_t gain_percent;
} ScratchTuning;

typedef struct ScratchTuningReader {
    char line[SCRATCH_TUNING_LINE];
    uint32_t length;
    bool overflow;
} ScratchTuningReader;

typedef struct ScratchSample {
    const volatile uint32_t *words;
    uint32_t frames;
    uint32_t rate;
    uint32_t loop;
    int64_t step;
} ScratchSample;

typedef struct ScratchMixer {
    ScratchSample samples[SCRATCH_SLOTS];
    uint32_t sample_count;
    uint32_t slot;
    uint32_t pending_slot;
    uint32_t out_rate;
    uint32_t gain_step;
    uint32_t chunk_frames;
    uint32_t chunk_left;
    int64_t position;
    int64_t travel;
    int64_t hand_base;
    int64_t hand_ahead;
    int32_t velocity;
    int32_t velocity_target;
    int32_t velocity_step;
    int32_t hand_velocity;
    int32_t wheel;
    int32_t last_wheel;
    uint32_t since_detent;
    uint32_t interval;
    ScratchTuning tuning;
    int32_t motor;
    int32_t gain;
    int32_t level;
    int32_t dc_in;
    int32_t dc_out;
    bool motor_on;
    bool held;
    bool glide;
    bool lone;
    bool open;
    bool cue_pending;
} ScratchMixer;

void scratch_mixer_init(ScratchMixer *mixer);
void scratch_mixer_clear(ScratchMixer *mixer);
bool scratch_mixer_add_sample(ScratchMixer *mixer, const volatile uint32_t *words, uint32_t frames,
                              uint32_t rate);
void scratch_mixer_select(ScratchMixer *mixer, uint32_t slot);
void scratch_mixer_set_rate(ScratchMixer *mixer, uint32_t out_rate);
void scratch_mixer_set_wheel(ScratchMixer *mixer, int32_t wheel);
void scratch_mixer_set_motor(ScratchMixer *mixer, bool on);
void scratch_mixer_cue(ScratchMixer *mixer);
void scratch_mixer_cut(ScratchMixer *mixer, bool open);
void scratch_mixer_render(ScratchMixer *mixer, uint32_t *ring, uint32_t ring_frames, uint32_t start,
                          uint32_t frames);
void scratch_mixer_skip(ScratchMixer *mixer, uint32_t frames);
int32_t scratch_mixer_unit_speed(const ScratchMixer *mixer);
void scratch_click_mix(uint32_t *ring, uint32_t ring_frames, uint32_t start, uint32_t room, uint32_t rate);
uint32_t scratch_bed_clear(uint32_t *ring, uint32_t ring_frames, uint32_t consumed, uint32_t *produced);
ScratchTuning scratch_tuning_defaults(void);
void scratch_tuning_read(ScratchTuning *tuning, ScratchTuningReader *reader, const char *text,
                         uint32_t length);
void scratch_tuning_finish(ScratchTuning *tuning, ScratchTuningReader *reader);

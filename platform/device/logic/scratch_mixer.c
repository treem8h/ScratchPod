#include "device/scratch_mixer.h"

#include <stddef.h>

enum {
    Q16_SHIFT = 16,
    Q15_SHIFT = 15,
    DC_POLE_SHIFT = 8,
    OUTPUT_SHIFT = 8,
    SAMPLE_MAX = 8388607,
    MILLISECONDS_PER_SECOND = 1000,
    MICROSECONDS_PER_SECOND = 1000000,
    DEFAULT_RATE = 44100
};

static uint32_t at_least_one(uint32_t value)
{
    return value == 0 ? 1 : value;
}

static uint32_t frames_for_ms(uint32_t rate, uint32_t ms)
{
    return at_least_one((uint32_t)((uint64_t)rate * ms / MILLISECONDS_PER_SECOND));
}

static int32_t clamp32(int64_t value, int32_t limit)
{
    return value > limit ? limit : value < -limit ? -limit : (int32_t)value;
}

void scratch_mixer_init(ScratchMixer *mixer)
{
    *mixer = (ScratchMixer){.level = SCRATCH_DEFAULT_LEVEL, .motor_on = true, .tuning = scratch_tuning_defaults()};
    scratch_mixer_set_rate(mixer, DEFAULT_RATE);
}

void scratch_mixer_clear(ScratchMixer *mixer)
{
    mixer->sample_count = 0;
    mixer->slot = 0;
    mixer->pending_slot = 0;
    mixer->position = 0;
    mixer->travel = 0;
    mixer->velocity = 0;
    mixer->velocity_target = 0;
    mixer->velocity_step = 0;
    mixer->hand_velocity = 0;
    mixer->motor = 0;
    mixer->held = false;
    mixer->gain = 0;
    mixer->cue_pending = false;
    mixer->dc_in = 0;
    mixer->dc_out = 0;
}

bool scratch_mixer_add_sample(ScratchMixer *mixer, const volatile uint32_t *words, uint32_t frames,
                              uint32_t rate)
{
    if (mixer->sample_count == SCRATCH_SLOTS || frames == 0 || rate == 0) {
        return false;
    }
    mixer->samples[mixer->sample_count++] = (ScratchSample){
        .words = words,
        .frames = frames,
        .rate = rate,
        .loop = frames + (mixer->tuning.pause_ms > 0 ? frames_for_ms(rate, mixer->tuning.pause_ms) : 0),
        .step = (int64_t)rate * mixer->tuning.step_ms * (1 << Q16_SHIFT) / MILLISECONDS_PER_SECOND};
    if (mixer->sample_count == 1) {
        mixer->slot = 0;
        mixer->pending_slot = 0;
        mixer->position = 0;
    }
    return true;
}

void scratch_mixer_set_rate(ScratchMixer *mixer, uint32_t out_rate)
{
    if (out_rate == 0 || out_rate == mixer->out_rate) {
        return;
    }
    uint32_t ramp = at_least_one((uint32_t)((uint64_t)out_rate * SCRATCH_RAMP_US /
                                            MICROSECONDS_PER_SECOND));
    mixer->out_rate = out_rate;
    mixer->gain_step = at_least_one(SCRATCH_UNITY / ramp);
    mixer->chunk_frames = frames_for_ms(out_rate, 1);
    mixer->chunk_left = 0;
}

void scratch_mixer_set_wheel(ScratchMixer *mixer, int32_t wheel)
{
    mixer->wheel = wheel;
}

void scratch_mixer_set_motor(ScratchMixer *mixer, bool on)
{
    mixer->motor_on = on;
}

void scratch_mixer_select(ScratchMixer *mixer, uint32_t slot)
{
    if (slot >= mixer->sample_count) {
        return;
    }
    mixer->pending_slot = slot;
    mixer->cue_pending = true;
}

void scratch_mixer_cue(ScratchMixer *mixer)
{
    if (mixer->sample_count > 0) {
        mixer->cue_pending = true;
    }
}

void scratch_mixer_cut(ScratchMixer *mixer, bool open)
{
    mixer->open = open;
}

static const ScratchSample *current(const ScratchMixer *mixer)
{
    return &mixer->samples[mixer->slot];
}

int32_t scratch_mixer_unit_speed(const ScratchMixer *mixer)
{
    if (mixer->sample_count == 0 || mixer->out_rate == 0) {
        return 0;
    }
    return (int32_t)(((uint64_t)current(mixer)->rate << Q16_SHIFT) / mixer->out_rate);
}

static void jump_to_cue(ScratchMixer *mixer)
{
    mixer->slot = mixer->pending_slot;
    mixer->position = 0;
    mixer->dc_in = 0;
    mixer->dc_out = 0;
    mixer->cue_pending = false;
}

static int32_t sample_at(const ScratchSample *sample, int64_t index)
{
    if (index >= (int64_t)sample->loop) {
        index -= sample->loop;
    }
    if (index < 0 || index >= (int64_t)sample->frames) {
        return 0;
    }
    uint32_t at = (uint32_t)index;
    uint32_t word = sample->words[at >> 1];
    int32_t value = (at & 1u) != 0 ? (int16_t)(word >> 16) : (int16_t)(word & 0xFFFFu);
    uint32_t edge = at < sample->frames - 1 - at ? at : sample->frames - 1 - at;
    return edge < SCRATCH_EDGE_FRAMES ? value * (int32_t)edge / SCRATCH_EDGE_FRAMES : value;
}

static int32_t interpolate(const ScratchSample *sample, int64_t position)
{
    int64_t index = position >> Q16_SHIFT;
    int32_t fraction = (int32_t)(position & 0xFFFF);
    int32_t first = sample_at(sample, index);
    int32_t second = sample_at(sample, index + 1);
    return first + (int32_t)(((int64_t)(second - first) * fraction) >> Q16_SHIFT);
}

static void take_detent(ScratchMixer *mixer, int32_t delta)
{
    int64_t move = (int64_t)delta * current(mixer)->step;
    uint32_t release = frames_for_ms(mixer->out_rate, mixer->tuning.release_max_ms);
    uint32_t interval = mixer->since_detent;
    bool grabbing = !mixer->held;
    bool dragging = grabbing && mixer->lone &&
                    interval < frames_for_ms(mixer->out_rate, mixer->tuning.drag_max_ms) &&
                    (move > 0) == (mixer->hand_velocity > 0);
    if (grabbing) {
        mixer->held = true;
        mixer->motor = 0;
        mixer->hand_base = mixer->travel;
        release = dragging ? frames_for_ms(mixer->out_rate, mixer->tuning.drag_max_ms) : release;
        interval = dragging ? interval : frames_for_ms(mixer->out_rate, SCRATCH_GRAB_MS);
    } else {
        bool reversing = (move > 0) != (mixer->hand_velocity > 0);
        mixer->hand_base = (mixer->glide && reversing ? mixer->travel : mixer->hand_base) + move;
    }
    bool held_before = !grabbing;
    mixer->lone = grabbing;
    grabbing = grabbing && !dragging;
    mixer->hand_ahead = 0;
    interval = interval < mixer->chunk_frames ? mixer->chunk_frames : interval > release ? release : interval;
    mixer->interval = grabbing ? frames_for_ms(mixer->out_rate, SCRATCH_GRAB_RELEASE_MS) * 10 /
                                     mixer->tuning.release_tenths
                               : interval;
    mixer->glide = !grabbing && interval > frames_for_ms(mixer->out_rate, mixer->tuning.glide_from_ms);
    if (mixer->glide && held_before && (move > 0 ? mixer->hand_base < mixer->travel : mixer->hand_base > mixer->travel)) {
        mixer->hand_base = mixer->travel;
    }
    int32_t measured = clamp32(move / interval, INT32_MAX);
    bool same_way = (measured > 0) == (mixer->hand_velocity > 0) && mixer->hand_velocity != 0;
    mixer->hand_velocity =
        held_before && same_way ? (int32_t)(((int64_t)measured * 3 + mixer->hand_velocity) / 4) : measured;
    mixer->since_detent = 0;
}

static int32_t hand_speed(ScratchMixer *mixer)
{
    int64_t step = current(mixer)->step;
    int64_t reach = mixer->glide ? step * mixer->tuning.glide_tenths / 10 : step;
    int64_t ahead = mixer->hand_ahead < 0 ? -mixer->hand_ahead : mixer->hand_ahead;
    int64_t moving = mixer->hand_velocity;
    if (ahead > reach) {
        int64_t left = reach + step / 4 - ahead;
        moving = left <= 0 ? 0 : moving * left / (step / 4);
    }
    mixer->hand_ahead += moving * mixer->chunk_frames;
    int64_t error = mixer->hand_base + mixer->hand_ahead - mixer->travel;
    int64_t desired = moving + error / frames_for_ms(mixer->out_rate, mixer->tuning.correct_ms);
    if ((mixer->hand_velocity > 0 && desired < 0) || (mixer->hand_velocity < 0 && desired > 0)) {
        desired = 0;
    }
    return clamp32(desired, INT32_MAX);
}

static uint32_t release_frames(const ScratchMixer *mixer)
{
    const ScratchTuning *tuning = &mixer->tuning;
    uint32_t low = frames_for_ms(mixer->out_rate, tuning->release_min_ms);
    uint32_t high = frames_for_ms(mixer->out_rate, tuning->release_max_ms);
    uint32_t wanted = (uint32_t)((uint64_t)mixer->interval * tuning->release_tenths / 10);
    return wanted < low ? low : wanted > high ? high : wanted;
}

static void let_go(ScratchMixer *mixer)
{
    mixer->held = false;
    int32_t unit = scratch_mixer_unit_speed(mixer);
    int64_t motor = unit > 0 && mixer->velocity > 0 ? ((int64_t)mixer->velocity << Q16_SHIFT) / unit : 0;
    mixer->motor = motor > SCRATCH_MOTOR_FULL ? SCRATCH_MOTOR_FULL : (int32_t)motor;
}

static int32_t motor_speed(ScratchMixer *mixer)
{
    int32_t target = mixer->motor_on ? SCRATCH_MOTOR_FULL : 0;
    uint32_t ramp_ms = mixer->motor_on ? mixer->tuning.start_ms : mixer->tuning.stop_ms;
    int32_t step = (int32_t)((uint64_t)SCRATCH_MOTOR_FULL * mixer->chunk_frames /
                             frames_for_ms(mixer->out_rate, ramp_ms));
    if (mixer->motor < target) {
        mixer->motor = mixer->motor + step > target ? target : mixer->motor + step;
    } else if (mixer->motor > target) {
        mixer->motor = mixer->motor - step < target ? target : mixer->motor - step;
    }
    return (int32_t)(((int64_t)mixer->motor * scratch_mixer_unit_speed(mixer)) >> Q16_SHIFT);
}

static void control(ScratchMixer *mixer)
{
    int32_t delta = mixer->wheel - mixer->last_wheel;
    mixer->last_wheel = mixer->wheel;
    if (delta != 0) {
        take_detent(mixer, delta);
    }
    if (mixer->held && mixer->since_detent >= release_frames(mixer)) {
        let_go(mixer);
    }
    int32_t desired = mixer->held ? hand_speed(mixer) : motor_speed(mixer);
    int32_t limit = scratch_mixer_unit_speed(mixer) * SCRATCH_MAX_SPEED;
    desired = clamp32(desired, limit);
    mixer->since_detent += mixer->chunk_frames;
    int32_t change = (desired - mixer->velocity) / SCRATCH_SMOOTH;
    mixer->velocity_target = change == 0 ? desired : mixer->velocity + change;
    mixer->velocity_step = (mixer->velocity_target - mixer->velocity) / (int32_t)mixer->chunk_frames;
    mixer->chunk_left = mixer->chunk_frames;
}

static void step_gain(ScratchMixer *mixer)
{
    int32_t target = mixer->open && !mixer->cue_pending ? SCRATCH_UNITY : 0;
    int32_t step = (int32_t)mixer->gain_step;
    if (mixer->gain < target) {
        mixer->gain = mixer->gain + step > target ? target : mixer->gain + step;
    } else if (mixer->gain > target) {
        mixer->gain = mixer->gain - step < target ? target : mixer->gain - step;
    }
}

static int32_t soft_limit(int32_t value)
{
    int32_t magnitude = value < 0 ? -value : value;
    if (magnitude <= SCRATCH_KNEE) {
        return value;
    }
    int32_t over = (magnitude - SCRATCH_KNEE) >> OUTPUT_SHIFT;
    int32_t room = (SAMPLE_MAX - SCRATCH_KNEE) >> OUTPUT_SHIFT;
    int32_t limited = SCRATCH_KNEE + over * room / (over + room) * (1 << OUTPUT_SHIFT);
    return value < 0 ? -limited : limited;
}

static void add_to_ring(uint32_t *word, int32_t value)
{
    int32_t mixed = soft_limit(((int32_t)*word >> OUTPUT_SHIFT) + value * (1 << OUTPUT_SHIFT));
    *word = (uint32_t)mixed << OUTPUT_SHIFT;
}

static void advance(ScratchMixer *mixer)
{
    mixer->velocity = mixer->chunk_left == 0 ? mixer->velocity_target
                                             : mixer->velocity + mixer->velocity_step;
    mixer->position += mixer->velocity;
    mixer->travel += mixer->velocity;
    int64_t loop = (int64_t)current(mixer)->loop << Q16_SHIFT;
    if (mixer->position >= loop) {
        mixer->position -= loop;
    } else if (mixer->position < 0) {
        mixer->position += loop;
    }
}

static void render(ScratchMixer *mixer, uint32_t *ring, uint32_t ring_frames, uint32_t start,
                   uint32_t frames)
{
    if (mixer->sample_count == 0) {
        return;
    }
    for (uint32_t i = 0; i < frames; i++) {
        if (mixer->chunk_left == 0) {
            control(mixer);
        }
        mixer->chunk_left--;
        step_gain(mixer);
        if (mixer->cue_pending && mixer->gain == 0) {
            jump_to_cue(mixer);
        }
        int32_t value = interpolate(current(mixer), mixer->position);
        int32_t blocked = value - mixer->dc_in + mixer->dc_out - (mixer->dc_out >> DC_POLE_SHIFT);
        mixer->dc_in = value;
        mixer->dc_out = blocked;
        advance(mixer);
        if (mixer->gain == 0 || ring == NULL) {
            continue;
        }
        int32_t gain = (int32_t)(((int64_t)mixer->gain * mixer->level) >> Q15_SHIFT);
        int32_t scaled = (int32_t)(((int64_t)blocked * gain) >> Q15_SHIFT);
        uint32_t at = (start + i) % ring_frames * 2;
        add_to_ring(&ring[at], scaled);
        add_to_ring(&ring[at + 1], scaled);
    }
}

void scratch_mixer_render(ScratchMixer *mixer, uint32_t *ring, uint32_t ring_frames, uint32_t start,
                          uint32_t frames)
{
    if (ring_frames == 0) {
        return;
    }
    render(mixer, ring, ring_frames, start % ring_frames, frames);
}

void scratch_mixer_skip(ScratchMixer *mixer, uint32_t frames)
{
    render(mixer, NULL, 1, 0, frames);
}

void scratch_click_mix(uint32_t *ring, uint32_t ring_frames, uint32_t start, uint32_t room, uint32_t rate)
{
    static const int8_t CLICK[] = {
        0, 26, -2, -4, -9, 17, 5, 19, 3, 16, 18, 10, 20, 19, 10, -2, -4, -3, 2, -3, -4, -6, -1, 1,
        -7, -10, -5, -7, -5, -6, -4, -3, -2, 0, -4, -5, -4, -3, -1, 0, 1, 1, 0, 1, 1, 5, 4, 6, 5, 3,
        3, 3, 2, 1, 0, 1, 1, 1, 1, -1, -2, -2, -1, -1, -1, -1, -1, -1, 0, 0};
    uint32_t frames = (uint32_t)sizeof CLICK * rate / DEFAULT_RATE;
    if (ring_frames == 0 || frames > room) {
        return;
    }
    for (uint32_t index = 0; index < frames; index++) {
        int64_t add = (int64_t)CLICK[index * DEFAULT_RATE / rate] * (1 << 24);
        uint32_t at = (start + index) % ring_frames * 2;
        for (uint32_t channel = 0; channel < 2; channel++) {
            int64_t mixed = (int64_t)(int32_t)ring[at + channel] + add;
            ring[at + channel] = (uint32_t)clamp32(mixed, INT32_MAX);
        }
    }
}

uint32_t scratch_bed_clear(uint32_t *ring, uint32_t ring_frames, uint32_t consumed, uint32_t *produced)
{
    uint32_t target = consumed + ring_frames - ring_frames / SCRATCH_BED_MARGIN;
    if ((int32_t)(*produced - consumed) < 0) {
        *produced = consumed;
    }
    for (; (int32_t)(target - *produced) > 0; (*produced)++) {
        uint32_t at = *produced % ring_frames * 2;
        ring[at] = 0;
        ring[at + 1] = 0;
    }
    return *produced - consumed;
}

ScratchTuning scratch_tuning_defaults(void)
{
    return (ScratchTuning){.step_ms = SCRATCH_STEP_MS,
                           .correct_ms = SCRATCH_CORRECT_MS,
                           .release_min_ms = SCRATCH_RELEASE_MIN_MS,
                           .release_max_ms = SCRATCH_RELEASE_MS,
                           .release_tenths = SCRATCH_RELEASE_TENTHS,
                           .glide_from_ms = SCRATCH_GLIDE_FROM_MS,
                           .glide_tenths = SCRATCH_GLIDE_TENTHS,
                           .drag_max_ms = SCRATCH_DRAG_MAX_MS,
                           .start_ms = SCRATCH_START_MS,
                           .stop_ms = SCRATCH_STOP_MS,
                           .pause_ms = SCRATCH_PAUSE_MS,
                           .gain_percent = SCRATCH_GAIN_PERCENT};
}

typedef struct TuningKey {
    const char *name;
    uint32_t offset;
    uint32_t low;
    uint32_t high;
    bool tenths;
} TuningKey;

static const TuningKey TUNING_KEYS[] = {
    {"step_ms", offsetof(ScratchTuning, step_ms), 5, 200, false},
    {"follower_ms", offsetof(ScratchTuning, correct_ms), 2, 200, false},
    {"release_min_ms", offsetof(ScratchTuning, release_min_ms), 20, 1000, false},
    {"release_max_ms", offsetof(ScratchTuning, release_max_ms), 20, 1000, false},
    {"release_factor", offsetof(ScratchTuning, release_tenths), 5, 50, true},
    {"glide_from_ms", offsetof(ScratchTuning, glide_from_ms), 10, 1000, false},
    {"glide_steps", offsetof(ScratchTuning, glide_tenths), 10, 40, true},
    {"drag_max_ms", offsetof(ScratchTuning, drag_max_ms), 20, 2000, false},
    {"spinup_ms", offsetof(ScratchTuning, start_ms), 1, 2000, false},
    {"brake_ms", offsetof(ScratchTuning, stop_ms), 1, 2000, false},
    {"loop_pause_ms", offsetof(ScratchTuning, pause_ms), 0, 5000, false},
    {"gain_pct", offsetof(ScratchTuning, gain_percent), 10, 400, false},
};

static bool parse_number(const char *text, bool tenths, uint32_t *value)
{
    uint32_t whole = 0;
    uint32_t tenth = 0;
    uint32_t digits = 0;
    while (*text == ' ' || *text == '\t') {
        text++;
    }
    for (; *text >= '0' && *text <= '9' && digits < 6; text++, digits++) {
        whole = whole * 10 + (uint32_t)(*text - '0');
    }
    if (*text == '.' || *text == ',') {
        text++;
        if (*text >= '0' && *text <= '9') {
            tenth = (uint32_t)(*text - '0');
        }
        while (*text >= '0' && *text <= '9') {
            text++;
        }
    }
    while (*text == ' ' || *text == '\t' || *text == '\r') {
        text++;
    }
    if (digits == 0 || *text != '\0') {
        return false;
    }
    *value = tenths ? whole * 10 + tenth : whole;
    return true;
}

static bool same_key(const char *line, const char *name, const char **value)
{
    while (*name != '\0' && *line == *name) {
        line++;
        name++;
    }
    while (*line == ' ' || *line == '\t') {
        line++;
    }
    if (*name != '\0' || *line != '=') {
        return false;
    }
    *value = line + 1;
    return true;
}

static void apply_line(ScratchTuning *tuning, const char *line)
{
    while (*line == ' ' || *line == '\t') {
        line++;
    }
    for (uint32_t i = 0; i < sizeof TUNING_KEYS / sizeof TUNING_KEYS[0]; i++) {
        const TuningKey *key = &TUNING_KEYS[i];
        const char *text = NULL;
        uint32_t value = 0;
        if (same_key(line, key->name, &text) && parse_number(text, key->tenths, &value)) {
            value = value < key->low ? key->low : value > key->high ? key->high : value;
            *(uint32_t *)(void *)((char *)tuning + key->offset) = value;
        }
    }
}

static void end_line(ScratchTuning *tuning, ScratchTuningReader *reader)
{
    reader->line[reader->length] = '\0';
    if (!reader->overflow) {
        apply_line(tuning, reader->line);
    }
    reader->length = 0;
    reader->overflow = false;
}

void scratch_tuning_read(ScratchTuning *tuning, ScratchTuningReader *reader, const char *text,
                         uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        char c = text[i];
        if (c == '\n') {
            end_line(tuning, reader);
        } else if (c == '#') {
            reader->overflow = reader->overflow || reader->length == 0;
            reader->line[reader->length] = '\0';
            if (!reader->overflow) {
                apply_line(tuning, reader->line);
            }
            reader->overflow = true;
        } else if (reader->length + 1 < SCRATCH_TUNING_LINE) {
            reader->line[reader->length++] = c;
        } else {
            reader->overflow = true;
        }
    }
}

void scratch_tuning_finish(ScratchTuning *tuning, ScratchTuningReader *reader)
{
    end_line(tuning, reader);
    if (tuning->release_max_ms < tuning->release_min_ms) {
        tuning->release_max_ms = tuning->release_min_ms;
    }
}

#include "gc_internal.h"

enum {
    RATE = 44100,
    WAVE_SQUARE = 0,
    WAVE_TRIANGLE = 1,
    WAVE_NOISE = 2
};

typedef struct Tone {
    uint16_t hertz;
    int16_t slide;
    uint16_t level;
    uint16_t milliseconds;
    uint8_t wave;
} Tone;

static const Tone TONES[] = {
    [GC_SFX_SHOOT] = {700, -40, 2600, 45, WAVE_NOISE},
    [GC_SFX_LAND] = {1300, 0, 2200, 18, WAVE_SQUARE},
    [GC_SFX_POP] = {520, 30, 5200, 110, WAVE_TRIANGLE},
    [GC_SFX_POWER] = {660, 120, 3600, 220, WAVE_SQUARE},
    [GC_SFX_DANGER] = {180, 0, 3000, 70, WAVE_SQUARE},
    [GC_SFX_CLEAR] = {784, 60, 5200, 420, WAVE_TRIANGLE},
    [GC_SFX_LOSE] = {330, -30, 4200, 700, WAVE_SQUARE},
    [GC_SFX_SWAP] = {900, 0, 1600, 14, WAVE_SQUARE},
};

static uint32_t step_for(uint32_t hertz)
{
    return (uint32_t)(((uint64_t)hertz << 32) / RATE);
}

void gc_sfx(GcSound sound, int pitch)
{
    if (!gc.sound_on) {
        return;
    }
    const Tone *tone = &TONES[sound];
    GcVoice *voice = &gc.voices[0];
    for (int i = 0; i < GC_VOICES; i++) {
        if (!gc.voices[i].live) {
            voice = &gc.voices[i];
            break;
        }
        if (gc.voices[i].level < voice->level) {
            voice = &gc.voices[i];
        }
    }
    voice->live = false;
    uint32_t hertz = tone->hertz;
    if (sound == GC_SFX_POP) {
        hertz += (uint32_t)(pitch > 12 ? 12 : pitch) * 70u;
    }
    uint32_t samples = (uint32_t)tone->milliseconds * (RATE / 1000);
    voice->phase = 0;
    voice->step = step_for(hertz);
    voice->sweep = tone->slide * (int32_t)(step_for(100) / samples);
    voice->level = (int32_t)tone->level << 8;
    voice->decay = 65536 - (int32_t)(3u * 65536u / samples);
    voice->noise = 0x1234567u + hertz;
    voice->wave = tone->wave;
    voice->live = true;
}

int32_t gc_sound_sample(void)
{
    int32_t mixed = 0;
    for (int i = 0; i < GC_VOICES; i++) {
        GcVoice *voice = &gc.voices[i];
        if (!voice->live) {
            continue;
        }
        voice->phase += voice->step;
        voice->step = (uint32_t)((int32_t)voice->step + voice->sweep);
        int32_t value;
        if (voice->wave == WAVE_NOISE) {
            voice->noise = voice->noise * 1664525u + 1013904223u;
            value = (int32_t)(voice->noise >> 16) - 32768;
        } else if (voice->wave == WAVE_TRIANGLE) {
            int32_t ramp = (int32_t)(voice->phase >> 16) - 32768;
            value = (ramp < 0 ? -ramp : ramp) * 2 - 32768;
        } else {
            value = (voice->phase & 0x80000000u) != 0 ? 32767 : -32768;
        }
        int32_t level = voice->level >> 8;
        mixed += (value * level) >> 15;
        voice->level = (int32_t)(((int64_t)voice->level * voice->decay) >> 16);
        if (voice->level < 256) {
            voice->live = false;
        }
    }
    return mixed;
}

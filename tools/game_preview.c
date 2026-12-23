#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fonts/fonts.h"
#include "game/gc.h"

enum {
    STEPS_PER_FRAME = 2
};

static Color panel[GC_W * GC_H];
static Color reference[GC_W * GC_H];
static Color tile[GC_W * GC_H];
static uint8_t file_bytes[1 << 20];
static uint32_t file_size;

static bool read_file(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    (void)context;
    if (offset + length > file_size) {
        return false;
    }
    memcpy(buffer, file_bytes + offset, length);
    return true;
}

static void write_ppm(const char *path, const Color *pixels)
{
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return;
    }
    fprintf(file, "P6\n%d %d\n255\n", GC_W, GC_H);
    for (int i = 0; i < GC_W * GC_H; i++) {
        Color c = pixels[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2),
                                (unsigned char)((c & 31) << 3)};
        fwrite(rgb, 1, 3, file);
    }
    fclose(file);
}

static int32_t angle_to(int32_t dx, int32_t dy)
{
    int32_t best = 0;
    int64_t best_dot = -((int64_t)1 << 62);
    int64_t length = (int64_t)dx * dx + (int64_t)dy * dy;
    for (int32_t a = 0; a < 1024; a++) {
        int64_t dot = (int64_t)gc_cos(a) * dx + (int64_t)gc_sin(a) * dy;
        if (length > 0 && dot > best_dot) {
            best_dot = dot;
            best = a;
        }
    }
    return best;
}

static bool target(int32_t *angle)
{
    int best_score = -1;
    for (int t = 0; t < gc.track_count; t++) {
        const GcTrack *track = &gc.tracks[t];
        for (int i = 0; i < track->n; i++) {
            const GcDisc *disc = &track->d[i];
            if (disc->s < 0 || disc->color != gc.current) {
                continue;
            }
            int score = 1;
            if (i > 0 && track->d[i - 1].color == disc->color) {
                score += 2;
            }
            if (i + 1 < track->n && track->d[i + 1].color == disc->color) {
                score += 2;
            }
            score = score * 1000 + (int)(disc->s >> 12);
            if (score > best_score) {
                best_score = score;
                *angle = angle_to(disc->x - gc.shooter_x * 16, disc->y - gc.shooter_y * 16);
            }
        }
    }
    return best_score >= 0;
}

static void bot(uint32_t frame, int skill)
{
    if (gc.mode == GC_TITLE || gc.mode == GC_OVER) {
        if (frame % 40 == 39) {
            gc_key(GC_KEY_FIRE);
        }
        return;
    }
    if (gc.mode != GC_PLAY) {
        return;
    }
    int32_t angle = gc.angle;
    if (!target(&angle)) {
        if (frame % 30 == 0) {
            gc_key(GC_KEY_SWAP);
        }
        return;
    }
    int32_t delta = ((angle - gc_aim() + 512) & 1023) - 512;
    int32_t counts = (delta * GC_WHEEL_COUNTS_PER_TURN + (delta < 0 ? -512 : 512)) / 1024;
    counts = counts > 2 ? 2 : counts < -2 ? -2 : counts;
    gc_wheel(counts, 33);
    if (delta > -14 && delta < 14 && frame % (unsigned)skill == 0) {
        gc_key(GC_KEY_FIRE);
    }
}

static int present(bool check)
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
    if (!check) {
        return 0;
    }
    gc_render(reference, (GcBox){0, 0, GC_W, GC_H});
    int wrong = 0;
    int x0 = GC_W, y0 = GC_H, x1 = -1, y1 = -1;
    for (int i = 0; i < GC_W * GC_H; i++) {
        if (panel[i] != reference[i]) {
            wrong++;
            int x = i % GC_W;
            int y = i / GC_W;
            x0 = x < x0 ? x : x0;
            y0 = y < y0 ? y : y0;
            x1 = x > x1 ? x : x1;
            y1 = y > y1 ? y : y1;
        }
    }
    if (wrong != 0 && getenv("GC_TRACE") != NULL) {
        fprintf(stderr, "  differ in x %d..%d y %d..%d\n", x0, x1, y0, y1);
    }
    memcpy(panel, reference, sizeof panel);
    return wrong;
}

static void still(const char *out, const char *name)
{
    char path[512];
    gc_invalidate();
    present(false);
    snprintf(path, sizeof path, "%s/%s.ppm", out, name);
    write_ppm(path, panel);
}

static void stills(const char *out)
{
    gc_title();
    gc.best = 48210;
    gc.unlocked = 12;
    still(out, "title");
    for (int level = 0; level < GC_BUILTIN_LEVELS; level++) {
        char name[32];
        gc_start_level((uint8_t)level);
        gc.score = 1000u * (uint32_t)level;
        gc.lives = 3;
        if (level == 0) {
            gc_step();
            still(out, "intro");
        }
        for (uint32_t frame = 0; frame < 150 + (uint32_t)level * 12; frame++) {
            bot(frame, 9);
            gc_step();
            gc_step();
            present(false);
        }
        snprintf(name, sizeof name, "level_%02d", level + 1);
        still(out, name);
    }
    gc.mode = GC_PLAY;
    gc.aim = 400;
    gc.slow = 200;
    still(out, "laser");
    gc_pause();
    gc.menu = 2;
    still(out, "pause");
    gc.mode = GC_CLEAR;
    still(out, "clear");
    gc.mode = GC_OVER;
    gc.score = 52340;
    gc.new_best = true;
    still(out, "game_over");
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : ".";
    uint32_t frames = argc > 2 ? (uint32_t)atoi(argv[2]) : 600;
    int start = argc > 3 ? atoi(argv[3]) : 0;
    const char *assets = argc > 4 ? argv[4] : NULL;
    int every = argc > 5 ? atoi(argv[5]) : 1;
    int skill = argc > 6 ? atoi(argv[6]) : 6;
    gc_boot(&FONT_INTER_REGULAR_12, &FONT_INTER_SEMIBOLD_16, 7);
    const char *language = getenv("GS_LANG");
    gc.italian = language != NULL && strcmp(language, "it") == 0;
    gc_title();
    if (assets != NULL) {
        FILE *file = fopen(assets, "rb");
        if (file != NULL) {
            file_size = (uint32_t)fread(file_bytes, 1, sizeof file_bytes, file);
            fclose(file);
            gc_use_assets((GcReader){read_file, NULL, file_size});
        }
    }
    if (argc > 7) {
        stills(out);
        return 0;
    }
    gc.start_level = (uint8_t)start;
    gc.unlocked = 12;
    gc_key(GC_KEY_BACK);
    gc.exit_requested = false;
    gc_wheel(0, 16);
    gc_start_level((uint8_t)start);
    gc.score = 0;
    gc.lives = 3;
    int mismatches = 0;
    uint32_t written = 0;
    for (uint32_t frame = 0; frame < frames; frame++) {
        bot(frame, skill);
        for (int s = 0; s < STEPS_PER_FRAME; s++) {
            gc_step();
        }
        int wrong = present(true);
        if (wrong != 0 && mismatches < 5) {
            fprintf(stderr, "frame %u: %d pixels differ from a full redraw\n", frame, wrong);
        }
        mismatches += wrong != 0;
        if (frame % (uint32_t)every == 0) {
            char path[512];
            snprintf(path, sizeof path, "%s/frame_%05u.ppm", out, written++);
            write_ppm(path, panel);
        }
    }
    printf("frames %u mismatched %d mode %d level %d score %u lives %d\n", frames, mismatches,
           gc.mode, gc.level + 1, gc.score, gc.lives);
    printf("avg dirty rects %.1f avg dirty pixels %.0f\n", (double)gc.stats.rects / gc.stats.frames,
           (double)gc.stats.pixels / gc.stats.frames);
    return mismatches == 0 ? 0 : 1;
}

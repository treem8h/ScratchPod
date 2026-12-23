#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dash_internal.h"
#include "gs_host.h"

static uint32_t samples[20000];

typedef struct Bot {
    FILE *script;
    const char *out;
    int wall;
    int hold;
    bool ok;
    uint32_t frames;
    uint32_t play_frames;
    uint64_t pixels;
    uint32_t peak;
    uint32_t histogram[12];
    int snap_every;
    int boss_state;
    int target;
} Bot;

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

static void emit(Bot *bot, const char *line)
{
    if (bot->script != NULL) {
        fprintf(bot->script, "%s\n", line);
    }
}

static void key(Bot *bot, bool down)
{
    if (down != bot->ok) {
        bot->ok = down;
        gs_host_key(GS_BTN_OK, down);
        emit(bot, down ? "press ok" : "release ok");
    }
}

static void step(Bot *bot, int wheel)
{
    char line[32];
    if (wheel != 0) {
        gs_host_wheel(wheel);
        snprintf(line, sizeof line, "wheel %d", wheel);
        emit(bot, line);
    }
    gs_host_frames(1);
    emit(bot, "wait 1");
    bot->frames++;
    if (dash_mode() == MODE_PLAY) {
        uint32_t px = gs_host_stats().frame_pixels;
        bot->play_frames++;
        bot->pixels += px;
        bot->peak = px > bot->peak ? px : bot->peak;
        if (bot->play_frames <= 20000) {
            samples[bot->play_frames - 1] = px;
        }
        int bucket = (int)(px / 5000u);
        bot->histogram[bucket > 11 ? 11 : bucket]++;
    }
}

static bool pit_ahead(int x, int y, int dir)
{
    for (int d = 18; d <= 58; d += 8) {
        int floor = world_floor(x + d * dir);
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
        if ((e->kind == ENT_BUG || e->kind == ENT_DRONE) && (e->x >> 8) - x > 10 && (e->x >> 8) - x < 56 &&
            iabs((e->y >> 8) - y) < 40) {
            return true;
        }
    }
    return false;
}

static const Entity *boss(void)
{
    for (int i = 0; i < MAX_ENTITIES; i++) {
        if (dash_world.entities[i].kind == ENT_BOSS) {
            return &dash_world.entities[i];
        }
    }
    return NULL;
}

static void play_boss(Bot *bot)
{
    const Hero *h = &dash_world.hero;
    const Entity *b = boss();
    int wheel = 0;
    bool jump = false;
    if (b != NULL) {
        int dx = (b->x >> 8) - (h->x >> 8);
        bool fresh = b->state != bot->boss_state;
        (void)fresh;
        int toward = b->dir * (dx > 0 ? -1 : 1);
        if (b->state == 3 && toward > 0) {
            wheel = 0;
            jump = iabs(dx) < 64 && h->ground;
        } else if (b->state == 3) {
            wheel = dx > 0 ? 3 : -3;
            jump = iabs(dx) < 40 && h->ground;
        } else {
            if (b->state != bot->boss_state || iabs(dx) < 20) {
                bot->target = (b->x >> 8) < dash_world.width / 2 ? dash_world.width - 40 : 40;
            }
            int to = bot->target - (h->x >> 8);
            wheel = iabs(to) < 12 ? 0 : to > 0 ? 2 : -2;
        }
    }
    if (b != NULL) {
        bot->boss_state = b->state;
    }
    if (h->ground) {
        key(bot, jump);
    } else if (h->vy > 0 && bot->ok) {
        key(bot, false);
    }
    step(bot, wheel);
}

static void play(Bot *bot)
{
    const Hero *h = &dash_world.hero;
    int x = h->x >> 8;
    int y = h->y >> 8;
    bool jump = false;
    if (h->ground && h->loop < 0) {
        bot->wall = h->stuck > 0 ? bot->wall + 1 : 0;
        jump = bot->wall > 4 || pit_ahead(x, y, 1) || enemy_ahead(x, y);
    }
    if (h->ground) {
        key(bot, jump);
        bot->hold = jump ? 14 : 0;
    } else if (bot->hold > 0 && --bot->hold == 0) {
        key(bot, false);
    }
    step(bot, 2);
}

static void idle(Bot *bot, int frames)
{
    key(bot, false);
    for (int i = 0; i < frames; i++) {
        step(bot, 0);
    }
}

static void tap(Bot *bot)
{
    key(bot, true);
    step(bot, 0);
    step(bot, 0);
    key(bot, false);
    step(bot, 0);
}

static void snap(Bot *bot, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.png", bot->out, name);
    gs_host_png(path);
    char line[64];
    snprintf(line, sizeof line, "png %s.png", name);
    emit(bot, line);
}

static void gif(Bot *bot, const char *name)
{
    char line[600];
    if (name == NULL) {
        gs_host_gif_end();
        emit(bot, "gif stop");
        return;
    }
    snprintf(line, sizeof line, "%s/%s", bot->out, name);
    gs_host_gif_begin(line, 2);
    snprintf(line, sizeof line, "gif %s 2", name);
    emit(bot, line);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: dash_bot <card> <out dir> <preview script> [snap every]\n");
        return 2;
    }
    Bot bot = {.out = argv[2], .snap_every = argc > 4 ? atoi(argv[4]) : 0};
    bot.script = fopen(argv[3], "w");
    gs_host_open(&dash_game, "dash", argv[1]);
    gif(&bot, "dash.gif");
    idle(&bot, 30);
    snap(&bot, "title");
    tap(&bot);
    idle(&bot, 20);
    snap(&bot, "intro");
    idle(&bot, 30);
    int deaths = 0;
    for (int act = 0; act < DASH_LEVEL_COUNT; act++) {
        uint32_t begin = bot.frames;
        int shots = 0;
        bool died = false;
        while (dash_mode() != MODE_CLEAR && dash_mode() != MODE_WIN && dash_mode() != MODE_OVER &&
               bot.frames - begin < 6000) {
            if (dash_mode() == MODE_PLAY && act == DASH_BOSS_LEVEL) {
                play_boss(&bot);
            } else if (dash_mode() == MODE_PLAY) {
                play(&bot);
            } else {
                idle(&bot, 1);
            }
            if (getenv("TRACE") != NULL && act == atoi(getenv("TRACE")) && dash_world.hero.x / FP > atoi(getenv("FROM")) && dash_world.hero.x / FP < atoi(getenv("FROM")) + 300) {
                const Hero *t = &dash_world.hero;
                const Entity *bb = boss();
                printf("f%u x=%d y=%d g=%d gsp=%d vx=%d vy=%d ok=%d hp=%d floor=%d boss=%d,%d s%d hp%d\n", bot.frames - begin, t->x >> 8, t->y >> 8, t->ground, t->gsp, t->vx, t->vy, bot.ok, t->hp, world_floor(t->x >> 8), bb ? bb->x >> 8 : 0, bb ? bb->y >> 8 : 0, bb ? bb->state : 0, bb ? bb->hp : 0);
            }
            if (dash_world.died && !died) {
                deaths++;
                printf("  act %d death at x=%d y=%d frame %u\n", act + 1, dash_world.hero.x >> 8,
                       dash_world.hero.y >> 8, bot.frames - begin);
            }
            died = dash_world.died;
            if (bot.snap_every > 0 && (bot.frames - begin) % (uint32_t)bot.snap_every == 0) {
                char name[32];
                snprintf(name, sizeof name, "act%d_%02d", act + 1, shots++);
                snap(&bot, name);
            }
        }
        printf("act %d: %s after %u frames (%.1f s), notes %u\n", act + 1,
               dash_mode() == MODE_CLEAR || dash_mode() == MODE_WIN ? "clear" : "STUCK", bot.frames - begin,
               (bot.frames - begin) / 30.0, dash_world.notes);
        char name[32];
        snprintf(name, sizeof name, "clear%d", act + 1);
        idle(&bot, 4);
        snap(&bot, name);
        if (dash_mode() != MODE_CLEAR) {
            break;
        }
        if (act == 0) {
            gif(&bot, NULL);
        }
        tap(&bot);
        if (act == 1) {
            gif(&bot, "act3.gif");
        } else if (act == 2) {
            gif(&bot, "boss.gif");
        }
        idle(&bot, 50);
    }
    gif(&bot, NULL);
    printf("deaths %d, play frames %u, avg %llu px/frame, peak %u px\n", deaths, bot.play_frames,
           (unsigned long long)(bot.pixels / (bot.play_frames ? bot.play_frames : 1)), bot.peak);
    for (int i = 0; i < 12; i++) {
        printf("  %5d-%5d px: %u frames\n", i * 5000, i * 5000 + 4999, bot.histogram[i]);
    }
    uint32_t n = bot.play_frames < 20000 ? bot.play_frames : 20000;
    for (uint32_t i = 1; i < n; i++) {
        uint32_t v = samples[i];
        uint32_t j = i;
        while (j > 0 && samples[j - 1] > v) {
            samples[j] = samples[j - 1];
            j--;
        }
        samples[j] = v;
    }
    if (n > 0) {
        printf("play frames px: p50 %u, p90 %u, p99 %u, max %u\n", samples[n / 2], samples[n * 9 / 10],
               samples[n * 99 / 100], samples[n - 1]);
    }
    fclose(bot.script);
    return 0;
}

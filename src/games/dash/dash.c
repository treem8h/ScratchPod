#include <stddef.h>

#include "dash_internal.h"

enum {
    SAVE_MAGIC = 0x48534144,
    SAVE_VERSION = 1,
    START_LIVES = 3,
    INTRO_FRAMES = 45,
    DYING_FRAMES = 50,
    METER_SEGMENTS = 16,
    METER_X = 52,
    PROGRESS_X = 12,
    PROGRESS_W = 216,
    MENU_ITEMS = 3,
    SPIN_NORMAL_FLAG = 1,
    SELECT_ITEMS = DASH_LEVEL_COUNT + 1
};

static const GsColor HUD_BG = GS_RGB(14, 10, 28);
static const GsColor DECK_BG = GS_RGB(20, 16, 36);
static const GsColor INK = GS_RGB(255, 255, 255);
static const GsColor DIM = GS_RGB(150, 140, 190);
static const GsColor GOLD = GS_RGB(255, 200, 70);
static const GsColor CYAN = GS_RGB(80, 230, 255);
static const GsColor PINK = GS_RGB(255, 80, 190);
static const GsColor OFF = GS_RGB(44, 36, 66);

static const char *const ACT_LABELS[DASH_LEVEL_COUNT] = {"1-1", "1-2", "1-3", "1-B"};
static const char *const LEVEL_NAMES_IT[DASH_LEVEL_COUNT] = {"CAMPI SINUSOIDALI", "SCALE EQ", "SCOGLIERE A SEGA",
                                                            "NUCLEO FEEDBACK"};

typedef struct Game {
    DashMode mode;
    int menu;
    int select;
    int timer;
    bool adventure;
    bool new_best;
    bool save_dirty;
    uint32_t level_frames;
    uint32_t total_frames;
    uint32_t result_ms;
    int hud_tenths;
    int hud_notes;
    int hud_lives;
    int hud_hp;
    int hud_boss;
    int meter_spin;
    int meter_speed;
    int progress_x;
    DashSave save;
} Game;

static Game game;

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

static char *put_text(char *at, const char *text)
{
    while (*text != '\0') {
        *at++ = *text++;
    }
    *at = '\0';
    return at;
}

static const char *level_name(int index)
{
    return gs_italian() ? LEVEL_NAMES_IT[index] : DASH_LEVELS[index].name;
}

static void headline(int y, const char *text, int width, GsColor color, GsColor bg)
{
    if (gs_text_width(text, GS_FONT_BIG_2X) <= width) {
        gs_text_center(y, text, GS_FONT_BIG_2X, color, bg);
    } else {
        gs_text_center(y + 8, text, GS_FONT_BIG, color, bg);
    }
}

static char *put_number(char *at, uint32_t value, int digits)
{
    char tmp[12];
    int count = 0;
    do {
        tmp[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0 || count < digits);
    while (count > 0) {
        *at++ = tmp[--count];
    }
    *at = '\0';
    return at;
}

static void format_time(char *at, uint32_t ms)
{
    uint32_t tenths = ms / 100u;
    at = put_number(at, tenths / 600u, 1);
    at = put_text(at, ":");
    at = put_number(at, tenths / 10u % 60u, 2);
    at = put_text(at, ".");
    put_number(at, tenths % 10u, 1);
}

static uint32_t frames_ms(uint32_t frames)
{
    return frames * 1000u / FPS;
}

void dash_sound(int effect)
{
    switch (effect) {
    case SND_JUMP:
        gs_blip(420, 120, GS_WAVE_TRIANGLE, 60, 55);
        break;
    case SND_NOTE:
        gs_blip(1320, 70, GS_WAVE_SQUARE, 20, 30);
        break;
    case SND_SPRING:
        gs_blip(110, 260, GS_WAVE_SQUARE, 120, 70);
        break;
    case SND_HURT:
        gs_blip(300, 250, GS_WAVE_NOISE, -50, 70);
        break;
    case SND_POP:
        gs_blip(200, 140, GS_WAVE_NOISE, 0, 60);
        break;
    case SND_REV:
        gs_blip((uint16_t)(200 + dash_world.hero.charge * 20), 60, GS_WAVE_SQUARE, 40, 35);
        break;
    case SND_DASH:
        gs_blip(300, 300, GS_WAVE_TRIANGLE, 150, 70);
        break;
    case SND_LIFE:
        gs_blip(880, 320, GS_WAVE_SQUARE, 60, 60);
        break;
    case SND_CHECK:
        gs_blip(660, 200, GS_WAVE_TRIANGLE, 40, 60);
        break;
    case SND_CLEAR:
        gs_blip(523, 500, GS_WAVE_TRIANGLE, 100, 70);
        break;
    case SND_BOSS_HIT:
        gs_blip(150, 300, GS_WAVE_SQUARE, -60, 80);
        break;
    case SND_SCRATCH:
        gs_blip(900, 160, GS_WAVE_NOISE, -80, 55);
        break;
    default:
        gs_blip(600, 600, GS_WAVE_SQUARE, -100, 70);
        break;
    }
}

static void write_save(void)
{
    if (game.save_dirty && gs_write("save.bin", &game.save, sizeof game.save)) {
        game.save_dirty = false;
    }
}

static void apply_spin_setting(void)
{
    dash_spin_gain = (game.save.spare & SPIN_NORMAL_FLAG) != 0 ? SPIN_GAIN_NORMAL : SPIN_GAIN_STRONG;
}

static void read_save(void)
{
    DashSave save;
    if (gs_read("save.bin", 0, &save, sizeof save) && save.magic == SAVE_MAGIC) {
        game.save = save;
    } else {
        game.save = (DashSave){.magic = SAVE_MAGIC, .version = SAVE_VERSION};
    }
    apply_spin_setting();
}

static void draw_record(int cx, int cy, int r, int rot)
{
    if (!gs_begin(cx - r, cy - r, 2 * r + 1, 2 * r + 1, GS_NONE)) {
        return;
    }
    GsColor *buffer = gs_buffer();
    int w = 2 * r + 1;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy;
            GsColor c = HUD_BG;
            if (d2 <= r * r + r) {
                int s = (dx * dash_cos(rot) + dy * dash_sin(rot)) / 256;
                int t = (dy * dash_cos(rot) - dx * dash_sin(rot)) / 256;
                if (d2 <= 4) {
                    c = GS_RGB(10, 10, 10);
                } else if (d2 <= (r * r) / 9) {
                    c = iabs(t) <= 1 && s > 0 ? GS_RGB(200, 60, 40) : GS_RGB(255, 150, 50);
                } else if (iabs(t) < iabs(s) / 6 + 1 && d2 > (r * r) / 6) {
                    c = GS_RGB(130, 130, 150);
                } else {
                    c = (d2 / (r + 4)) % 2 != 0 ? GS_RGB(34, 34, 42) : GS_RGB(16, 16, 22);
                }
            }
            buffer[(dy + r) * w + dx + r] = c;
        }
    }
    gs_end();
}

static void draw_title_menu(void)
{
    bool normal = (game.save.spare & SPIN_NORMAL_FLAG) != 0;
    const char *const ITEMS[MENU_ITEMS] = {gs_tr("Adventure", "Avventura"), gs_tr("Time Attack", "Contro il tempo"),
                                           normal ? gs_tr("Spin: Normal", "Giro: normale") : gs_tr("Spin: Strong", "Giro: forte")};
    for (int i = 0; i < MENU_ITEMS; i++) {
        int y = 198 + i * 22;
        gs_fill(40, y - 2, 160, 22, i == game.menu ? GS_RGB(60, 30, 100) : HUD_BG);
        if (gs_begin(40, y - 2, 160, 22, GS_NONE)) {
            gs_text_center(y, ITEMS[i], GS_FONT_BIG, i == game.menu ? GOLD : DIM, GS_NONE);
            gs_end();
        }
    }
}

static void draw_title(void)
{
    char text[32];
    gs_clear(HUD_BG);
    for (int i = 0; i < 6; i++) {
        gs_fill(0, 150 + i * 6, GS_W, 2, GS_RGB(40 + i * 20, 20, 90 + i * 10));
    }
    gs_text_center(22, "VINYL", GS_FONT_BIG_3X, CYAN, HUD_BG);
    gs_text_center(74, "DASH", GS_FONT_BIG_3X, PINK, HUD_BG);
    draw_record(GS_W / 2, 160, 30, 0);
    draw_title_menu();
    if (game.save.best_total != 0) {
        char *at = put_text(text, gs_tr("Best run ", "Miglior corsa "));
        format_time(at, game.save.best_total);
        gs_text_center(266, text, GS_FONT_SMALL, GOLD, HUD_BG);
    }
    gs_text_center(286, gs_tr("Spin the wheel to roll", "Gira la rotella per correre"), GS_FONT_SMALL, DIM, HUD_BG);
    gs_text_center(302, gs_tr("OK jump    VOL- rev up", "OK salta    VOL- carica"), GS_FONT_SMALL, DIM, HUD_BG);
}

static void draw_select_line(int i)
{
    char text[40];
    int y = 76 + i * 34;
    bool on = i == game.select;
    gs_fill(16, y - 4, 208, 30, on ? GS_RGB(60, 30, 100) : HUD_BG);
    if (!gs_begin(16, y - 4, 208, 30, GS_NONE)) {
        return;
    }
    if (i == DASH_LEVEL_COUNT) {
        gs_text_center(y, gs_tr("Back", "Indietro"), GS_FONT_BIG, on ? GOLD : DIM, GS_NONE);
    } else {
        char *at = put_text(text, ACT_LABELS[i]);
        at = put_text(at, "  ");
        put_text(at, level_name(i));
        gs_text(24, y - 2, text, GS_FONT_SMALL, on ? GOLD : INK, GS_NONE);
        if (game.save.best[i] != 0) {
            format_time(text, game.save.best[i]);
        } else {
            put_text(text, "--:--.-");
        }
        gs_text(24, y + 11, text, GS_FONT_SMALL, on ? CYAN : DIM, GS_NONE);
    }
    gs_end();
}

static void draw_select(void)
{
    gs_clear(HUD_BG);
    headline(18, gs_tr("TIME ATTACK", "CONTRO IL TEMPO"), GS_W - 8, PINK, HUD_BG);
    for (int i = 0; i < SELECT_ITEMS; i++) {
        draw_select_line(i);
    }
    gs_text_center(296, gs_tr("VOL+ in a run: restart", "VOL+ in corsa: ricomincia"), GS_FONT_SMALL, DIM, HUD_BG);
}

static void hud_time(bool force)
{
    uint32_t ms = frames_ms(game.level_frames);
    int tenths = (int)(ms / 100u);
    if (!force && tenths == game.hud_tenths) {
        return;
    }
    game.hud_tenths = tenths;
    char text[16];
    format_time(text, ms);
    if (gs_begin(80, 4, 80, 20, HUD_BG)) {
        gs_text_center(5, text, GS_FONT_BIG, INK, GS_NONE);
        gs_end();
    }
}

static void mini_disc(int cx, int cy, bool full)
{
    if (gs_begin(cx - 5, cy - 5, 11, 11, HUD_BG)) {
        gs_disc(cx, cy, 5, full ? GS_RGB(30, 30, 38) : OFF);
        gs_disc(cx, cy, 2, full ? GS_RGB(255, 150, 50) : GS_RGB(70, 60, 90));
        gs_end();
    }
}

static void hud_status(bool force)
{
    const DashWorld *w = &dash_world;
    char text[16];
    if (force || game.hud_hp != w->hero.hp) {
        game.hud_hp = w->hero.hp;
        for (int i = 0; i < 3; i++) {
            mini_disc(40 + i * 13, 14, i < w->hero.hp);
        }
    }
    if (force || game.hud_notes != (int)w->notes) {
        game.hud_notes = (int)w->notes;
        put_number(text, w->notes % 1000u, 3);
        if (gs_begin(164, 4, 40, 20, HUD_BG)) {
            const DashSprite *note = &DASH_SPRITES[SPR_NOTE0];
            for (int y = 0; y < note->h; y++) {
                for (int x = 0; x < note->w; x++) {
                    if (note->px[y * note->w + x] != 0xF81F) {
                        gs_pixel(164 + x, 8 + y, note->px[y * note->w + x]);
                    }
                }
            }
            gs_text(178, 5, text, GS_FONT_SMALL, GOLD, GS_NONE);
            gs_end();
        }
    }
    if (force || game.hud_lives != w->lives) {
        game.hud_lives = w->lives;
        if (gs_begin(206, 4, 34, 20, HUD_BG)) {
            if (game.adventure) {
                char *at = put_text(text, "x");
                put_number(at, (uint32_t)(w->lives < 0 ? 0 : w->lives), 1);
                gs_text(212, 5, text, GS_FONT_SMALL, INK, GS_NONE);
            } else {
                gs_text(212, 5, gs_tr("TA", "CT"), GS_FONT_SMALL, PINK, GS_NONE);
            }
            gs_end();
        }
    }
}

static void draw_hud(void)
{
    gs_fill(0, 0, GS_W, HUD_H, HUD_BG);
    gs_fill(0, HUD_H - 1, GS_W, 1, GS_RGB(80, 50, 130));
    gs_text(4, 6, ACT_LABELS[dash_world.level_index], GS_FONT_SMALL, CYAN, HUD_BG);
    hud_time(true);
    hud_status(true);
}

static GsColor speed_color(int i)
{
    return i < 9 ? GS_RGB(80, 230, 120) : i < 13 ? GS_RGB(255, 210, 60) : GS_RGB(255, 70, 80);
}

static void meter(int y, int value, bool spin, int sign)
{
    for (int i = 0; i < METER_SEGMENTS; i++) {
        GsColor c = OFF;
        if (i < value) {
            c = spin ? (sign >= 0 ? CYAN : PINK) : speed_color(i);
        }
        gs_fill(METER_X + i * 11, y, 9, 10, c);
    }
}

static void deck_meters(bool force)
{
    const Hero *hero = &dash_world.hero;
    int target = dash_run_target(hero->spin);
    int spin = iabs(target) * METER_SEGMENTS / 2048;
    spin = spin > METER_SEGMENTS ? METER_SEGMENTS : spin;
    int sign = target >= 0 ? 1 : -1;
    int speed_q8 = hero->ground || hero->loop >= 0 ? hero->gsp : hero->vx;
    int speed = iabs(speed_q8) * METER_SEGMENTS / (14 * FP);
    speed = speed > METER_SEGMENTS ? METER_SEGMENTS : speed;
    int spin_key = spin * sign;
    if (force || spin_key != game.meter_spin) {
        meter(DECK_Y + 8, spin, true, sign);
        game.meter_spin = spin_key;
    }
    if (force || speed != game.meter_speed) {
        meter(DECK_Y + 26, speed, false, 1);
        game.meter_speed = speed;
    }
}

static void deck_progress(bool force)
{
    const DashWorld *w = &dash_world;
    int y = DECK_Y + 52;
    if (w->level_index == DASH_BOSS_LEVEL) {
        if (force || game.hud_boss != w->boss_hp) {
            game.hud_boss = w->boss_hp;
            for (int i = 0; i < 6; i++) {
                gs_fill(PROGRESS_X + 72 + i * 24, y - 4, 20, 9, i < w->boss_hp ? PINK : OFF);
            }
        }
        return;
    }
    int x = PROGRESS_X + (int)((w->hero.x >> 8) * PROGRESS_W / w->width);
    if (!force && x == game.progress_x) {
        return;
    }
    int old = force ? x : game.progress_x;
    game.progress_x = x;
    int left = (old < x ? old : x) - 4;
    int right = (old < x ? x : old) + 4;
    if (gs_begin(left, y - 4, right - left + 1, 9, DECK_BG)) {
        gs_fill(PROGRESS_X, y, PROGRESS_W, 1, DIM);
        for (int i = 0; i < w->level->object_count; i++) {
            const DashObjectDef *d = &w->level->objects[i];
            if (d->kind == OBJ_CHECKPOINT || d->kind == OBJ_GOAL) {
                int tx = PROGRESS_X + d->x * PROGRESS_W / w->width;
                gs_fill(tx, y - 3, 2, 7, d->kind == OBJ_GOAL ? GOLD : CYAN);
            }
        }
        gs_disc(x, y, 3, GS_RGB(255, 150, 50));
        gs_end();
    }
}

static void draw_deck(void)
{
    gs_fill(0, DECK_Y, GS_W, GS_H - DECK_Y, DECK_BG);
    gs_fill(0, DECK_Y, GS_W, 1, GS_RGB(80, 50, 130));
    gs_text(6, DECK_Y + 6, gs_tr("SPIN", "GIRO"), GS_FONT_SMALL, DIM, DECK_BG);
    gs_text(6, DECK_Y + 24, gs_tr("SPEED", "VEL."), GS_FONT_SMALL, DIM, DECK_BG);
    if (dash_world.level_index == DASH_BOSS_LEVEL) {
        gs_text(PROGRESS_X, DECK_Y + 45, "BOSS", GS_FONT_SMALL, PINK, DECK_BG);
    } else {
        gs_fill(PROGRESS_X, DECK_Y + 52, PROGRESS_W, 1, DIM);
    }
    gs_text_center(DECK_Y + 64, gs_tr("OK jump   VOL- rev   wheel roll", "OK salta   VOL- carica   rotella corri"), GS_FONT_SMALL, GS_RGB(110, 100, 150), DECK_BG);
    deck_meters(true);
    deck_progress(true);
}

static void panel(int y, int h)
{
    gs_fill(20, y, 200, h, GS_RGB(255, 255, 255));
    gs_fill(22, y + 2, 196, h - 4, GS_RGB(24, 16, 44));
}

static void draw_intro(void)
{
    char text[32];
    panel(PF_Y + 60, 80);
    char *at = put_text(text, gs_tr("ACT ", "ATTO "));
    put_text(at, ACT_LABELS[dash_world.level_index]);
    gs_text_center(PF_Y + 70, text, GS_FONT_BIG_2X, GOLD, GS_RGB(24, 16, 44));
    gs_text_center(PF_Y + 108, gs_tr(dash_world.level->name, LEVEL_NAMES_IT[dash_world.level_index]), GS_FONT_BIG, CYAN, GS_RGB(24, 16, 44));
}

static void draw_result(void)
{
    char text[40];
    GsColor bg = GS_RGB(24, 16, 44);
    panel(PF_Y + 30, 150);
    bool boss = dash_world.level_index == DASH_BOSS_LEVEL;
    headline(PF_Y + 40, boss ? gs_tr("BOSS DOWN!", "BOSS SCONFITTO!") : gs_tr("ACT CLEAR", "ATTO COMPLETATO"), 208, GOLD, bg);
    char *at = put_text(text, gs_tr("Time ", "Tempo "));
    format_time(at, game.result_ms);
    gs_text_center(PF_Y + 80, text, GS_FONT_BIG, INK, bg);
    at = put_text(text, gs_tr("Best ", "Record "));
    format_time(at, game.save.best[dash_world.level_index]);
    gs_text_center(PF_Y + 102, text, GS_FONT_SMALL, game.new_best ? GOLD : DIM, bg);
    if (game.new_best) {
        gs_text_center(PF_Y + 118, gs_tr("NEW RECORD!", "NUOVO RECORD!"), GS_FONT_SMALL, PINK, bg);
    }
    at = put_text(text, gs_tr("Notes ", "Note "));
    put_number(at, dash_world.level_notes, 1);
    gs_text_center(PF_Y + 134, text, GS_FONT_SMALL, CYAN, bg);
    gs_text_center(PF_Y + 154, game.adventure ? gs_tr("OK: next", "OK: avanti") : gs_tr("OK: retry  VOL+: menu", "OK: riprova  VOL+: menu"), GS_FONT_SMALL, DIM, bg);
}

static void draw_end(void)
{
    char text[40];
    GsColor bg = GS_RGB(24, 16, 44);
    panel(PF_Y + 30, 150);
    bool won = game.mode == MODE_WIN;
    headline(PF_Y + 42, won ? gs_tr("ALL CLEAR", "TUTTO COMPLETATO") : gs_tr("GAME OVER", "FINE PARTITA"), 208, won ? GOLD : PINK, bg);
    if (won) {
        char *at = put_text(text, gs_tr("Run ", "Corsa "));
        format_time(at, frames_ms(game.total_frames));
        gs_text_center(PF_Y + 84, text, GS_FONT_BIG, INK, bg);
        at = put_text(text, gs_tr("Best run ", "Miglior corsa "));
        format_time(at, game.save.best_total);
        gs_text_center(PF_Y + 108, text, GS_FONT_SMALL, game.new_best ? GOLD : DIM, bg);
        at = put_text(text, gs_tr("Notes ", "Note "));
        put_number(at, dash_world.notes, 1);
        gs_text_center(PF_Y + 126, text, GS_FONT_SMALL, CYAN, bg);
    }
    gs_text_center(PF_Y + 154, gs_tr("OK: title", "OK: titolo"), GS_FONT_SMALL, DIM, bg);
}

static void redraw(void)
{
    if (game.mode == MODE_TITLE) {
        draw_title();
        return;
    }
    if (game.mode == MODE_SELECT) {
        draw_select();
        return;
    }
    draw_hud();
    draw_deck();
    draw_mark_all();
    draw_playfield();
    if (game.mode == MODE_INTRO) {
        draw_intro();
    } else if (game.mode == MODE_CLEAR) {
        draw_result();
    } else if (game.mode == MODE_OVER || game.mode == MODE_WIN) {
        draw_end();
    }
}

static void begin_level(int level, bool keep)
{
    world_load(level, keep);
    game.level_frames = 0;
    game.mode = MODE_INTRO;
    game.timer = INTRO_FRAMES;
    gs_redraw();
}

static void begin_adventure(void)
{
    dash_world.notes = 0;
    dash_world.lives = START_LIVES;
    game.adventure = true;
    game.total_frames = 0;
    begin_level(0, true);
}

static void finish_level(void)
{
    int index = dash_world.level_index;
    game.result_ms = frames_ms(game.level_frames);
    game.total_frames += game.level_frames;
    game.new_best = game.save.best[index] == 0 || game.result_ms < game.save.best[index];
    if (game.new_best) {
        game.save.best[index] = game.result_ms;
    }
    game.save.cleared = (uint16_t)(game.save.cleared | (1u << index));
    game.save_dirty = true;
    if (game.adventure && index == DASH_BOSS_LEVEL) {
        uint32_t total = frames_ms(game.total_frames);
        game.new_best = game.save.best_total == 0 || total < game.save.best_total;
        if (game.new_best) {
            game.save.best_total = total;
        }
        game.mode = MODE_WIN;
    } else {
        game.mode = MODE_CLEAR;
    }
    write_save();
    gs_redraw();
}

static void start(void)
{
    game = (Game){.mode = MODE_TITLE};
    read_save();
    draw_init();
    world_load(0, false);
}

static void play_frame(const GsInput *input)
{
    DashControls controls = {
        .wheel = input->wheel,
        .jump_down = (input->down & GS_BTN_OK) != 0,
        .jump_pressed = (input->pressed & GS_BTN_OK) != 0,
        .rev_down = (input->down & GS_BTN_DOWN) != 0,
    };
    if (game.mode == MODE_DYING) {
        controls = (DashControls){0};
    }
    world_step(&controls);
    game.level_frames++;
    draw_playfield();
    hud_time(false);
    hud_status(false);
    deck_meters(false);
    deck_progress(false);
    if (game.mode == MODE_PLAY && dash_world.cleared) {
        finish_level();
        return;
    }
    if (game.mode == MODE_PLAY && dash_world.died) {
        game.mode = MODE_DYING;
        game.timer = DYING_FRAMES;
        return;
    }
    if (game.mode == MODE_DYING && --game.timer <= 0) {
        if (game.adventure) {
            dash_world.lives--;
            if (dash_world.lives < 0) {
                dash_world.lives = 0;
                game.mode = MODE_OVER;
                gs_redraw();
                return;
            }
        }
        world_respawn();
        game.mode = MODE_PLAY;
        gs_redraw();
    }
}

static void title_frame(const GsInput *input)
{
    if (input->wheel != 0) {
        game.menu = (game.menu + MENU_ITEMS + (input->wheel > 0 ? 1 : -1)) % MENU_ITEMS;
        draw_title_menu();
    }
    draw_record(GS_W / 2, 160, 30, (int)(input->frame * 3u));
    if ((input->pressed & GS_BTN_OK) != 0) {
        if (game.menu == 0) {
            begin_adventure();
        } else if (game.menu == 2) {
            game.save.spare ^= SPIN_NORMAL_FLAG;
            game.save_dirty = true;
            apply_spin_setting();
            write_save();
            draw_title_menu();
        } else {
            game.mode = MODE_SELECT;
            game.select = 0;
            gs_redraw();
        }
    }
}

static void select_frame(const GsInput *input)
{
    if (input->wheel != 0) {
        int old = game.select;
        game.select = (game.select + SELECT_ITEMS + (input->wheel > 0 ? 1 : -1)) % SELECT_ITEMS;
        draw_select_line(old);
        draw_select_line(game.select);
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        if (game.select == DASH_LEVEL_COUNT) {
            game.mode = MODE_TITLE;
            gs_redraw();
            return;
        }
        game.adventure = false;
        begin_level(game.select, false);
    }
}

static void frame(const GsInput *input)
{
    if ((input->held & GS_BTN_UP) != 0 && game.mode != MODE_PLAY) {
        gs_sound_enable(!gs_sound_enabled());
    }
    bool ok = (input->pressed & GS_BTN_OK) != 0;
    switch (game.mode) {
    case MODE_TITLE:
        title_frame(input);
        break;
    case MODE_SELECT:
        select_frame(input);
        break;
    case MODE_INTRO:
        if (--game.timer <= 0 || (ok && game.timer < INTRO_FRAMES - 10)) {
            game.mode = MODE_PLAY;
            draw_mark_all();
            draw_playfield();
        }
        break;
    case MODE_PLAY:
        if (!game.adventure && (input->pressed & GS_BTN_UP) != 0) {
            begin_level(dash_world.level_index, false);
            break;
        }
        play_frame(input);
        break;
    case MODE_DYING:
        play_frame(input);
        break;
    case MODE_CLEAR:
        if (ok) {
            if (game.adventure) {
                begin_level(dash_world.level_index + 1, true);
            } else {
                begin_level(dash_world.level_index, false);
            }
        } else if (!game.adventure && (input->pressed & GS_BTN_UP) != 0) {
            game.mode = MODE_SELECT;
            gs_redraw();
        }
        break;
    default:
        if (ok) {
            game.mode = MODE_TITLE;
            game.menu = 0;
            gs_redraw();
        }
        break;
    }
}

static void leave(void)
{
    write_save();
}

int dash_mode(void)
{
    return (int)game.mode;
}

const GsGame dash_game = {.fps = FPS,
                          .background = GS_RGB(14, 10, 28),
                          .start = start,
                          .frame = frame,
                          .redraw = redraw,
                          .leave = leave};

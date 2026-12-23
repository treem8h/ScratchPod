#include <stddef.h>

#include "quiz.h"
#include "sprites.h"

enum {
    SAVE_MAGIC = 0x5A495551,
    SAVE_VERSION = 1,
    BANK_HEADER = 44,
    BANK_VERSION = 1,
    HUD_H = 20,
    PANEL_X = 8,
    PANEL_Y = 52,
    PANEL_W = 224,
    PANEL_H = 108,
    TEXT_W = 210,
    BUTTON_X = 8,
    BUTTON_Y = 166,
    BUTTON_W = 224,
    BUTTON_H = 30,
    BUTTON_STEP = 33,
    BUTTON_TEXT_X = 34,
    BUTTON_TEXT_W = 184,
    TIMER_X = 28,
    TIMER_Y = 304,
    TIMER_W = 200,
    TIMER_H = 10,
    BANNER_Y = 298,
    WHEEL_X = 120,
    WHEEL_Y = 160,
    WHEEL_R = 80,
    NEEDLE_R = 98,
    NEEDLE_BOX = 15,
    TITLE_WHEEL_Y = 110,
    TITLE_WHEEL_R = 50,
    MENU_Y = 172,
    MENU_STEP = 26,
    ANGLE_FULL = 360 * 16,
    SPEED_MAX = 900,
    SETTLE_FRAMES = 36
};

enum {
    STYLE_NORMAL,
    STYLE_SELECTED,
    STYLE_CORRECT,
    STYLE_WRONG,
    STYLE_DIM
};

static const GsColor BG = GS_RGB(22, 18, 40);
static const GsColor HUD_BG = GS_RGB(34, 30, 60);
static const GsColor PANEL_BG = GS_RGB(32, 28, 58);
static const GsColor INK = GS_RGB(255, 255, 255);
static const GsColor DIM = GS_RGB(150, 146, 180);
static const GsColor FAINT = GS_RGB(70, 66, 96);
static const GsColor GOLD = GS_RGB(255, 205, 60);
static const GsColor GOOD = GS_RGB(80, 220, 120);
static const GsColor BAD = GS_RGB(255, 90, 90);
static const GsColor VINYL = GS_RGB(34, 34, 42);
static const GsColor RIM = GS_RGB(14, 14, 18);
static const GsColor LABEL = GS_RGB(244, 238, 222);
static const GsColor TRACK = GS_RGB(44, 40, 70);

static const GsColor CAT_COLOR[QUIZ_CATEGORIES] = {
    GS_RGB(232, 52, 64),  GS_RGB(150, 84, 232), GS_RGB(44, 178, 84),
    GS_RGB(250, 132, 36), GS_RGB(36, 172, 232), GS_RGB(246, 202, 36),
};
static const char *const CAT_NAME[QUIZ_CATEGORIES] = {
    "Musica italiana",          "Musica internazionale",        "Storia e geografia d'Italia",
    "Arte, letteratura e cinema", "Scienza, natura e tecnologia", "Sport e tempo libero",
};
static const GsSprite *const BADGE[QUIZ_CATEGORIES] = {&BADGE0, &BADGE1, &BADGE2, &BADGE3, &BADGE4, &BADGE5};
static const GsSprite *const GLYPH[QUIZ_CATEGORIES] = {&GLYPH0, &GLYPH1, &GLYPH2, &GLYPH3, &GLYPH4, &GLYPH5};
static const GsColor PLAYER_COLOR[QUIZ_MAX_PLAYERS] = {
    GS_RGB(255, 120, 96), GS_RGB(96, 184, 255), GS_RGB(156, 226, 84), GS_RGB(206, 146, 255),
};
static const char *const PLAYER_NAME[QUIZ_MAX_PLAYERS] = {"Giocatore 1", "Giocatore 2", "Giocatore 3", "Giocatore 4"};
static const uint16_t DIFF_POINTS[3] = {100, 150, 200};
static const char *const MENU_ITEMS[4] = {"Solo", "Passa e gioca", "Sfida rapida", "Suoni"};
static const char *const PLAYER_ITEMS[4] = {"2 giocatori", "3 giocatori", "4 giocatori", "Indietro"};
static const char LETTERS[4][2] = {"A", "B", "C", "D"};

static const int16_t SINE[91] = {
    0,     286,   572,   857,   1143,  1428,  1713,  1997,  2280,  2563,  2845,  3126,  3406,  3686,
    3964,  4240,  4516,  4790,  5063,  5334,  5604,  5872,  6138,  6402,  6664,  6924,  7182,  7438,
    7692,  7943,  8192,  8438,  8682,  8923,  9162,  9397,  9630,  9860,  10087, 10311, 10531, 10749,
    10963, 11174, 11381, 11585, 11786, 11982, 12176, 12365, 12551, 12733, 12911, 13085, 13255, 13421,
    13583, 13741, 13894, 14044, 14189, 14330, 14466, 14598, 14726, 14849, 14968, 15082, 15191, 15296,
    15396, 15491, 15582, 15668, 15749, 15826, 15897, 15964, 16026, 16083, 16135, 16182, 16225, 16262,
    16294, 16322, 16344, 16362, 16374, 16382, 16384,
};

#define H GS_RGB(255, 70, 96)
static const GsColor HEART_PIXELS[8 * 8] = {
    0, H, H, 0, 0, H, H, 0, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H, H,
    0, H, H, H, H, H, H, 0, 0, 0, H, H, H, H, 0, 0, 0, 0, 0, H, H, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
#undef H
static const uint8_t HEART_MASK[8] = {0x66, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C, 0x18, 0x00};
static const GsSprite HEART = {8, 8, HEART_PIXELS, HEART_MASK};

typedef struct Text {
    char s[64];
    int n;
} Text;

static QuizState quiz;
static char scratch[QUIZ_RECORD_MAX + 1];

QuizState *quiz_state(void)
{
    return &quiz;
}

static int clamp_int(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

static void tx_reset(Text *text)
{
    text->n = 0;
    text->s[0] = '\0';
}

static void tx_add(Text *text, const char *more)
{
    while (*more != '\0' && text->n < (int)sizeof text->s - 1) {
        text->s[text->n++] = *more++;
    }
    text->s[text->n] = '\0';
}

static void tx_num(Text *text, uint32_t value)
{
    char digits[11];
    int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0);
    while (count > 0 && text->n < (int)sizeof text->s - 1) {
        text->s[text->n++] = digits[--count];
    }
    text->s[text->n] = '\0';
}

static uint32_t read_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

static uint16_t read_u16(const uint8_t *bytes)
{
    return (uint16_t)(bytes[0] | (bytes[1] << 8));
}

static int sine(int degrees)
{
    degrees %= 360;
    if (degrees < 0) {
        degrees += 360;
    }
    if (degrees <= 90) {
        return SINE[degrees];
    }
    if (degrees <= 180) {
        return SINE[180 - degrees];
    }
    if (degrees <= 270) {
        return -SINE[degrees - 180];
    }
    return -SINE[360 - degrees];
}

static int cosine(int degrees)
{
    return sine(degrees + 90);
}

static GsColor shade(GsColor color, int amount)
{
    int red = ((color >> 11) & 31) * amount / 256;
    int green = ((color >> 5) & 63) * amount / 256;
    int blue = (color & 31) * amount / 256;
    red = red > 31 ? 31 : red;
    green = green > 63 ? 63 : green;
    blue = blue > 31 ? 31 : blue;
    return (GsColor)((red << 11) | (green << 5) | blue);
}

static GsColor mix(GsColor a, GsColor b, int amount)
{
    int red = (((a >> 11) & 31) * (256 - amount) + ((b >> 11) & 31) * amount) / 256;
    int green = (((a >> 5) & 63) * (256 - amount) + ((b >> 5) & 63) * amount) / 256;
    int blue = ((a & 31) * (256 - amount) + (b & 31) * amount) / 256;
    return (GsColor)((red << 11) | (green << 5) | blue);
}

static bool seen(int index)
{
    return (quiz.save.seen[index >> 3] & (1u << (index & 7))) != 0;
}

static void set_seen(int index, bool on)
{
    uint8_t bit = (uint8_t)(1u << (index & 7));
    if (on) {
        quiz.save.seen[index >> 3] |= bit;
    } else {
        quiz.save.seen[index >> 3] &= (uint8_t)~bit;
    }
    quiz.save_dirty = true;
}

int quiz_seen_count(void)
{
    int count = 0;
    for (int i = 0; i < quiz.count; i++) {
        count += seen(i);
    }
    return count;
}

static bool load_bank(void)
{
    uint8_t header[BANK_HEADER];
    if (!gs_read("domande.bin", 0, header, sizeof header)) {
        return false;
    }
    if (header[0] != 'Q' || header[1] != 'Z' || header[2] != 'I' || header[3] != 'T' ||
        read_u16(&header[4]) != BANK_VERSION) {
        return false;
    }
    uint16_t count = read_u16(&header[6]);
    if (count == 0 || count > QUIZ_MAX_QUESTIONS) {
        return false;
    }
    quiz.count = count;
    quiz.bank = read_u32(&header[8]);
    quiz.meta_offset = read_u32(&header[12]);
    quiz.index_offset = read_u32(&header[16]);
    for (int i = 0; i < QUIZ_CATEGORIES; i++) {
        quiz.cat_first[i] = read_u16(&header[20 + 2 * i]);
        quiz.cat_count[i] = read_u16(&header[32 + 2 * i]);
        if (quiz.cat_first[i] + quiz.cat_count[i] > count) {
            return false;
        }
    }
    return gs_read("domande.bin", quiz.meta_offset, quiz.meta, count);
}

bool quiz_load(int index)
{
    if (index < 0 || index >= quiz.count) {
        return false;
    }
    uint8_t offsets[8];
    if (!gs_read("domande.bin", quiz.index_offset + 4u * (uint32_t)index, offsets, sizeof offsets)) {
        return false;
    }
    uint32_t start = read_u32(&offsets[0]);
    uint32_t end = read_u32(&offsets[4]);
    if (end <= start || end - start > QUIZ_RECORD_MAX) {
        return false;
    }
    uint32_t length = end - start;
    if (!gs_read("domande.bin", start, quiz.record, length)) {
        return false;
    }
    quiz.record[length] = '\0';
    int part = 0;
    quiz.text[0] = quiz.record;
    for (uint32_t i = 0; i < length && part < 5; i++) {
        if (quiz.record[i] == '\0') {
            part++;
            if (part < 5) {
                quiz.text[part] = &quiz.record[i + 1];
            }
        }
    }
    return part == 5 && quiz.record[length - 1] == '\0';
}

static bool level_wants(int difficulty, int level)
{
    if (level == QUIZ_LEVEL_NORMAL) {
        return difficulty <= 1;
    }
    if (level == QUIZ_LEVEL_SLICE) {
        return difficulty >= 1;
    }
    return true;
}

static int choose(int category, int level)
{
    int first = quiz.cat_first[category];
    int last = first + quiz.cat_count[category];
    int found = 0;
    for (int i = first; i < last; i++) {
        found += !seen(i) && level_wants(quiz.meta[i] & 15, level);
    }
    if (found == 0) {
        return -1;
    }
    int pick = (int)gs_rand_below((uint32_t)found);
    for (int i = first; i < last; i++) {
        if (!seen(i) && level_wants(quiz.meta[i] & 15, level) && pick-- == 0) {
            return i;
        }
    }
    return -1;
}

int quiz_pick(int category, int level)
{
    if (category < 0 || category >= QUIZ_CATEGORIES || quiz.cat_count[category] == 0) {
        return -1;
    }
    int index = choose(category, level);
    if (index < 0) {
        index = choose(category, QUIZ_LEVEL_ANY);
    }
    if (index < 0) {
        int first = quiz.cat_first[category];
        for (int i = first; i < first + quiz.cat_count[category]; i++) {
            set_seen(i, false);
        }
        index = choose(category, level);
    }
    if (index >= 0) {
        set_seen(index, true);
    }
    return index;
}

uint32_t quiz_points(int difficulty, int frames_left)
{
    int seconds = clamp_int(frames_left, 0, QUIZ_TIME_FRAMES) / 30;
    return DIFF_POINTS[clamp_int(difficulty, 0, 2)] + (uint32_t)seconds * 5u;
}

static int measure(const char *text, int start, int length, int font)
{
    for (int i = 0; i < length; i++) {
        scratch[i] = text[start + i];
    }
    scratch[length] = '\0';
    return gs_text_width(scratch, font);
}

int quiz_wrap(const char *text, int font, int width, uint8_t *starts, uint8_t *lengths, int max_lines)
{
    int pos = 0;
    int lines = 0;
    for (;;) {
        while (text[pos] == ' ') {
            pos++;
        }
        if (text[pos] == '\0') {
            return lines;
        }
        if (lines == max_lines || pos > QUIZ_RECORD_MAX) {
            return max_lines + 1;
        }
        int line_start = pos;
        int fit = -1;
        int end = pos;
        for (;;) {
            while (text[end] != ' ' && text[end] != '\0') {
                end++;
            }
            if (fit >= 0 && measure(text, line_start, end - line_start, font) > width) {
                break;
            }
            fit = end;
            if (text[end] == '\0') {
                break;
            }
            while (text[end] == ' ') {
                end++;
            }
        }
        starts[lines] = (uint8_t)line_start;
        lengths[lines] = (uint8_t)(fit - line_start);
        lines++;
        pos = fit;
    }
}

static void draw_line_part(int x, int y, const char *text, int start, int length, int font, GsColor color,
                           bool center)
{
    for (int i = 0; i < length; i++) {
        scratch[i] = text[start + i];
    }
    scratch[length] = '\0';
    if (center) {
        gs_text_center(y, scratch, font, color, GS_NONE);
    } else {
        gs_text(x, y, scratch, font, color, GS_NONE);
    }
}

static int sector(int dx, int dy)
{
    int base = 0;
    if (dx < 0 || (dx == 0 && dy > 0)) {
        dx = -dx;
        dy = -dy;
        base = 3;
    }
    if (dx * 512 + dy * 887 < 0) {
        return base;
    }
    if (-dx * 512 + dy * 887 < 0) {
        return base + 1;
    }
    return base + 2;
}

static bool on_border(int dx, int dy)
{
    int a = dx * 1024;
    int b = dx * 512 + dy * 887;
    int c = -dx * 512 + dy * 887;
    return (a > -1024 && a < 1024) || (b > -1024 && b < 1024) || (c > -1024 && c < 1024);
}

static void draw_vinyl(int cx, int cy, int radius, uint8_t lit, int highlight, GsColor bg)
{
    GsColor face[QUIZ_CATEGORIES][2];
    for (int i = 0; i < QUIZ_CATEGORIES; i++) {
        GsColor base = (lit & (1u << i)) != 0 ? CAT_COLOR[i] : mix(VINYL, CAT_COLOR[i], 40);
        if (highlight >= 0 && i != highlight) {
            base = mix(base, VINYL, 170);
        }
        face[i][0] = base;
        face[i][1] = shade(base, 200);
    }
    int label = radius * 30 / 100;
    int size = 2 * radius + 1;
    int rows = GS_BOX_PIXELS / size;
    for (int top = 0; top < size; top += rows) {
        int h = size - top < rows ? size - top : rows;
        GsColor *buffer = gs_buffer();
        for (int row = 0; row < h; row++) {
            int dy = top + row - radius;
            int r = 0;
            for (int x = 0; x < size; x++) {
                int dx = x - radius;
                int d2 = dx * dx + dy * dy;
                while ((r + 1) * (r + 1) <= d2) {
                    r++;
                }
                while (r * r > d2) {
                    r--;
                }
                GsColor color;
                if (r > radius) {
                    color = bg;
                } else if (r >= radius - 2) {
                    color = RIM;
                } else if (r <= 2) {
                    color = RIM;
                } else if (r <= label) {
                    color = r >= label - 1 ? RIM : LABEL;
                } else if (on_border(dx, dy)) {
                    color = RIM;
                } else {
                    int slice = sector(dx, dy);
                    bool groove = r < radius - 5 && r > label + 3 && r % 5 == 0;
                    color = face[slice][groove ? 1 : 0];
                }
                buffer[row * size + x] = color;
            }
        }
        gs_blit(cx - radius, cy - radius + top, size, h, buffer);
    }
}

static void draw_stickers(int cx, int cy, int radius, uint8_t marked)
{
    int distance = radius * 64 / 100;
    for (int i = 0; i < QUIZ_CATEGORIES; i++) {
        int degrees = 30 + 60 * i;
        int x = cx + (sine(degrees) * distance + 8192) / 16384;
        int y = cy - (cosine(degrees) * distance + 8192) / 16384;
        gs_disc(x, y, 11, (marked & (1u << i)) != 0 ? GOLD : RIM);
        gs_disc(x, y, 9, RIM);
        gs_sprite(GLYPH[i], x - 8, y - 8);
    }
}

static void slice_dots(int x, int y, uint8_t slices, GsColor bg)
{
    for (int i = 0; i < QUIZ_CATEGORIES; i++) {
        int cx = x + i * 11;
        if ((slices & (1u << i)) != 0) {
            gs_disc(cx, y, 4, CAT_COLOR[i]);
        } else {
            gs_disc(cx, y, 4, FAINT);
            gs_disc(cx, y, 2, bg);
        }
    }
}

static const QuizPlayer *current(void)
{
    return &quiz.player[quiz.turn];
}

static void draw_hud(void)
{
    Text text;
    gs_fill(0, 0, GS_W, HUD_H, HUD_BG);
    gs_line(0, HUD_H - 1, GS_W - 1, HUD_H - 1, FAINT);
    if (quiz.mode == QUIZ_RAPID) {
        gs_text(6, 3, "Sfida rapida", GS_FONT_SMALL, GOLD, HUD_BG);
        tx_reset(&text);
        tx_add(&text, "Domanda ");
        tx_num(&text, (uint32_t)(quiz.asked + (quiz.screen == QUIZ_REVEAL ? 0 : 1)));
        tx_add(&text, "/10");
        gs_text(96, 3, text.s, GS_FONT_SMALL, DIM, HUD_BG);
    } else if (quiz.mode == QUIZ_SOLO) {
        gs_text(6, 3, "Solo", GS_FONT_SMALL, PLAYER_COLOR[0], HUD_BG);
        for (int i = 0; i < QUIZ_SOLO_LIVES; i++) {
            if (i < quiz.lives) {
                gs_sprite(&HEART, 40 + i * 11, 6);
            } else {
                gs_fill(41 + i * 11, 8, 6, 2, FAINT);
            }
        }
        slice_dots(88, 10, current()->slices, HUD_BG);
    } else {
        gs_text(6, 3, PLAYER_NAME[quiz.turn], GS_FONT_SMALL, PLAYER_COLOR[quiz.turn], HUD_BG);
        slice_dots(88, 10, current()->slices, HUD_BG);
    }
    tx_reset(&text);
    tx_num(&text, current()->score);
    gs_text(GS_W - 6 - gs_text_width(text.s, GS_FONT_SMALL), 3, text.s, GS_FONT_SMALL, INK, HUD_BG);
}

static void rounded(int x, int y, int w, int h, GsColor color)
{
    gs_fill(x + 2, y, w - 4, h, color);
    gs_fill(x, y + 2, w, h - 4, color);
    gs_fill(x + 1, y + 1, w - 2, h - 2, color);
}

static int button_style(int slot)
{
    if (quiz.screen == QUIZ_REVEAL) {
        if (quiz.order[slot] == 0) {
            return STYLE_CORRECT;
        }
        return slot == quiz.chosen ? STYLE_WRONG : STYLE_DIM;
    }
    return slot == quiz.selected ? STYLE_SELECTED : STYLE_NORMAL;
}

static void draw_button(int slot)
{
    static const GsColor FILL[5] = {GS_RGB(54, 56, 84), GS_RGB(44, 112, 232), GS_RGB(38, 164, 80),
                                    GS_RGB(206, 48, 60), GS_RGB(36, 34, 54)};
    int style = button_style(slot);
    GsColor fill = FILL[style];
    GsColor ink = style == STYLE_DIM ? GS_RGB(120, 116, 150) : INK;
    const char *answer = quiz.text[1 + quiz.order[slot]];
    uint8_t starts[3];
    uint8_t lengths[3];
    int lines = quiz_wrap(answer, GS_FONT_SMALL, BUTTON_TEXT_W, starts, lengths, 2);
    int y = BUTTON_Y + slot * BUTTON_STEP;
    for (int half = 0; half < 2; half++) {
        if (!gs_begin(BUTTON_X + half * (BUTTON_W / 2), y, BUTTON_W / 2, BUTTON_H, BG)) {
            continue;
        }
        rounded(BUTTON_X, y, BUTTON_W, BUTTON_H, style == STYLE_SELECTED ? GS_RGB(150, 200, 255) : shade(fill, 150));
        rounded(BUTTON_X + 1, y + 1, BUTTON_W - 2, BUTTON_H - 2, fill);
        gs_fill(BUTTON_X + 3, y + 2, BUTTON_W - 6, 1, shade(fill, 330));
        gs_disc(BUTTON_X + 15, y + 15, 9, shade(fill, 150));
        gs_disc(BUTTON_X + 15, y + 15, 8, style == STYLE_DIM ? fill : shade(fill, 60));
        int letter_x = BUTTON_X + 15 - gs_text_width(LETTERS[slot], GS_FONT_SMALL) / 2;
        gs_text(letter_x, y + 7, LETTERS[slot], GS_FONT_SMALL, ink, GS_NONE);
        if (lines <= 1) {
            gs_text(BUTTON_X + BUTTON_TEXT_X, y + 7, answer, GS_FONT_SMALL, ink, GS_NONE);
        } else {
            draw_line_part(BUTTON_X + BUTTON_TEXT_X, y, answer, starts[0], lengths[0], GS_FONT_SMALL, ink, false);
            draw_line_part(BUTTON_X + BUTTON_TEXT_X, y + 14, answer, starts[1], lengths[1], GS_FONT_SMALL, ink,
                           false);
        }
        gs_end();
    }
}

static GsColor timer_color(int width)
{
    if (width * 2 > TIMER_W) {
        return GS_RGB(70, 210, 100);
    }
    if (width * 5 > TIMER_W) {
        return GS_RGB(250, 200, 40);
    }
    return GS_RGB(240, 60, 60);
}

static void draw_timer(bool full)
{
    int width = (quiz.timer * TIMER_W + QUIZ_TIME_FRAMES - 1) / QUIZ_TIME_FRAMES;
    GsColor color = timer_color(width);
    if (full || color != quiz.timer_color) {
        gs_fill(TIMER_X - 2, TIMER_Y - 2, TIMER_W + 4, TIMER_H + 4, FAINT);
        gs_fill(TIMER_X, TIMER_Y, TIMER_W, TIMER_H, TRACK);
        gs_fill(TIMER_X, TIMER_Y, width, TIMER_H, color);
        gs_fill(TIMER_X, TIMER_Y, width, 2, shade(color, 330));
    } else if (width < quiz.timer_w) {
        gs_fill(TIMER_X + width, TIMER_Y, quiz.timer_w - width, TIMER_H, TRACK);
    }
    quiz.timer_w = width;
    quiz.timer_color = color;
}

static void draw_question_text(void)
{
    uint8_t starts[QUIZ_MAX_LINES + 1];
    uint8_t lengths[QUIZ_MAX_LINES + 1];
    int font = GS_FONT_BIG;
    int line_h = 21;
    int lines = quiz_wrap(quiz.text[0], font, TEXT_W, starts, lengths, 3);
    if (lines > 3) {
        font = GS_FONT_SMALL;
        line_h = 16;
        lines = quiz_wrap(quiz.text[0], font, TEXT_W, starts, lengths, 6);
        lines = lines > 6 ? 6 : lines;
    }
    int area_y = PANEL_Y + (quiz.slice_question ? 20 : 4);
    int area_h = PANEL_Y + PANEL_H - 4 - area_y;
    int y = area_y + (area_h - lines * line_h) / 2;
    for (int i = 0; i < lines; i++) {
        draw_line_part(0, y + i * line_h, quiz.text[0], starts[i], lengths[i], font, INK, true);
    }
}

static void draw_panel(void)
{
    GsColor edge = quiz.slice_question ? GOLD : CAT_COLOR[quiz.category];
    int rows = GS_BOX_PIXELS / PANEL_W;
    for (int top = PANEL_Y; top < PANEL_Y + PANEL_H; top += rows) {
        int h = PANEL_Y + PANEL_H - top < rows ? PANEL_Y + PANEL_H - top : rows;
        if (!gs_begin(PANEL_X, top, PANEL_W, h, BG)) {
            continue;
        }
        rounded(PANEL_X, PANEL_Y, PANEL_W, PANEL_H, edge);
        rounded(PANEL_X + 2, PANEL_Y + 2, PANEL_W - 4, PANEL_H - 4, PANEL_BG);
        if (quiz.slice_question) {
            gs_text_center(PANEL_Y + 5, "\xE2\x98\x85 Domanda spicchio \xE2\x98\x85", GS_FONT_SMALL, GOLD, GS_NONE);
        }
        draw_question_text();
        gs_end();
    }
}

static void draw_category_bar(void)
{
    gs_fill(0, HUD_H, GS_W, PANEL_Y - HUD_H, BG);
    gs_sprite(BADGE[quiz.category], 8, HUD_H + 4);
    gs_text(38, HUD_H + 9, CAT_NAME[quiz.category], GS_FONT_SMALL, CAT_COLOR[quiz.category], BG);
    for (int i = 0; i < 3; i++) {
        gs_disc(212 + i * 9, HUD_H + 16, 3, i <= quiz.difficulty ? GOLD : FAINT);
    }
}

static void draw_banner(void)
{
    Text text;
    gs_fill(0, BANNER_Y - 2, GS_W, GS_H - BANNER_Y + 2, BG);
    tx_reset(&text);
    GsColor color = GOOD;
    if (quiz.right) {
        tx_add(&text, "Giusto! +");
        tx_num(&text, quiz.gained);
        if (quiz.next == QUIZ_NEXT_SLICE) {
            tx_add(&text, " \xC2\xB7 ora lo spicchio");
        }
        if (quiz.slice_question) {
            tx_reset(&text);
            tx_add(&text, "Spicchio vinto! +");
            tx_num(&text, quiz.gained);
            color = GOLD;
        }
    } else {
        tx_add(&text, quiz.chosen < 0 ? "Tempo scaduto!" : "Sbagliato!");
        color = BAD;
    }
    gs_text(8, BANNER_Y + 3, text.s, GS_FONT_SMALL, color, BG);
    gs_text(GS_W - 8 - gs_text_width("OK \xE2\x80\xBA", GS_FONT_SMALL), BANNER_Y + 3, "OK \xE2\x80\xBA",
            GS_FONT_SMALL, DIM, BG);
}

static void draw_question_screen(void)
{
    gs_clear(BG);
    draw_hud();
    draw_category_bar();
    draw_panel();
    for (int i = 0; i < 4; i++) {
        draw_button(i);
    }
    if (quiz.screen == QUIZ_REVEAL) {
        draw_banner();
    } else {
        gs_sprite(&STOPWATCH, 8, TIMER_Y - 2);
        draw_timer(true);
    }
}

static void needle_at(int angle, int *x, int *y)
{
    int degrees = angle / 16;
    *x = WHEEL_X + (sine(degrees) * NEEDLE_R + 8192) / 16384;
    *y = WHEEL_Y - (cosine(degrees) * NEEDLE_R + 8192) / 16384;
}

static void needle_body(int x, int y)
{
    GsColor color = quiz.mode == QUIZ_PARTY ? PLAYER_COLOR[quiz.turn] : PLAYER_COLOR[0];
    gs_disc(x, y, 7, RIM);
    gs_disc(x, y, 6, INK);
    gs_disc(x, y, 3, color);
}

static void draw_needle(bool full)
{
    int old_x;
    int old_y;
    int x;
    int y;
    needle_at(quiz.needle_angle, &old_x, &old_y);
    needle_at(quiz.angle, &x, &y);
    int half = NEEDLE_BOX / 2;
    int left = old_x < x ? old_x : x;
    int top = old_y < y ? old_y : y;
    int w = (old_x < x ? x - old_x : old_x - x) + NEEDLE_BOX;
    int h = (old_y < y ? y - old_y : old_y - y) + NEEDLE_BOX;
    if (!full && w * h <= 900) {
        if (gs_begin(left - half, top - half, w, h, BG)) {
            needle_body(x, y);
            gs_end();
        }
    } else {
        if (!full) {
            gs_fill(old_x - half, old_y - half, NEEDLE_BOX, NEEDLE_BOX, BG);
        }
        if (gs_begin(x - half, y - half, NEEDLE_BOX, NEEDLE_BOX, BG)) {
            needle_body(x, y);
            gs_end();
        }
    }
    quiz.needle_angle = quiz.angle;
}

static void draw_spin_caption(void)
{
    gs_fill(0, 270, GS_W, 26, BG);
    if (quiz.stopped) {
        int font = gs_text_width(CAT_NAME[quiz.category], GS_FONT_BIG) <= 228 ? GS_FONT_BIG : GS_FONT_SMALL;
        gs_text_center(font == GS_FONT_BIG ? 272 : 276, CAT_NAME[quiz.category], font, CAT_COLOR[quiz.category], BG);
    } else {
        gs_text_center(276, "Gira la rotella o premi OK", GS_FONT_SMALL, DIM, BG);
    }
}

static void draw_spin_screen(void)
{
    gs_clear(BG);
    draw_hud();
    gs_text_center(HUD_H + 6, "Gira la ruota!", GS_FONT_BIG, GOLD, BG);
    draw_vinyl(WHEEL_X, WHEEL_Y, WHEEL_R, QUIZ_ALL_SLICES, quiz.stopped ? quiz.category : -1, BG);
    draw_stickers(WHEEL_X, WHEEL_Y, WHEEL_R, current()->slices);
    gs_text_center(WHEEL_Y - 10, "?", GS_FONT_BIG, RIM, LABEL);
    draw_needle(true);
    draw_spin_caption();
    for (int i = 0; i < QUIZ_CATEGORIES; i++) {
        int x = 18 + i * 36;
        if ((current()->slices & (1u << i)) != 0) {
            gs_sprite(BADGE[i], x, 296);
        } else {
            rounded(x, 296, 24, 24, FAINT);
            rounded(x + 1, 297, 22, 22, BG);
            gs_disc(x + 12, 308, 3, mix(BG, CAT_COLOR[i], 120));
        }
    }
}

static void draw_list(const char *const *items, int count, int y)
{
    for (int i = 0; i < count; i++) {
        int top = y + i * MENU_STEP;
        bool on = i == quiz.cursor;
        GsColor fill = on ? GS_RGB(44, 112, 232) : BG;
        if (!gs_begin(40, top, 160, MENU_STEP - 4, BG)) {
            continue;
        }
        if (on) {
            rounded(40, top, 160, MENU_STEP - 4, fill);
        }
        Text text;
        tx_reset(&text);
        tx_add(&text, items[i]);
        if (items == MENU_ITEMS && i == 3) {
            tx_add(&text, quiz.save.sound_off ? ": no" : ": s\xC3\xAC");
        }
        gs_text_center(top + 1, text.s, GS_FONT_BIG, on ? INK : DIM, GS_NONE);
        gs_end();
    }
}

static void draw_menu(void)
{
    Text text;
    gs_clear(BG);
    gs_text_center(8, "Quiz Italia", GS_FONT_BIG_2X, GOLD, BG);
    draw_vinyl(WHEEL_X, TITLE_WHEEL_Y, TITLE_WHEEL_R, QUIZ_ALL_SLICES, -1, BG);
    draw_stickers(WHEEL_X, TITLE_WHEEL_Y, TITLE_WHEEL_R, 0);
    draw_list(MENU_ITEMS, 4, MENU_Y);
    tx_reset(&text);
    tx_add(&text, "Record solo ");
    tx_num(&text, quiz.save.best_solo);
    tx_add(&text, " \xC2\xB7 sfida ");
    tx_num(&text, quiz.save.best_rapid);
    gs_text_center(282, text.s, GS_FONT_SMALL, DIM, BG);
    tx_reset(&text);
    tx_add(&text, "Domande viste ");
    tx_num(&text, (uint32_t)quiz_seen_count());
    tx_add(&text, " su ");
    tx_num(&text, quiz.count);
    gs_text_center(300, text.s, GS_FONT_SMALL, FAINT, BG);
}

static void draw_players(void)
{
    gs_clear(BG);
    gs_text_center(24, "Passa e gioca", GS_FONT_BIG_2X, GOLD, BG);
    gs_text_center(80, "Un lettore, a turno.", GS_FONT_SMALL, DIM, BG);
    gs_text_center(98, "Chi sbaglia passa la mano.", GS_FONT_SMALL, DIM, BG);
    gs_text_center(116, "Vince chi completa i 6 spicchi.", GS_FONT_SMALL, DIM, BG);
    draw_list(PLAYER_ITEMS, 4, 160);
}

static void player_row(int i, int y, bool on)
{
    Text text;
    if (on) {
        rounded(16, y - 3, 208, 24, HUD_BG);
    }
    GsColor bg = on ? HUD_BG : BG;
    gs_text(24, y, PLAYER_NAME[i], GS_FONT_SMALL, PLAYER_COLOR[i], bg);
    slice_dots(112, y + 8, quiz.player[i].slices, bg);
    tx_reset(&text);
    tx_num(&text, quiz.player[i].score);
    gs_text(216 - gs_text_width(text.s, GS_FONT_SMALL), y, text.s, GS_FONT_SMALL, INK, bg);
}

static void draw_handoff(void)
{
    gs_clear(BG);
    gs_text_center(28, "Tocca a", GS_FONT_BIG, DIM, BG);
    gs_text_center(52, PLAYER_NAME[quiz.turn], GS_FONT_BIG_2X, PLAYER_COLOR[quiz.turn], BG);
    for (int i = 0; i < quiz.players; i++) {
        player_row(i, 120 + i * 30, i == quiz.turn);
    }
    gs_text_center(260, "Passa il lettore", GS_FONT_SMALL, DIM, BG);
    gs_text_center(280, "OK: pronti", GS_FONT_BIG, INK, BG);
}

static void draw_end(void)
{
    Text text;
    gs_clear(BG);
    if (quiz.mode == QUIZ_PARTY) {
        gs_text_center(24, "Vince", GS_FONT_BIG, DIM, BG);
        gs_text_center(48, PLAYER_NAME[quiz.winner], GS_FONT_BIG_2X, PLAYER_COLOR[quiz.winner], BG);
        draw_vinyl(WHEEL_X, 140, 36, QUIZ_ALL_SLICES, -1, BG);
        for (int i = 0; i < quiz.players; i++) {
            player_row(i, 196 + i * 24, i == quiz.winner);
        }
    } else {
        const QuizPlayer *player = &quiz.player[0];
        if (quiz.mode == QUIZ_RAPID) {
            gs_text_center(22, "Sfida rapida", GS_FONT_BIG, GOLD, BG);
            tx_reset(&text);
            tx_num(&text, player->right);
            tx_add(&text, " su 10");
            gs_text_center(50, text.s, GS_FONT_BIG_3X, INK, BG);
        } else {
            gs_text_center(22, player->slices == QUIZ_ALL_SLICES ? "Hai vinto!" : "Partita finita", GS_FONT_BIG_2X,
                           player->slices == QUIZ_ALL_SLICES ? GOLD : INK, BG);
            draw_vinyl(WHEEL_X, 108, 40, player->slices, -1, BG);
        }
        gs_text_center(160, "Punti", GS_FONT_SMALL, DIM, BG);
        tx_reset(&text);
        tx_num(&text, player->score);
        gs_text_center(176, text.s, GS_FONT_BIG_2X, INK, BG);
        if (quiz.new_record) {
            gs_text_center(222, "Nuovo record!", GS_FONT_BIG, GOLD, BG);
        } else {
            tx_reset(&text);
            tx_add(&text, "Record ");
            tx_num(&text, quiz.mode == QUIZ_RAPID ? quiz.save.best_rapid : quiz.save.best_solo);
            gs_text_center(224, text.s, GS_FONT_SMALL, DIM, BG);
        }
        tx_reset(&text);
        tx_add(&text, "Risposte giuste ");
        tx_num(&text, player->right);
        tx_add(&text, " su ");
        tx_num(&text, player->asked);
        gs_text_center(250, text.s, GS_FONT_SMALL, DIM, BG);
    }
    gs_text_center(292, "OK: menu", GS_FONT_SMALL, INK, BG);
}

static void draw_no_data(void)
{
    gs_clear(BG);
    gs_text_center(110, "Domande mancanti", GS_FONT_BIG, BAD, BG);
    gs_text_center(140, "Copia sulla scheda il file", GS_FONT_SMALL, DIM, BG);
    gs_text_center(158, ".echo/games/quiz/domande.bin", GS_FONT_SMALL, INK, BG);
    gs_text_center(200, "OK: esci", GS_FONT_SMALL, DIM, BG);
}

static void redraw(void)
{
    switch (quiz.screen) {
    case QUIZ_MENU:
        draw_menu();
        break;
    case QUIZ_PLAYERS:
        draw_players();
        break;
    case QUIZ_HANDOFF:
        draw_handoff();
        break;
    case QUIZ_SPIN:
        draw_spin_screen();
        break;
    case QUIZ_QUESTION:
    case QUIZ_REVEAL:
        draw_question_screen();
        break;
    case QUIZ_END:
        draw_end();
        break;
    case QUIZ_NO_DATA:
        draw_no_data();
        break;
    }
}

static void write_save(void)
{
    if (!quiz.save_dirty || quiz.count == 0) {
        return;
    }
    quiz.save.magic = SAVE_MAGIC;
    quiz.save.version = SAVE_VERSION;
    quiz.save.count = quiz.count;
    quiz.save.bank = quiz.bank;
    if (gs_write("save.bin", &quiz.save, sizeof quiz.save)) {
        quiz.save_dirty = false;
    }
}

static void start(void)
{
    quiz = (QuizState){.screen = QUIZ_MENU};
    QuizSave save;
    bool have_save = gs_read("save.bin", 0, &save, sizeof save) && save.magic == SAVE_MAGIC &&
                     save.version == SAVE_VERSION;
    if (have_save) {
        quiz.save = save;
    }
    if (!load_bank()) {
        quiz.count = 0;
        quiz.screen = QUIZ_NO_DATA;
        return;
    }
    if (!have_save || save.count != quiz.count || save.bank != quiz.bank) {
        for (int i = 0; i < QUIZ_SEEN_BYTES; i++) {
            quiz.save.seen[i] = 0;
        }
        quiz.save_dirty = have_save;
    }
    gs_sound_enable(quiz.save.sound_off == 0);
}

static void sound_tick(void)
{
    gs_blip(1400, 12, GS_WAVE_SQUARE, 0, 30);
}

static void ask(int category, int level, bool slice_question)
{
    quiz.category = category;
    int index = quiz_pick(category, level);
    if (index < 0 || !quiz_load(index)) {
        quiz.count = 0;
        quiz.screen = QUIZ_NO_DATA;
        gs_redraw();
        return;
    }
    quiz.question = index;
    quiz.difficulty = quiz.meta[index] & 15;
    quiz.slice_question = slice_question;
    for (int i = 0; i < 4; i++) {
        quiz.order[i] = (uint8_t)i;
    }
    for (int i = 3; i > 0; i--) {
        int j = (int)gs_rand_below((uint32_t)i + 1u);
        uint8_t swap = quiz.order[i];
        quiz.order[i] = quiz.order[j];
        quiz.order[j] = swap;
    }
    quiz.selected = 0;
    quiz.chosen = -1;
    quiz.timer = QUIZ_TIME_FRAMES;
    quiz.screen = QUIZ_QUESTION;
    gs_blip(slice_question ? 880 : 660, 90, GS_WAVE_TRIANGLE, 30, 60);
    gs_redraw();
}

static void rapid_question(void)
{
    int category = (int)gs_rand_below(QUIZ_CATEGORIES);
    for (int tries = 0; tries < QUIZ_CATEGORIES && quiz.cat_count[category] == 0; tries++) {
        category = (category + 1) % QUIZ_CATEGORIES;
    }
    ask(category, QUIZ_LEVEL_ANY, false);
}

static void begin_spin(void)
{
    quiz.screen = QUIZ_SPIN;
    quiz.spinning = false;
    quiz.stopped = false;
    quiz.speed = 0;
    quiz.settle = 0;
    quiz.needle_angle = quiz.angle;
    gs_redraw();
}

static void begin_turn(void)
{
    if (quiz.mode == QUIZ_PARTY) {
        quiz.screen = QUIZ_HANDOFF;
        gs_redraw();
    } else if (quiz.mode == QUIZ_RAPID) {
        rapid_question();
    } else {
        begin_spin();
    }
}

static void start_game(QuizMode mode, int players)
{
    quiz.mode = mode;
    quiz.players = players;
    quiz.turn = 0;
    quiz.lives = QUIZ_SOLO_LIVES;
    quiz.asked = 0;
    quiz.new_record = false;
    quiz.winner = 0;
    for (int i = 0; i < QUIZ_MAX_PLAYERS; i++) {
        quiz.player[i] = (QuizPlayer){0};
    }
    quiz.angle = (int)gs_rand_below(ANGLE_FULL);
    begin_turn();
}

static void end_game(void)
{
    QuizPlayer *player = &quiz.player[0];
    quiz.new_record = false;
    if (quiz.mode == QUIZ_SOLO && player->score > quiz.save.best_solo) {
        quiz.save.best_solo = player->score;
        quiz.new_record = true;
    } else if (quiz.mode == QUIZ_RAPID && player->score > quiz.save.best_rapid) {
        quiz.save.best_rapid = player->score;
        quiz.new_record = true;
    }
    quiz.save.games++;
    quiz.save_dirty = true;
    write_save();
    quiz.screen = QUIZ_END;
    if (quiz.mode == QUIZ_PARTY || player->slices == QUIZ_ALL_SLICES || quiz.new_record) {
        gs_blip(523, 120, GS_WAVE_TRIANGLE, 0, 70);
        gs_blip(784, 260, GS_WAVE_TRIANGLE, 20, 70);
    } else {
        gs_blip(220, 300, GS_WAVE_TRIANGLE, -20, 60);
    }
    gs_redraw();
}

int quiz_correct_slot(void)
{
    for (int i = 0; i < 4; i++) {
        if (quiz.order[i] == 0) {
            return i;
        }
    }
    return 0;
}

static void answer(int slot)
{
    QuizPlayer *player = &quiz.player[quiz.turn];
    quiz.chosen = slot;
    quiz.right = slot >= 0 && quiz.order[slot] == 0;
    quiz.gained = 0;
    if (player->asked < 255) {
        player->asked++;
    }
    if (quiz.right) {
        quiz.gained = quiz_points(quiz.difficulty, quiz.timer);
        if (quiz.slice_question) {
            quiz.gained += QUIZ_SLICE_BONUS;
        }
        player->score += quiz.gained;
        if (player->right < 255) {
            player->right++;
        }
    }
    bool owned = (player->slices & (1u << quiz.category)) != 0;
    if (quiz.mode == QUIZ_RAPID) {
        quiz.asked++;
        quiz.next = quiz.asked >= QUIZ_RAPID_QUESTIONS ? QUIZ_NEXT_END : QUIZ_NEXT_RAPID;
    } else if (quiz.right && quiz.slice_question) {
        player->slices = (uint8_t)(player->slices | (1u << quiz.category));
        quiz.next = player->slices == QUIZ_ALL_SLICES ? QUIZ_NEXT_END : QUIZ_NEXT_SPIN;
        if (player->slices == QUIZ_ALL_SLICES) {
            quiz.winner = quiz.turn;
        }
    } else if (quiz.right) {
        quiz.next = owned ? QUIZ_NEXT_SPIN : QUIZ_NEXT_SLICE;
    } else if (quiz.mode == QUIZ_SOLO) {
        quiz.lives--;
        quiz.next = quiz.lives <= 0 ? QUIZ_NEXT_END : QUIZ_NEXT_SPIN;
    } else {
        quiz.next = QUIZ_NEXT_TURN;
    }
    if (quiz.right) {
        gs_blip(quiz.slice_question ? 784 : 660, 90, GS_WAVE_TRIANGLE, 0, 70);
        gs_blip(quiz.slice_question ? 1175 : 990, 180, GS_WAVE_TRIANGLE, 10, 70);
    } else {
        gs_blip(180, 320, GS_WAVE_SQUARE, -30, 60);
    }
    quiz.screen = QUIZ_REVEAL;
    gs_redraw();
}

static void advance(void)
{
    switch (quiz.next) {
    case QUIZ_NEXT_SPIN:
        begin_spin();
        break;
    case QUIZ_NEXT_SLICE:
        ask(quiz.category, QUIZ_LEVEL_SLICE, true);
        break;
    case QUIZ_NEXT_TURN:
        quiz.turn = (quiz.turn + 1) % quiz.players;
        begin_turn();
        break;
    case QUIZ_NEXT_RAPID:
        rapid_question();
        break;
    case QUIZ_NEXT_END:
        end_game();
        break;
    }
}

static int step_from(const GsInput *input)
{
    int step = clamp_int(input->wheel, -3, 3);
    if ((input->pressed & GS_BTN_DOWN) != 0) {
        step = 1;
    } else if ((input->pressed & GS_BTN_UP) != 0) {
        step = -1;
    }
    return step;
}

static void menu_frame(const GsInput *input)
{
    int step = step_from(input);
    if (step != 0) {
        quiz.cursor = clamp_int(quiz.cursor + step, 0, 3);
        sound_tick();
        draw_list(quiz.screen == QUIZ_MENU ? MENU_ITEMS : PLAYER_ITEMS, 4, quiz.screen == QUIZ_MENU ? MENU_Y : 160);
    }
    if ((input->pressed & GS_BTN_OK) == 0) {
        return;
    }
    if (quiz.screen == QUIZ_PLAYERS) {
        if (quiz.cursor == 3) {
            quiz.screen = QUIZ_MENU;
            quiz.cursor = 1;
        } else {
            start_game(QUIZ_PARTY, quiz.cursor + 2);
            return;
        }
        gs_redraw();
        return;
    }
    switch (quiz.cursor) {
    case 0:
        start_game(QUIZ_SOLO, 1);
        break;
    case 1:
        quiz.screen = QUIZ_PLAYERS;
        quiz.cursor = 0;
        gs_redraw();
        break;
    case 2:
        start_game(QUIZ_RAPID, 1);
        break;
    default:
        quiz.save.sound_off = (uint8_t)!quiz.save.sound_off;
        quiz.save_dirty = true;
        gs_sound_enable(quiz.save.sound_off == 0);
        sound_tick();
        draw_list(MENU_ITEMS, 4, MENU_Y);
        break;
    }
}

static void spin_frame(const GsInput *input)
{
    if (quiz.stopped) {
        if (--quiz.settle <= 0) {
            ask(quiz.category, QUIZ_LEVEL_NORMAL, false);
        }
        return;
    }
    if (input->wheel != 0) {
        int push = (input->wheel > 0 ? input->wheel : -input->wheel) * 60 + (int)gs_rand_below(60);
        int direction = input->wheel > 0 ? 1 : -1;
        if (!quiz.spinning) {
            quiz.speed = direction * (240 + (int)gs_rand_below(120));
        }
        quiz.speed = clamp_int(quiz.speed + direction * push, -SPEED_MAX, SPEED_MAX);
        quiz.spinning = true;
    } else if (!quiz.spinning && (input->pressed & GS_BTN_OK) != 0) {
        quiz.speed = 320 + (int)gs_rand_below(380);
        quiz.spinning = true;
    }
    if (!quiz.spinning) {
        return;
    }
    int before = quiz.angle / (60 * 16);
    quiz.angle = ((quiz.angle + quiz.speed) % ANGLE_FULL + ANGLE_FULL) % ANGLE_FULL;
    if (quiz.angle / (60 * 16) != before) {
        sound_tick();
    }
    int magnitude = quiz.speed > 0 ? quiz.speed : -quiz.speed;
    magnitude -= magnitude / 28 + 2;
    quiz.speed = magnitude <= 0 ? 0 : (quiz.speed > 0 ? magnitude : -magnitude);
    draw_needle(false);
    if (quiz.speed == 0) {
        quiz.spinning = false;
        quiz.stopped = true;
        quiz.category = quiz.angle / (60 * 16);
        quiz.settle = SETTLE_FRAMES;
        gs_blip(990, 120, GS_WAVE_TRIANGLE, 20, 60);
        draw_vinyl(WHEEL_X, WHEEL_Y, WHEEL_R, QUIZ_ALL_SLICES, quiz.category, BG);
        draw_stickers(WHEEL_X, WHEEL_Y, WHEEL_R, current()->slices);
        gs_text_center(WHEEL_Y - 10, "?", GS_FONT_BIG, RIM, LABEL);
        draw_spin_caption();
    }
}

static void question_frame(const GsInput *input)
{
    int step = step_from(input);
    if (step != 0) {
        int old = quiz.selected;
        quiz.selected = (quiz.selected + step + 8) % 4;
        sound_tick();
        draw_button(old);
        draw_button(quiz.selected);
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        answer(quiz.selected);
        return;
    }
    quiz.timer--;
    if (quiz.timer > 0 && quiz.timer <= 150 && quiz.timer % 30 == 0) {
        gs_blip(1760, 30, GS_WAVE_SQUARE, 0, 40);
    }
    if (quiz.timer <= 0) {
        quiz.timer = 0;
        answer(-1);
        return;
    }
    draw_timer(false);
}

static void frame(const GsInput *input)
{
    switch (quiz.screen) {
    case QUIZ_MENU:
    case QUIZ_PLAYERS:
        menu_frame(input);
        break;
    case QUIZ_HANDOFF:
        if ((input->pressed & GS_BTN_OK) != 0) {
            begin_spin();
        }
        break;
    case QUIZ_SPIN:
        spin_frame(input);
        break;
    case QUIZ_QUESTION:
        question_frame(input);
        break;
    case QUIZ_REVEAL:
        if ((input->pressed & GS_BTN_OK) != 0) {
            advance();
        }
        break;
    case QUIZ_END:
        if ((input->pressed & GS_BTN_OK) != 0) {
            quiz.screen = QUIZ_MENU;
            quiz.cursor = quiz.mode == QUIZ_SOLO ? 0 : quiz.mode == QUIZ_PARTY ? 1 : 2;
            gs_redraw();
        }
        break;
    case QUIZ_NO_DATA:
        if ((input->pressed & GS_BTN_OK) != 0) {
            gs_quit();
        }
        break;
    }
}

const GsGame quiz_game = {.fps = 30,
                          .background = GS_RGB(22, 18, 40),
                          .start = start,
                          .frame = frame,
                          .redraw = redraw,
                          .leave = write_save};

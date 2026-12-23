#include <stddef.h>

#include "lessico.h"
#include "parole.h"

enum {
    FPS = 30,
    ROUND_SECONDS = 120,
    ROUND_FRAMES = ROUND_SECONDS * FPS,
    COUNTDOWN_FRAMES = 3 * FPS,
    MESSAGE_FRAMES = 40,
    TILE_W = 24,
    TILE_H = 26,
    TILE_PIXELS = TILE_W * TILE_H,
    TILE_MASK_STRIDE = (TILE_W + 7) / 8,
    TILE_ENTRY = 32 + TILE_PIXELS / 2,
    TILES_HEADER = 12,
    TURN = 448,
    STEP = TURN / LX_RACK,
    HUD_H = 22,
    LIST_Y = 25,
    LIST_ROWS = 7,
    ROW_H = 13,
    LIST_BOTTOM = LIST_Y + LIST_ROWS * ROW_H,
    WORD_Y = 118,
    WORD_TILE_Y = 123,
    WORD_BOTTOM = 154,
    RING_Y = 156,
    RING_X = 40,
    CX = 120,
    CY = 238,
    PLATTER_R = 78,
    TILE_RADIUS = 54,
    LABEL_R = 21,
    MENU_ITEMS = 3,
    MENU_Y = 74,
    MENU_ROW = 24,
    FREE_SLOTS = 5,
    DAILY_SLOTS = 8,
    END_ROWS = 9,
    END_LIST_Y = 140,
    SAVE_MAGIC = 0x31474950
};

typedef enum Screen {
    SCREEN_TITLE,
    SCREEN_DATE,
    SCREEN_LOAD,
    SCREEN_PLAY,
    SCREEN_END,
    SCREEN_RECORDS
} Screen;

typedef enum Variant {
    TILE_NORMAL,
    TILE_LIT,
    TILE_DIM
} Variant;

typedef struct TileArt {
    uint16_t palette[16];
    uint8_t pixels[TILE_PIXELS / 2];
} TileArt;

typedef struct FreeRecord {
    uint16_t score;
    uint8_t words;
    uint8_t secret;
} FreeRecord;

typedef struct DailyRecord {
    uint32_t day;
    uint16_t score;
    uint16_t words;
} DailyRecord;

typedef struct Save {
    uint32_t magic;
    uint32_t games;
    uint32_t last_day;
    FreeRecord free_best[FREE_SLOTS];
    DailyRecord daily[DAILY_SLOTS];
} Save;

typedef struct Parole {
    Screen screen;
    int menu;
    bool daily;
    uint32_t day;
    LxDict dict;
    uint32_t seed_count;
    bool tiles_ok;
    char tile_letters[LX_RACK];
    TileArt art[LX_RACK][2];
    LxRound round;
    LxWord word;
    int selected;
    int32_t angle;
    int32_t target;
    bool ring_dirty;
    bool hud_dirty;
    bool list_dirty;
    bool word_dirty;
    uint32_t start_frame;
    int shown_seconds;
    int load_label;
    char message[40];
    GsColor message_color;
    uint32_t message_until;
    bool message_shown;
    int scroll;
    int rank;
    bool new_record;
    Save save;
    bool save_dirty;
} Parole;

static const GsColor BACKGROUND = GS_RGB(18, 18, 24);
static const GsColor PANEL = GS_RGB(30, 31, 40);
static const GsColor INK = GS_RGB(255, 255, 255);
static const GsColor DIM = GS_RGB(140, 142, 156);
static const GsColor FAINT = GS_RGB(80, 82, 96);
static const GsColor ORANGE = GS_RGB(247, 135, 44);
static const GsColor YELLOW = GS_RGB(255, 210, 70);
static const GsColor GREEN = GS_RGB(110, 220, 130);
static const GsColor RED = GS_RGB(255, 90, 90);
static const GsColor PLATTER = GS_RGB(34, 34, 42);
static const GsColor GROOVE = GS_RGB(44, 45, 55);
static const GsColor RIM = GS_RGB(96, 98, 110);
static const GsColor ARM = GS_RGB(190, 192, 200);

static const int16_t SINE[113] = {
    0,    14,   29,   43,   57,   72,   86,   100,  115,  129,  143,  157,  172,  186,  200,
    214,  228,  242,  256,  270,  283,  297,  311,  325,  338,  352,  365,  379,  392,  405,
    418,  431,  444,  457,  470,  483,  495,  508,  520,  533,  545,  557,  569,  581,  593,
    604,  616,  627,  638,  650,  661,  672,  682,  693,  703,  714,  724,  734,  744,  754,
    764,  773,  782,  792,  801,  809,  818,  827,  835,  843,  851,  859,  867,  875,  882,
    889,  896,  903,  910,  916,  923,  929,  935,  940,  946,  951,  957,  962,  967,  971,
    976,  980,  984,  988,  992,  995,  998,  1001, 1004, 1007, 1010, 1012, 1014, 1016, 1018,
    1019, 1020, 1021, 1022, 1023, 1024, 1024, 1024,
};

static const char *const MONTHS[12] = {"gennaio",   "febbraio", "marzo",    "aprile",
                                       "maggio",    "giugno",   "luglio",   "agosto",
                                       "settembre", "ottobre",  "novembre", "dicembre"};
static const char *const WEEKDAYS[7] = {"sabato",    "domenica", "lunedì", "martedì",
                                        "mercoledì", "giovedì",  "venerdì"};
static const char *const MENU[MENU_ITEMS] = {"Partita libera", "Sfida del giorno", "Record"};
static const char TITLE_RACK[LX_RACK] = {'G', 'I', 'R', 'A', 'N', 'D', 'O'};

static Parole game;
static GsColor tile_pixels[TILE_PIXELS];
static uint8_t tile_mask[TILE_MASK_STRIDE * TILE_H];

static int sine(int32_t angle)
{
    int a = (int)(((angle % TURN) + TURN) % TURN);
    if (a <= TURN / 4) {
        return SINE[a];
    }
    if (a <= TURN / 2) {
        return SINE[TURN / 2 - a];
    }
    if (a <= 3 * TURN / 4) {
        return -SINE[a - TURN / 2];
    }
    return -SINE[TURN - a];
}

static int cosine(int32_t angle)
{
    return sine(angle + TURN / 4);
}

static char *append(char *at, const char *text)
{
    while (*text != '\0') {
        *at++ = *text++;
    }
    *at = '\0';
    return at;
}

static char *append_number(char *at, uint32_t value)
{
    char digits[11];
    int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0);
    while (count > 0) {
        *at++ = digits[--count];
    }
    *at = '\0';
    return at;
}

static void write_date(char *text, uint32_t day)
{
    int year;
    int month;
    int date;
    lx_date_from_days(day, &year, &month, &date);
    char *at = append_number(text, (uint32_t)date);
    at = append(at, " ");
    at = append(at, MONTHS[month - 1]);
    at = append(at, " ");
    append_number(at, (uint32_t)year);
}

static void paint_box(int left, int top, int width, int bottom, void (*painter)(void))
{
    int strip = GS_BOX_PIXELS / width;
    for (int y = top; y < bottom; y += strip) {
        int h = bottom - y < strip ? bottom - y : strip;
        if (gs_begin(left, y, width, h, BACKGROUND)) {
            painter();
            gs_end();
        }
    }
}

static void paint(int top, int bottom, void (*painter)(void))
{
    paint_box(0, top, GS_W, bottom, painter);
}

static void load_tiles(const char *letters)
{
    game.tiles_ok = true;
    for (int slot = 0; slot < LX_RACK; slot++) {
        game.tile_letters[slot] = letters[slot];
        int letter = letters[slot] - 'A';
        for (int variant = 0; variant < 2; variant++) {
            uint32_t offset = TILES_HEADER + (uint32_t)(letter + 26 * variant) * TILE_ENTRY;
            if (!gs_read("tiles.bin", offset, &game.art[slot][variant], TILE_ENTRY)) {
                game.tiles_ok = false;
            }
        }
    }
}

static int art_slot(char letter)
{
    for (int slot = 0; slot < LX_RACK; slot++) {
        if (game.tile_letters[slot] == letter) {
            return slot;
        }
    }
    return -1;
}

static void draw_tile(char letter, int x, int y, Variant variant)
{
    int slot = art_slot(letter);
    if (!game.tiles_ok || slot < 0) {
        GsColor face = variant == TILE_LIT   ? ORANGE
                       : variant == TILE_DIM ? PANEL
                                             : GS_RGB(72, 73, 84);
        gs_fill(x + 1, y, TILE_W - 2, TILE_H, face);
        gs_fill(x, y + 1, TILE_W, TILE_H - 2, face);
        char text[2] = {letter, '\0'};
        int w = gs_text_width(text, GS_FONT_BIG);
        gs_text(x + (TILE_W - w) / 2, y + 3, text, GS_FONT_BIG,
                variant == TILE_LIT ? BACKGROUND : INK, GS_NONE);
        return;
    }
    const TileArt *art = &game.art[slot][variant == TILE_LIT ? 1 : 0];
    for (int i = 0; i < TILE_MASK_STRIDE * TILE_H; i++) {
        tile_mask[i] = 0;
    }
    for (int i = 0; i < TILE_PIXELS; i++) {
        int index = (art->pixels[i / 2] >> ((i & 1) != 0 ? 0 : 4)) & 15;
        GsColor color = art->palette[index];
        if (variant == TILE_DIM) {
            color = (GsColor)(((color >> 1) & 0x7BEF) - ((color >> 3) & 0x18E3));
        }
        tile_pixels[i] = color;
        if (index != 0) {
            int row = i / TILE_W;
            int column = i % TILE_W;
            tile_mask[row * TILE_MASK_STRIDE + column / 8] |= (uint8_t)(0x80 >> (column % 8));
        }
    }
    GsSprite sprite = {TILE_W, TILE_H, tile_pixels, tile_mask};
    gs_sprite(&sprite, x, y);
}

static const char *ring_letters(void)
{
    return game.screen == SCREEN_TITLE || game.screen == SCREEN_DATE ||
                   game.screen == SCREEN_RECORDS
               ? TITLE_RACK
               : game.round.rack;
}

static void tile_position(int slot, int *x, int *y)
{
    int32_t a = game.angle + slot * STEP;
    *x = CX + TILE_RADIUS * sine(a) / 1024 - TILE_W / 2;
    *y = CY - TILE_RADIUS * cosine(a) / 1024 - TILE_H / 2;
}

static void paint_ring(void)
{
    gs_disc(CX, CY, PLATTER_R, RIM);
    gs_disc(CX, CY, PLATTER_R - 2, PLATTER);
    gs_disc(CX, CY, PLATTER_R - 10, GROOVE);
    gs_disc(CX, CY, PLATTER_R - 12, PLATTER);
    gs_disc(CX, CY, PLATTER_R - 30, GROOVE);
    gs_disc(CX, CY, PLATTER_R - 32, PLATTER);
    for (int dot = 0; dot < 28; dot++) {
        int32_t a = game.angle + dot * (TURN / 28);
        gs_fill(CX + (PLATTER_R - 5) * sine(a) / 1024, CY - (PLATTER_R - 5) * cosine(a) / 1024, 2,
                2, dot % 4 == 0 ? DIM : FAINT);
    }
    gs_disc(CX, CY, LABEL_R, ORANGE);
    gs_disc(CX, CY, LABEL_R - 3, GS_RGB(226, 118, 28));
    char text[12] = "";
    bool playing = game.screen == SCREEN_PLAY || game.screen == SCREEN_LOAD;
    if (playing && game.word.length >= LX_MIN) {
        char *at = append(text, "+");
        append_number(at, lx_word_score(lx_word_key(&game.word, game.round.rack)));
    } else if (playing && game.screen == SCREEN_PLAY) {
        char *at = append(text, "+");
        append_number(at, (uint32_t)lx_letter_value(game.round.rack[game.selected]));
    }
    if (text[0] != '\0') {
        int w = gs_text_width(text, GS_FONT_SMALL);
        gs_text(CX - w / 2, CY - 8, text, GS_FONT_SMALL, BACKGROUND, GS_NONE);
    } else {
        gs_disc(CX, CY, 2, BACKGROUND);
    }
    const char *letters = ring_letters();
    for (int slot = 0; slot < LX_RACK; slot++) {
        int x;
        int y;
        tile_position(slot, &x, &y);
        Variant variant = TILE_NORMAL;
        if (game.screen == SCREEN_PLAY && lx_word_uses(&game.word, (uint8_t)slot)) {
            variant = TILE_DIM;
        } else if (game.screen == SCREEN_PLAY && slot == game.selected) {
            variant = TILE_LIT;
        }
        draw_tile(letters[slot], x, y, variant);
    }
    for (int i = 0; i < 3; i++) {
        gs_line(226, 230 + i, 160 + i, 166, ARM);
    }
    gs_disc(226, 232, 7, RIM);
    gs_disc(226, 232, 3, ARM);
    gs_fill(150, 160, 14, 9, ARM);
    gs_fill(152, 169, 3, 4, ORANGE);
}

static int seconds_left(void)
{
    if (game.screen != SCREEN_PLAY) {
        return ROUND_SECONDS;
    }
    uint32_t elapsed = gs_frame() - game.start_frame;
    return elapsed >= ROUND_FRAMES ? 0 : (int)((ROUND_FRAMES - elapsed + FPS - 1) / FPS);
}

static void write_time(char *text)
{
    int seconds = seconds_left();
    char *at = append_number(text, (uint32_t)(seconds / 60));
    at = append(at, seconds % 60 < 10 ? ":0" : ":");
    append_number(at, (uint32_t)(seconds % 60));
}

static void paint_hud(void)
{
    char text[24];
    gs_fill(0, 0, GS_W, HUD_H, PANEL);
    write_time(text);
    bool hurry = game.screen == SCREEN_PLAY && seconds_left() <= 10;
    gs_text(8, 2, text, GS_FONT_BIG, hurry ? RED : INK, GS_NONE);
    char *at = append_number(text, game.round.score);
    append(at, " punti");
    gs_text_center(4, text, GS_FONT_SMALL, YELLOW, GS_NONE);
    at = append_number(text, game.round.found_count);
    at = append(at, "/");
    append_number(at, game.round.answer_count);
    int w = gs_text_width(text, GS_FONT_SMALL);
    gs_text(GS_W - 8 - w, 4, text, GS_FONT_SMALL, DIM, GS_NONE);
    gs_fill(0, HUD_H, GS_W, 1, FAINT);
}

static void paint_list(void)
{
    int shown = game.round.found_count;
    int first = shown > 3 * LIST_ROWS ? shown - 3 * LIST_ROWS : 0;
    if (shown == 0) {
        gs_text_center(LIST_Y + 22, "Componi parole di almeno 3 lettere", GS_FONT_SMALL, FAINT,
                       GS_NONE);
        gs_text_center(LIST_Y + 40, "OK aggiunge · VOL- cancella", GS_FONT_SMALL, FAINT, GS_NONE);
        gs_text_center(LIST_Y + 58, "VOL+ invia (a vuoto: mescola)", GS_FONT_SMALL, FAINT, GS_NONE);
        return;
    }
    for (int i = first; i < shown; i++) {
        int cell = i - first;
        char text[9];
        uint64_t key = game.round.found[i];
        lx_decode(key, text);
        GsColor color = key == game.round.secret ? ORANGE : lx_key_length(key) >= 6 ? YELLOW : INK;
        gs_text(8 + (cell / LIST_ROWS) * 78, LIST_Y + (cell % LIST_ROWS) * ROW_H - 1, text,
                GS_FONT_SMALL, color, GS_NONE);
    }
}

static void paint_word(void)
{
    gs_fill(0, WORD_Y, GS_W, WORD_BOTTOM - WORD_Y, BACKGROUND);
    if (game.screen == SCREEN_LOAD) {
        uint32_t elapsed = gs_frame() - game.start_frame;
        char text[8];
        if (!game.round.scan.done) {
            gs_text_center(WORD_Y + 8, "Pronti...", GS_FONT_BIG, DIM, GS_NONE);
        } else {
            append_number(text, 3u - (elapsed >= COUNTDOWN_FRAMES ? 2u : elapsed / FPS));
            gs_text_center(WORD_Y + 2, text, GS_FONT_BIG_2X, ORANGE, GS_NONE);
        }
        return;
    }
    if (game.word.length == 0) {
        if (game.message_shown) {
            gs_text_center(WORD_Y + 9, game.message, GS_FONT_BIG, game.message_color, GS_NONE);
        } else {
            gs_fill(40, WORD_TILE_Y + 12, 160, 1, FAINT);
        }
        return;
    }
    int width = game.word.length * (TILE_W + 1) - 1;
    int x = (GS_W - width) / 2;
    for (int i = 0; i < game.word.length; i++) {
        draw_tile(game.round.rack[game.word.tiles[i]], x + i * (TILE_W + 1), WORD_TILE_Y,
                  TILE_NORMAL);
    }
}

static void paint_play(void)
{
    paint_hud();
    paint_list();
    paint_word();
    paint_ring();
}

static void paint_title(void)
{
    gs_text_center(10, "Parole", GS_FONT_BIG_2X, ORANGE, GS_NONE);
    gs_text_center(42, "in Giro", GS_FONT_BIG, INK, GS_NONE);
    bool ready = game.dict.ready && game.seed_count > 0;
    for (int i = 0; i < MENU_ITEMS; i++) {
        int y = MENU_Y + i * MENU_ROW;
        bool on = i == game.menu;
        if (on) {
            gs_fill(24, y - 2, GS_W - 48, MENU_ROW - 4, ORANGE);
        }
        GsColor color = on ? BACKGROUND : (ready || i == 2) ? INK : FAINT;
        gs_text_center(y, MENU[i], GS_FONT_BIG, color, GS_NONE);
    }
    if (!ready) {
        gs_text_center(MENU_Y + 3 * MENU_ROW - 6, "Dizionario mancante:", GS_FONT_SMALL, RED,
                       GS_NONE);
        gs_text_center(MENU_Y + 3 * MENU_ROW + 8, "copia .echo/games/parole", GS_FONT_SMALL, RED,
                       GS_NONE);
    }
    paint_ring();
}

static void paint_date(void)
{
    char text[40];
    gs_text_center(12, "Sfida del giorno", GS_FONT_BIG, ORANGE, GS_NONE);
    gs_text_center(40, "Stesse lettere per tutti", GS_FONT_SMALL, DIM, GS_NONE);
    gs_text_center(55, "nello stesso giorno", GS_FONT_SMALL, DIM, GS_NONE);
    gs_fill(16, 72, GS_W - 32, 40, PANEL);
    gs_text_center(74, WEEKDAYS[game.day % 7u], GS_FONT_SMALL, DIM, GS_NONE);
    write_date(text, game.day);
    gs_text_center(89, text, GS_FONT_BIG, INK, GS_NONE);
    gs_text(22, 82, "<", GS_FONT_BIG, ORANGE, GS_NONE);
    gs_text(GS_W - 30, 82, ">", GS_FONT_BIG, ORANGE, GS_NONE);
    for (int i = 0; i < DAILY_SLOTS; i++) {
        if (game.save.daily[i].day == game.day && game.save.daily[i].score > 0) {
            char *at = append(text, "Il tuo record: ");
            at = append_number(at, game.save.daily[i].score);
            append(at, " punti");
            gs_text_center(114, text, GS_FONT_SMALL, YELLOW, GS_NONE);
        }
    }
    gs_text_center(130, "Rotella: giorno · OK: gioca", GS_FONT_SMALL, DIM, GS_NONE);
    paint_ring();
}

static int end_columns_rows(void)
{
    return (game.round.answer_count + 2) / 3;
}

static void paint_end(void)
{
    char text[40];
    gs_text_center(6, "Tempo scaduto!", GS_FONT_BIG, ORANGE, GS_NONE);
    char *at = append_number(text, game.round.score);
    append(at, " punti");
    gs_text_center(28, text, GS_FONT_BIG_2X, INK, GS_NONE);
    at = append(text, "Parole: ");
    at = append_number(at, game.round.found_count);
    at = append(at, " su ");
    append_number(at, game.round.answer_count);
    gs_text_center(66, text, GS_FONT_SMALL, DIM, GS_NONE);
    at = append(text, game.round.secret_found ? "Parola nascosta trovata: " : "Parola nascosta: ");
    lx_decode(game.round.secret, at);
    gs_text_center(84, text, GS_FONT_SMALL, game.round.secret_found ? GREEN : ORANGE, GS_NONE);
    if (game.new_record) {
        gs_text_center(102, game.daily ? "Record del giorno!" : "Nuovo record!", GS_FONT_BIG,
                       YELLOW, GS_NONE);
    } else if (game.rank > 0) {
        at = append(text, "Posizione ");
        append_number(at, (uint32_t)game.rank);
        gs_text_center(104, text, GS_FONT_SMALL, YELLOW, GS_NONE);
    }
    gs_fill(0, END_LIST_Y - 6, GS_W, 1, FAINT);
    int rows = end_columns_rows();
    for (int row = 0; row < END_ROWS && game.scroll + row < rows; row++) {
        for (int column = 0; column < 3; column++) {
            int index = (game.scroll + row) * 3 + column;
            if (index >= game.round.answer_count) {
                break;
            }
            uint64_t key = game.round.answers[index];
            lx_decode(key, text);
            bool found = lx_round_has_found(&game.round, key);
            GsColor color = key == game.round.secret ? ORANGE : found ? INK : FAINT;
            gs_text(8 + column * 78, END_LIST_Y + row * ROW_H, text, GS_FONT_SMALL, color, GS_NONE);
        }
    }
    gs_fill(0, 262, GS_W, 1, FAINT);
    if (rows > END_ROWS) {
        gs_text_center(266, "Rotella: scorri le parole", GS_FONT_SMALL, DIM, GS_NONE);
    }
    gs_text_center(284, "OK: menu · VOL+: rigioca", GS_FONT_SMALL, INK, GS_NONE);
    gs_text_center(300, "bianche trovate, grigie mancate", GS_FONT_SMALL, FAINT, GS_NONE);
}

static void paint_records(void)
{
    char text[48];
    gs_text_center(8, "Record", GS_FONT_BIG, ORANGE, GS_NONE);
    gs_text(12, 36, "Partita libera", GS_FONT_SMALL, YELLOW, GS_NONE);
    for (int i = 0; i < FREE_SLOTS; i++) {
        const FreeRecord *record = &game.save.free_best[i];
        char *at = append_number(text, (uint32_t)i + 1u);
        at = append(at, ".  ");
        if (record->score == 0) {
            append(at, "-");
        } else {
            at = append_number(at, record->score);
            at = append(at, " punti, ");
            at = append_number(at, record->words);
            append(at, record->secret != 0 ? " parole *" : " parole");
        }
        gs_text(20, 54 + i * 15, text, GS_FONT_SMALL, record->score > 0 ? INK : FAINT, GS_NONE);
    }
    gs_text(12, 136, "Sfide del giorno", GS_FONT_SMALL, YELLOW, GS_NONE);
    int lines = 0;
    for (int i = 0; i < DAILY_SLOTS; i++) {
        const DailyRecord *record = &game.save.daily[i];
        if (record->score == 0) {
            continue;
        }
        write_date(text, record->day);
        gs_text(20, 154 + lines * 15, text, GS_FONT_SMALL, INK, GS_NONE);
        char *at = append_number(text, record->score);
        append(at, " punti");
        int w = gs_text_width(text, GS_FONT_SMALL);
        gs_text(GS_W - 20 - w, 154 + lines * 15, text, GS_FONT_SMALL, DIM, GS_NONE);
        lines++;
    }
    if (lines == 0) {
        gs_text(20, 154, "nessuna sfida giocata", GS_FONT_SMALL, FAINT, GS_NONE);
    }
    char *at = append(text, "Partite giocate: ");
    append_number(at, game.save.games);
    gs_text_center(282, text, GS_FONT_SMALL, DIM, GS_NONE);
    gs_text_center(300, "* parola nascosta trovata", GS_FONT_SMALL, FAINT, GS_NONE);
}

static void redraw(void)
{
    switch (game.screen) {
    case SCREEN_TITLE:
        paint(0, GS_H, paint_title);
        break;
    case SCREEN_DATE:
        paint(0, GS_H, paint_date);
        break;
    case SCREEN_LOAD:
    case SCREEN_PLAY:
        paint(0, GS_H, paint_play);
        break;
    case SCREEN_END:
        paint(0, GS_H, paint_end);
        break;
    case SCREEN_RECORDS:
        paint(0, GS_H, paint_records);
        break;
    }
    game.ring_dirty = game.hud_dirty = game.list_dirty = game.word_dirty = false;
    game.shown_seconds = seconds_left();
}

static void save_now(void)
{
    if (game.save_dirty && gs_write("save.bin", &game.save, sizeof game.save)) {
        game.save_dirty = false;
    }
}

static void start(void)
{
    game = (Parole){.screen = SCREEN_TITLE};
    Save save;
    if (gs_read("save.bin", 0, &save, sizeof save) && save.magic == SAVE_MAGIC) {
        game.save = save;
    } else {
        game.save = (Save){.magic = SAVE_MAGIC};
    }
    game.day = game.save.last_day != 0 ? game.save.last_day : lx_days_from_date(2026, 12, 23);
    lx_dict_open(&game.dict, "parole.bin");
    game.seed_count = lx_seed_count("seeds.bin");
    load_tiles(TITLE_RACK);
}

static void show_message(const char *text, GsColor color)
{
    game.message[0] = '\0';
    append(game.message, text);
    game.message_color = color;
    game.message_until = gs_frame() + MESSAGE_FRAMES;
    game.message_shown = true;
    game.word_dirty = true;
}

static void open_screen(Screen screen)
{
    game.screen = screen;
    if (screen == SCREEN_TITLE || screen == SCREEN_DATE || screen == SCREEN_RECORDS) {
        load_tiles(TITLE_RACK);
    }
    gs_redraw();
}

static void begin_round(bool daily)
{
    uint64_t secret = 0;
    uint32_t index =
        daily ? lx_daily_index(game.day, game.seed_count) : gs_rand_below(game.seed_count);
    if (game.seed_count == 0 || !lx_seed_read("seeds.bin", index, &secret)) {
        return;
    }
    game.daily = daily;
    lx_round_begin(&game.round, secret, daily ? game.day : gs_rand());
    load_tiles(game.round.rack);
    game.word = (LxWord){0};
    game.selected = 0;
    game.angle = 0;
    game.target = 0;
    game.message_shown = false;
    game.new_record = false;
    game.rank = 0;
    game.scroll = 0;
    game.start_frame = gs_frame();
    if (daily) {
        game.save.last_day = game.day;
        game.save_dirty = true;
    }
    open_screen(SCREEN_LOAD);
    gs_blip(440, 90, GS_WAVE_TRIANGLE, 20, 60);
}

static void record_result(void)
{
    game.save.games++;
    game.save_dirty = true;
    uint16_t score = (uint16_t)(game.round.score > 65535u ? 65535u : game.round.score);
    if (game.daily) {
        int slot = -1;
        for (int i = 0; i < DAILY_SLOTS && slot < 0; i++) {
            if (game.save.daily[i].day == game.day && game.save.daily[i].score > 0) {
                slot = i;
            }
        }
        if (slot < 0) {
            for (int i = DAILY_SLOTS - 1; i > 0; i--) {
                game.save.daily[i] = game.save.daily[i - 1];
            }
            game.save.daily[0] = (DailyRecord){.day = game.day};
            slot = 0;
        }
        if (score > game.save.daily[slot].score) {
            game.new_record = score > 0;
            game.save.daily[slot].score = score;
            game.save.daily[slot].words = game.round.found_count;
        }
        return;
    }
    for (int i = 0; i < FREE_SLOTS; i++) {
        if (score > game.save.free_best[i].score) {
            for (int j = FREE_SLOTS - 1; j > i; j--) {
                game.save.free_best[j] = game.save.free_best[j - 1];
            }
            game.save.free_best[i] = (FreeRecord){
                score, (uint8_t)(game.round.found_count > 255 ? 255 : game.round.found_count),
                game.round.secret_found ? 1 : 0};
            game.rank = i + 1;
            game.new_record = i == 0;
            return;
        }
    }
}

static void end_round(void)
{
    record_result();
    save_now();
    game.screen = SCREEN_END;
    gs_redraw();
    gs_blip(330, 400, GS_WAVE_TRIANGLE, -40, 70);
}

static void move_selection(int direction)
{
    int next = lx_ring_step(&game.word, game.selected, direction);
    if (next == game.selected) {
        return;
    }
    int steps = ((next - game.selected) * direction + LX_RACK) % LX_RACK;
    game.target -= direction * steps * STEP;
    game.selected = next;
    game.ring_dirty = true;
    gs_blip((uint16_t)(1400 + 60 * next), 12, GS_WAVE_SQUARE, 0, 25);
}

static void shuffle_rack(void)
{
    for (int i = LX_RACK - 1; i > 0; i--) {
        int j = (int)gs_rand_below((uint32_t)i + 1u);
        char swap = game.round.rack[i];
        game.round.rack[i] = game.round.rack[j];
        game.round.rack[j] = swap;
    }
    game.target -= TURN;
    game.ring_dirty = true;
    gs_blip(520, 160, GS_WAVE_TRIANGLE, 60, 50);
}

static void submit(void)
{
    if (game.word.length == 0) {
        shuffle_rack();
        return;
    }
    uint64_t key = lx_word_key(&game.word, game.round.rack);
    uint32_t points = 0;
    bool secret_before = game.round.secret_found;
    LxResult result = lx_round_submit(&game.round, &game.dict, "parole.bin", key, &points);
    char text[40];
    switch (result) {
    case LX_OK: {
        char *at = append(text, "+");
        at = append_number(at, points);
        at = append(at, " ");
        lx_decode(key, at);
        if (!secret_before && game.round.secret_found) {
            show_message("Parola nascosta! +30", ORANGE);
            gs_blip(784, 120, GS_WAVE_TRIANGLE, 0, 70);
            gs_blip(1175, 260, GS_WAVE_TRIANGLE, 30, 60);
        } else {
            show_message(text, GREEN);
            gs_blip((uint16_t)(600 + 80 * game.word.length), 140, GS_WAVE_TRIANGLE, 50, 70);
        }
        game.word.length = 0;
        game.hud_dirty = game.list_dirty = true;
        break;
    }
    case LX_SHORT:
        show_message("Almeno 3 lettere", YELLOW);
        gs_blip(220, 120, GS_WAVE_SQUARE, 0, 40);
        return;
    case LX_ALREADY:
        show_message("Già trovata", YELLOW);
        game.word.length = 0;
        gs_blip(260, 120, GS_WAVE_SQUARE, 0, 40);
        break;
    case LX_UNKNOWN:
        show_message("Non è nel dizionario", RED);
        game.word.length = 0;
        gs_blip(150, 220, GS_WAVE_SQUARE, -20, 50);
        break;
    case LX_NO_DICTIONARY:
        show_message("Dizionario illeggibile", RED);
        return;
    }
    game.word_dirty = game.ring_dirty = true;
}

static void play(const GsInput *input)
{
    if (input->wheel != 0) {
        int direction = input->wheel > 0 ? 1 : -1;
        int count = input->wheel > 0 ? input->wheel : -input->wheel;
        for (int i = 0; i < count; i++) {
            move_selection(direction);
        }
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        if (lx_word_add(&game.word, (uint8_t)game.selected)) {
            game.message_shown = false;
            game.word_dirty = game.ring_dirty = true;
            gs_blip((uint16_t)(500 + 40 * game.word.length), 50, GS_WAVE_TRIANGLE, 10, 55);
        } else {
            gs_blip(180, 60, GS_WAVE_SQUARE, 0, 30);
        }
    }
    if ((input->pressed & GS_BTN_DOWN) != 0 && lx_word_back(&game.word)) {
        game.word_dirty = game.ring_dirty = true;
        gs_blip(330, 50, GS_WAVE_TRIANGLE, -20, 45);
    }
    if ((input->held & GS_BTN_DOWN) != 0 && game.word.length > 0) {
        game.word.length = 0;
        game.word_dirty = game.ring_dirty = true;
        gs_blip(200, 120, GS_WAVE_TRIANGLE, -40, 45);
    }
    if ((input->pressed & GS_BTN_UP) != 0) {
        submit();
    }
    if (game.message_shown && gs_frame() >= game.message_until) {
        game.message_shown = false;
        game.word_dirty = true;
    }
    int seconds = seconds_left();
    if (seconds != game.shown_seconds) {
        game.shown_seconds = seconds;
        game.hud_dirty = true;
        if (seconds > 0 && seconds <= 5) {
            gs_blip(880, 40, GS_WAVE_SQUARE, 0, 35);
        }
    }
    if (seconds == 0) {
        end_round();
    }
}

static void animate_ring(void)
{
    if (game.angle != game.target) {
        int32_t delta = game.target - game.angle;
        int32_t move = delta / 3;
        if (move == 0) {
            move = delta > 0 ? 1 : -1;
        }
        game.angle += move;
        game.ring_dirty = true;
    }
    if (game.angle == game.target && (game.angle <= -TURN || game.angle >= TURN)) {
        game.angle %= TURN;
        game.target = game.angle;
    }
}

static void flush(void)
{
    if (game.hud_dirty) {
        paint(0, HUD_H + 1, paint_hud);
    }
    if (game.list_dirty) {
        paint(HUD_H + 1, WORD_Y, paint_list);
    }
    if (game.word_dirty) {
        paint(WORD_Y, WORD_BOTTOM, paint_word);
    }
    if (game.ring_dirty) {
        paint_box(RING_X, RING_Y, GS_W - RING_X, GS_H, paint_ring);
    }
    game.hud_dirty = game.list_dirty = game.word_dirty = game.ring_dirty = false;
}

static void title(const GsInput *input)
{
    if (input->wheel != 0) {
        game.menu = (game.menu + (input->wheel > 0 ? 1 : MENU_ITEMS - 1)) % MENU_ITEMS;
        gs_blip(1200, 12, GS_WAVE_SQUARE, 0, 25);
        paint(MENU_Y - 4, MENU_Y + MENU_ITEMS * MENU_ROW, paint_title);
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        bool ready = game.dict.ready && game.seed_count > 0;
        if (game.menu == 0 && ready) {
            begin_round(false);
        } else if (game.menu == 1 && ready) {
            open_screen(SCREEN_DATE);
        } else if (game.menu == 2) {
            open_screen(SCREEN_RECORDS);
        } else {
            gs_blip(150, 200, GS_WAVE_SQUARE, 0, 40);
        }
        return;
    }
    if (gs_frame() % 2 == 0) {
        game.angle--;
        game.target = game.angle;
        paint_box(RING_X, RING_Y, GS_W - RING_X, GS_H, paint_ring);
    }
}

static void date_screen(const GsInput *input)
{
    if (input->wheel != 0) {
        int32_t day = (int32_t)game.day + input->wheel;
        game.day = day < 0 ? 0u : (uint32_t)day;
        gs_blip(1300, 12, GS_WAVE_SQUARE, 0, 25);
        paint(70, 140, paint_date);
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        begin_round(true);
    } else if ((input->pressed & GS_BTN_DOWN) != 0) {
        open_screen(SCREEN_TITLE);
    }
}

static void end_screen(const GsInput *input)
{
    if (input->wheel != 0) {
        int rows = end_columns_rows();
        int limit = rows > END_ROWS ? rows - END_ROWS : 0;
        int scroll = game.scroll + (input->wheel > 0 ? 1 : -1);
        scroll = scroll < 0 ? 0 : scroll > limit ? limit : scroll;
        if (scroll != game.scroll) {
            game.scroll = scroll;
            paint(END_LIST_Y, END_LIST_Y + END_ROWS * ROW_H, paint_end);
        }
    }
    if ((input->pressed & GS_BTN_OK) != 0) {
        open_screen(SCREEN_TITLE);
    } else if ((input->pressed & GS_BTN_UP) != 0) {
        begin_round(game.daily);
    }
}

static void frame(const GsInput *input)
{
    switch (game.screen) {
    case SCREEN_TITLE:
        title(input);
        return;
    case SCREEN_DATE:
        date_screen(input);
        return;
    case SCREEN_RECORDS:
        if ((input->pressed & (GS_BTN_OK | GS_BTN_DOWN)) != 0) {
            open_screen(SCREEN_TITLE);
        }
        return;
    case SCREEN_END:
        end_screen(input);
        return;
    case SCREEN_LOAD: {
        bool done = lx_round_scan_step(&game.round, &game.dict, "parole.bin",
                                       (uint8_t *)gs_buffer(), LX_SCAN_BYTES);
        uint32_t elapsed = gs_frame() - game.start_frame;
        int label = done ? 3 - (int)(elapsed / FPS) : 4;
        if (done && elapsed >= COUNTDOWN_FRAMES) {
            game.screen = SCREEN_PLAY;
            game.start_frame = gs_frame();
            game.shown_seconds = ROUND_SECONDS;
            game.hud_dirty = game.word_dirty = game.ring_dirty = true;
            gs_blip(988, 200, GS_WAVE_TRIANGLE, 20, 70);
        } else if (label != game.load_label) {
            game.load_label = label;
            game.word_dirty = game.hud_dirty = true;
        }
        animate_ring();
        flush();
        return;
    }
    case SCREEN_PLAY:
        play(input);
        if (game.screen != SCREEN_PLAY) {
            return;
        }
        animate_ring();
        flush();
        return;
    }
}

const GsGame parole_game = {.fps = FPS,
                            .background = GS_RGB(18, 18, 24),
                            .start = start,
                            .frame = frame,
                            .redraw = redraw,
                            .leave = save_now};

#include "lyrics_screen.h"

#include <stddef.h>

#include "hal/storage.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/navigation.h"

enum {
    LINE_CAPACITY = 640,
    TOP_GAP = 8,
    LINE_GAP = 6,
    EASE = 4,
    PEEK_BYTES = 20,
    COMMENT_BLOCK = 4,
    LAST_BLOCK = 0x80,
    MANUAL_MS = 4000
};

static bool digit(char c)
{
    return c >= '0' && c <= '9';
}

static uint32_t number(char **cursor)
{
    uint32_t value = 0;
    while (digit(**cursor)) {
        value = value * 10 + (uint32_t)(*(*cursor)++ - '0');
    }
    return value;
}

static bool stamp(char **at, uint32_t *tenths)
{
    char *cursor = *at + 1;
    if (!digit(*cursor)) {
        return false;
    }
    uint32_t minutes = number(&cursor);
    if (*cursor++ != ':' || !digit(*cursor)) {
        return false;
    }
    uint32_t seconds = number(&cursor);
    uint32_t tenth = 0;
    if (*cursor == '.' || *cursor == ':') {
        cursor++;
        tenth = digit(*cursor) ? (uint32_t)(*cursor - '0') : 0;
        number(&cursor);
    }
    if (*cursor != ']') {
        return false;
    }
    *tenths = (minutes * 60 + seconds) * 10 + tenth;
    *at = cursor + 1;
    return true;
}

uint16_t lyrics_parse(char *text, LyricsLine *lines, uint16_t capacity, bool *synced)
{
    uint16_t count = 0;
    uint32_t tenths = 0;
    char *cursor = text;
    *synced = false;
    while (*cursor != '\0' && count < capacity) {
        char *line = cursor;
        while (*cursor != '\0' && *cursor != '\n' && *cursor != '\r') {
            cursor++;
        }
        if (*cursor == '\r' && cursor[1] == '\n') {
            *cursor = '\0';
            cursor += 2;
        } else if (*cursor != '\0') {
            *cursor++ = '\0';
        }
        char *start = line;
        bool stamped = false;
        uint32_t first = tenths;
        while (*line == '[' && stamp(&line, &first)) {
            tenths = stamped ? tenths : first;
            stamped = true;
        }
        if (*start == '[' && !stamped) {
            continue;
        }
        *synced |= stamped;
        lines[count++] = (LyricsLine){.offset = (uint16_t)(line - text), .tenths = (uint16_t)tenths};
    }
    return count;
}

int lyrics_current_line(const LyricsLine *lines, uint16_t count, uint32_t position_ms)
{
    int current = 0;
    for (int index = 0; index < count && lines[index].tenths * 100u <= position_ms; index++) {
        current = lines[index].tenths != lines[current].tenths ? index : current;
    }
    return current;
}

static uint32_t le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static uint32_t key_length(const uint8_t *comment, uint32_t length)
{
    static const char *const KEYS[] = {"LYRICS=", "UNSYNCEDLYRICS="};
    for (int key = 0; key < 2; key++) {
        uint32_t index = 0;
        for (; KEYS[key][index] != '\0' && index < length && index < PEEK_BYTES - 4 &&
               (comment[index] & 0xDF) == (KEYS[key][index] & 0xDF);
             index++) {
        }
        if (KEYS[key][index] == '\0') {
            return index;
        }
    }
    return 0;
}

static uint32_t read_lyrics(const char *path, char *buffer, uint32_t capacity)
{
    HalFile file;
    uint8_t peek[PEEK_BYTES];
    uint32_t length = 0;
    if (!hal_file_open(&file, path)) {
        return 0;
    }
    bool last = !hal_file_read(file, 0, peek, 4) || le32(peek) != 0x43614C66u;
    for (uint32_t offset = 4; !last && length == 0 && hal_file_read(file, offset, peek, 4);) {
        last = (peek[0] & LAST_BLOCK) != 0;
        uint32_t at = offset + 4;
        offset = at + ((uint32_t)peek[1] << 16 | (uint32_t)peek[2] << 8 | peek[3]);
        if ((peek[0] & ~LAST_BLOCK) != COMMENT_BLOCK || !hal_file_read(file, at, peek, 4)) {
            continue;
        }
        at += 4 + le32(peek);
        uint32_t comments = hal_file_read(file, at, peek, 4) ? le32(peek) : 0;
        for (at += 4; comments > 0 && at < offset && length == 0; comments--) {
            if (!hal_file_read(file, at, peek, PEEK_BYTES)) {
                break;
            }
            uint32_t size = le32(peek);
            if (offset - at < 4 || size > offset - at - 4) {
                break;
            }
            uint32_t key = key_length(peek + 4, size);
            if (key > 0) {
                length = size - key < capacity - 1 ? size - key : capacity - 1;
                length = hal_file_read(file, at + 4 + key, buffer, length) ? length : 0;
            }
            at += 4 + size;
        }
    }
    hal_file_close(&file);
    buffer[length] = '\0';
    return length;
}

static void load(LyricsScreen *lyrics, uint16_t track)
{
    lyrics->loaded = true;
    lyrics->track = track;
    lyrics->count = 0;
    lyrics->scroll = 0;
    lyrics->target = 0;
    lyrics->followed = -1;
    lyrics->manual_until_ms = 0;
    CoverCache *covers = lyrics->covers;
    char path[PLAYER_PATH_CAPACITY];
    if (covers == NULL || !player_track_path(lyrics->player, track, path, sizeof path)) {
        return;
    }
    covers->full_state = COVER_EMPTY;
    lyrics->lines = (LyricsLine *)(void *)covers->full;
    lyrics->text = (char *)(lyrics->lines + LINE_CAPACITY);
    uint32_t capacity = (uint32_t)(sizeof covers->full - LINE_CAPACITY * sizeof(LyricsLine));
    if (read_lyrics(path, lyrics->text, capacity) > 0) {
        lyrics->count = lyrics_parse(lyrics->text, lyrics->lines, LINE_CAPACITY, &lyrics->synced);
    }
}

static int text_width_of(const LyricsScreen *lyrics)
{
    return theme_content_area(lyrics->theme).width - 2 * lyrics->theme->metrics.padding;
}

static int line_height(const LyricsScreen *lyrics, int line)
{
    const Font *font = lyrics->theme->fonts.body;
    int height = label_wrapped_height(font, lyrics->text + lyrics->lines[line].offset, text_width_of(lyrics));
    return (height > 0 ? height : font_line_height(font)) + LINE_GAP;
}

static int32_t line_top(const LyricsScreen *lyrics, int line)
{
    int32_t y = 0;
    for (int index = 0; index < line && index < lyrics->count; index++) {
        y += line_height(lyrics, index);
    }
    return y;
}

static int32_t clamp_scroll(const LyricsScreen *lyrics, int32_t value)
{
    int32_t last = line_top(lyrics, lyrics->count) - theme_content_area(lyrics->theme).height / 2;
    value = value > last ? last : value;
    return value < 0 ? 0 : value;
}

static void update(void *context, uint32_t now_ms)
{
    LyricsScreen *lyrics = context;
    lyrics->now_ms = now_ms;
    PlayerStatus status = player_status(lyrics->player);
    if (status.has_track && (!lyrics->loaded || status.track != lyrics->track)) {
        load(lyrics, status.track);
    }
    if (lyrics->count == 0) {
        return;
    }
    if (lyrics->synced && (int32_t)(now_ms - lyrics->manual_until_ms) >= 0) {
        int current = lyrics_current_line(lyrics->lines, lyrics->count, status.position_ms);
        if (current != lyrics->followed) {
            lyrics->followed = (int16_t)current;
            lyrics->target =
                clamp_scroll(lyrics, line_top(lyrics, current) - theme_content_area(lyrics->theme).height / 3);
        }
    }
    int32_t step = (lyrics->target - lyrics->scroll) / EASE;
    step = step != 0 ? step : lyrics->target > lyrics->scroll ? 1 : lyrics->target < lyrics->scroll ? -1 : 0;
    lyrics->scroll += step;
}

static void enter(void *context, uint32_t now_ms)
{
    LyricsScreen *lyrics = context;
    lyrics->loaded = false;
    update(lyrics, now_ms);
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    LyricsScreen *lyrics = context;
    Navigation navigation = navigation_from_key(event);
    int direction = navigation.intent == NAVIGATION_NEXT ? 1 : navigation.intent == NAVIGATION_PREVIOUS ? -1 : 0;
    if (direction == 0) {
        return navigation.intent == NAVIGATION_SELECT ? screen_action_pop() : navigation_exit_action(event);
    }
    if (lyrics->count > 0) {
        lyrics->target = clamp_scroll(lyrics, lyrics->target + direction * font_line_height(lyrics->theme->fonts.body));
        lyrics->manual_until_ms = now_ms + MANUAL_MS;
        lyrics->followed = -1;
    }
    return screen_action_none();
}

static void draw(void *context, Canvas *canvas)
{
    const LyricsScreen *lyrics = context;
    const Theme *theme = lyrics->theme;
    Rect content = theme_content_area(theme);
    canvas_fill_rect(canvas, content, COLOR_RGB(255, 255, 255));
    header_draw(canvas, theme, "Lyrics");
    if (lyrics->count == 0) {
        TextStyle style = {.font = theme->fonts.body, .color = theme->colors.text_secondary};
        const char *text = lyrics->loaded ? "No lyrics" : "";
        label_draw(canvas, style, (Label){label_centered_area(style.font, content, text), text});
        return;
    }
    int current = lyrics->synced ? lyrics_current_line(lyrics->lines, lyrics->count,
                                                       player_status(lyrics->player).position_ms)
                                 : -1;
    int width = text_width_of(lyrics);
    int32_t y = content.y + TOP_GAP - lyrics->scroll;
    for (int line = 0; line < lyrics->count && y < content.y + content.height; line++) {
        int height = line_height(lyrics, line);
        if (y + height > content.y) {
            bool lit = !lyrics->synced || line == current;
            TextStyle style = {.font = theme->fonts.body, .color = lit ? COLOR_RGB(0, 0, 0) : COLOR_RGB(142, 142, 147)};
            Rect area = {content.x + theme->metrics.padding, (int)y, width, height - LINE_GAP};
            label_draw_wrapped(canvas, style, area, lyrics->text + lyrics->lines[line].offset);
        }
        y += height;
    }
    header_draw(canvas, theme, "Lyrics");
}

Screen *lyrics_screen_init(LyricsScreen *lyrics, Player *player, CoverCache *covers, const Theme *theme)
{
    *lyrics = (LyricsScreen){.player = player, .covers = covers, .theme = theme};
    lyrics->screen = (Screen){.title = "Lyrics", .context = lyrics, .stays_on_wake = true, .enter = enter,
                              .handle_key = handle_key,
                              .update = update, .draw = draw};
    return &lyrics->screen;
}

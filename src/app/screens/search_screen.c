#include "search_screen.h"

#include <stdint.h>

#include "core/utf8.h"
#include "hal/audio.h"
#include "high_ram.h"
#include "library/sort_key.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/list_navigation.h"
#include "ui/navigation.h"

enum {
    QUERY_CAPACITY = 20,
    RESULT_CAPACITY = 64,
    LABEL_CAPACITY = 64,
    LABEL_ROWS = 12,
    STEPS_PER_UPDATE = 150,
    AUDIO_SERVICE_STEPS = 8,
    FIELD_HEIGHT = 26,
    STRIP_HEIGHT = 30,
    KIND_SHIFT = 16,
    LETTER_COUNT = 36,
    TOKEN_SPACE = 36,
    TOKEN_DELETE = 37,
    TOKEN_DONE = 38,
    TOKEN_COUNT = 39,
    TOKEN_GAP = 10,
    KIND_SONG = 2,
    KIND_DONE = 3
};

typedef struct Search {
    Screen screen;
    SearchConfig config;
    ListModel model;
    ListView list;
    char query[QUERY_CAPACITY + 2];
    uint8_t length;
    uint8_t token;
    uint8_t kind;
    bool browsing;
    uint16_t count;
    uint32_t position;
    uint32_t now_ms;
} Search;

static Search search;
static struct {
    uint32_t results[RESULT_CAPACITY];
    int32_t label_index[LABEL_ROWS];
    char labels[LABEL_ROWS][LABEL_CAPACITY];
} cache HIGH_RAM;

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
static const char *const SPECIAL_TOKENS[] = {"Space", "Delete", "Done"};
static const char *const KIND_NAMES[] = {"Artist", "Album", "Song"};
static const LibrarySection KIND_SECTIONS[] = {LIBRARY_ARTISTS, LIBRARY_ALBUMS, LIBRARY_TRACKS};

static char fold(uint32_t code_point)
{
    char folded = sort_key_fold(code_point);
    bool kept = (folded >= 'a' && folded <= 'z') || (folded >= '0' && folded <= '9') || folded == ' ';
    return kept ? folded : '-';
}

bool search_matches(const char *query, const char *text)
{
    bool start = true;
    while (*text != '\0') {
        const char *probe = text;
        const char *wanted = query;
        while (start && *wanted != '\0' && fold(utf8_next(&probe)) == (char)(*wanted | 0x20)) {
            wanted++;
        }
        if (start && *wanted == '\0') {
            return true;
        }
        char folded = fold(utf8_next(&text));
        start = folded == ' ' || folded == '-';
    }
    return false;
}

static bool read_name(const Library *library, uint32_t kind, uint32_t index, char *text, size_t capacity)
{
    uint32_t name = 0;
    bool read = false;
    if (kind == 0) {
        LibraryGroup group;
        read = library_read_group(library, LIBRARY_ARTISTS, index, &group);
        name = group.name;
    } else if (kind == 1) {
        LibraryAlbum album;
        read = library_read_album(library, index, &album);
        name = album.title;
    } else {
        LibraryTrack track;
        read = library_read_track(library, index, &track);
        name = track.title;
    }
    return read && library_read_string(library, name, text, capacity);
}

static void restart(Search *s)
{
    s->kind = s->length > 0 ? 0 : KIND_DONE;
    s->position = 0;
    s->count = 0;
    for (int row = 0; row < LABEL_ROWS; row++) {
        cache.label_index[row] = -1;
    }
    list_view_select(&s->list, 0, s->now_ms);
}

static void step(Search *s)
{
    const Library *library = s->config.library;
    char text[2 * LABEL_CAPACITY];
    for (int budget = STEPS_PER_UPDATE; budget > 0 && s->kind < KIND_DONE && s->count < RESULT_CAPACITY;
         budget--) {
        if (s->position >= library_music_count(library, KIND_SECTIONS[s->kind])) {
            s->kind++;
            s->position = 0;
            continue;
        }
        if (budget % AUDIO_SERVICE_STEPS == 0) {
            hal_audio_service();
        }
        if (read_name(library, s->kind, s->position, text, sizeof text) && search_matches(s->query, text)) {
            cache.results[s->count++] = (uint32_t)s->kind << KIND_SHIFT | s->position;
        }
        s->position++;
    }
}

static int result_count(const void *context)
{
    const Search *s = context;
    return s->count;
}

static const char *result_label(const void *context, int index)
{
    const Search *s = context;
    int row = index % LABEL_ROWS;
    char *label = cache.labels[row];
    if (cache.label_index[row] != index) {
        uint32_t result = cache.results[index];
        if (!read_name(s->config.library, (result >> KIND_SHIFT) % KIND_DONE, result & 0xFFFFu, label,
                       LABEL_CAPACITY)) {
            label[0] = '\0';
        }
        cache.label_index[row] = index;
    }
    label[LABEL_CAPACITY - 1] = '\0';
    return label;
}

static const char *result_kind(const void *context, int index)
{
    (void)context;
    return KIND_NAMES[(cache.results[index] >> KIND_SHIFT) % KIND_DONE];
}

static ScreenAction open_result(void *context, int index)
{
    Search *s = context;
    uint32_t result = cache.results[index];
    uint16_t item = (uint16_t)result;
    BrowseQuery query = {.kind = BROWSE_ALBUM_TRACKS, .group = LIBRARY_ARTISTS, .subject = item,
                         .artist = LIBRARY_NONE};
    if (result >> KIND_SHIFT == KIND_SONG) {
        LibraryTrack track;
        LibraryAlbum album;
        if (!library_read_track(s->config.library, item, &track) ||
            !library_read_album(s->config.library, track.album, &album)) {
            return screen_action_none();
        }
        query.subject = track.album;
        player_play_list(s->config.player, query, (uint32_t)(item - album.first_track), s->now_ms);
        return screen_action_push(s->config.now_playing);
    }
    if (result >> KIND_SHIFT == 0) {
        query.kind = BROWSE_GROUP_ALBUMS;
    }
    Screen *opened = browse_pool_open(s->config.browse, 0, query);
    return opened != NULL ? screen_action_push(opened) : screen_action_none();
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    Search *s = context;
    s->now_ms = now_ms;
    Navigation navigation = navigation_from_key(event);
    if (s->browsing) {
        if (navigation.intent == NAVIGATION_BACK) {
            s->browsing = false;
            return screen_action_none();
        }
        return list_navigation_handle(&s->list, event, now_ms,
                                      (ListSelection){.select = open_result, .context = s});
    }
    int direction = navigation.intent == NAVIGATION_NEXT ? 1 : navigation.intent == NAVIGATION_PREVIOUS ? -1 : 0;
    if (direction != 0) {
        s->token = (uint8_t)((s->token + TOKEN_COUNT + direction) % TOKEN_COUNT);
        return screen_action_none();
    }
    if (navigation.intent != NAVIGATION_SELECT) {
        return navigation_exit_action(event);
    }
    if (s->token == TOKEN_DONE) {
        s->browsing = s->count > 0;
        return screen_action_none();
    }
    if (s->token == TOKEN_DELETE) {
        s->length = s->length > 0 ? (uint8_t)(s->length - 1) : 0;
    } else if (s->length < QUERY_CAPACITY) {
        s->query[s->length++] = s->token == TOKEN_SPACE ? ' ' : LETTERS[s->token];
    }
    s->query[s->length] = '\0';
    restart(s);
    return screen_action_none();
}

static Rect list_area(const Theme *theme)
{
    Rect content = theme_content_area(theme);
    return (Rect){content.x, content.y + FIELD_HEIGHT, content.width,
                  content.height - FIELD_HEIGHT - STRIP_HEIGHT};
}

static void enter(void *context, uint32_t now_ms)
{
    Search *s = context;
    s->now_ms = now_ms;
}

ScreenAction search_screen_open(void *context)
{
    Search *s = context;
    s->length = 0;
    s->query[0] = '\0';
    s->token = 0;
    s->browsing = false;
    restart(s);
    return screen_action_push(&s->screen);
}

static void update(void *context, uint32_t now_ms)
{
    Search *s = context;
    s->now_ms = now_ms;
    step(s);
    s->list.visible_rows = list_area(s->config.theme).height / s->config.theme->metrics.row_height;
}

static const char *token_text(int token, char *letter)
{
    if (token >= LETTER_COUNT) {
        return SPECIAL_TOKENS[token - LETTER_COUNT];
    }
    letter[0] = LETTERS[token];
    letter[1] = '\0';
    return letter;
}

static void draw_token(const Search *s, Canvas *canvas, Rect strip, int token, int x, bool selected)
{
    const Theme *theme = s->config.theme;
    char letter[2];
    const char *text = token_text(token, letter);
    int width = text_width(theme->fonts.body, text);
    Color color = theme->colors.text;
    if (selected) {
        canvas_fill_gradient(canvas, (Rect){x - 6, strip.y + 4, width + 12, strip.height - 7},
                             theme->colors.selection_top, theme->colors.selection_background);
        color = theme->colors.selection_text;
    }
    label_draw(canvas, (TextStyle){.font = theme->fonts.body, .color = color},
               (Label){(Rect){x, strip.y, width, strip.height}, text});
}

static int token_width(const Search *s, int token)
{
    char letter[2];
    return text_width(s->config.theme->fonts.body, token_text(token, letter));
}

static void draw_strip(const Search *s, Canvas *canvas, Rect strip)
{
    canvas_fill_gradient(canvas, strip, COLOR_RGB(250, 250, 250), COLOR_RGB(218, 222, 228));
    canvas_fill_rect(canvas, (Rect){strip.x, strip.y, strip.width, 1}, s->config.theme->colors.divider);
    int width = token_width(s, s->token);
    int left = (strip.width - width) / 2;
    draw_token(s, canvas, strip, s->token, left, true);
    int right = left + width + TOKEN_GAP + 6;
    left -= TOKEN_GAP + 6;
    for (int offset = 1; offset < TOKEN_COUNT / 2; offset++) {
        int after = (s->token + offset) % TOKEN_COUNT;
        int before = (s->token + TOKEN_COUNT - offset) % TOKEN_COUNT;
        left -= token_width(s, before);
        draw_token(s, canvas, strip, before, left, false);
        draw_token(s, canvas, strip, after, right, false);
        right += token_width(s, after) + TOKEN_GAP;
        left -= TOKEN_GAP;
    }
}

static void draw(void *context, Canvas *canvas)
{
    const Search *s = context;
    const Theme *theme = s->config.theme;
    Rect content = theme_content_area(theme);
    header_draw(canvas, theme, "Search");
    Rect field = {content.x, content.y, content.width, FIELD_HEIGHT};
    canvas_fill_rect(canvas, field, COLOR_RGB(236, 238, 241));
    canvas_fill_rect(canvas, (Rect){field.x, field.y + FIELD_HEIGHT - 1, field.width, 1}, theme->colors.divider);
    char shown[QUERY_CAPACITY + 2];
    for (int index = 0; index <= s->length; index++) {
        shown[index] = index < s->length ? s->query[index] : (s->browsing ? '\0' : '_');
    }
    shown[s->length + 1] = '\0';
    bool hint = s->length == 0 && !s->browsing;
    TextStyle style = {.font = hint ? theme->fonts.small : theme->fonts.title,
                       .color = hint ? theme->colors.text_secondary : theme->colors.text};
    int padding = theme->metrics.padding;
    Rect text = {field.x + padding, field.y, field.width - 2 * padding, FIELD_HEIGHT};
    label_draw(canvas, style, (Label){text, hint ? "Turn to pick letters, OK to add" : shown});
    Rect list = list_area(theme);
    if (s->count > 0) {
        ListView view = s->list;
        view.selected = s->browsing ? view.selected : -1;
        list_view_draw(&view, canvas, list, s->now_ms);
    } else if (s->kind == KIND_DONE && s->length > 0) {
        TextStyle none = {.font = theme->fonts.body, .color = theme->colors.text_secondary};
        label_draw(canvas, none, (Label){label_centered_area(none.font, list, "No results"), "No results"});
    }
    draw_strip(s, canvas, (Rect){content.x, content.y + content.height - STRIP_HEIGHT, content.width, STRIP_HEIGHT});
}

void search_screen_forget(void)
{
    search_screen_open(&search);
}

void *search_screen_init(SearchConfig config)
{
    Search *s = &search;
    *s = (Search){.config = config, .kind = KIND_DONE};
    s->model = (ListModel){.context = s, .count = result_count, .label = result_label, .detail = result_kind};
    list_view_init(&s->list, &s->model, config.theme, 0);
    s->screen = (Screen){.title = "Search", .context = s, .double_ok = SCREEN_DOUBLE_OK_NONE, .enter = enter, .handle_key = handle_key,
                         .update = update, .draw = draw};
    return s;
}

const char *search_screen_query(void)
{
    return search.query;
}

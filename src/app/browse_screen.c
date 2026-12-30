#include "browse_screen.h"

#include <stdbool.h>
#include <stddef.h>

#include "core/format.h"
#include "core/lang.h"
#include "core/string_builder.h"
#include "hal/audio.h"
#include "hal/clock.h"
#include "library/sort_key.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/list_navigation.h"

enum {
    NO_LEVEL = -1
};

static const char EMPTY_MESSAGE[] = "Nothing here";
static const char NO_RATED_MESSAGE[] = "Rate songs in Now Playing";
static const char NO_BOOKS_MESSAGE[] = "Put books in an Audiobooks folder";
static const char NO_SHOWS_MESSAGE[] = "Put shows in a Podcasts folder";
static const char FAVORITES_TITLE[] = "Favorites";
static const char AUDIOBOOKS_TITLE[] = "Audiobooks";
static const char PODCASTS_TITLE[] = "Podcasts";
static const char RESUME_LABEL[] = "Resume";
enum { RESUME_TIME_CAPACITY = 16 };

static int min_of(int first, int second)
{
    return first < second ? first : second;
}

static BrowseRows *rows_of_level(BrowsePool *pool, int level)
{
    for (int slot = 0; slot < BROWSE_ROW_CACHES; slot++) {
        if (pool->rows[slot].level == level) {
            return &pool->rows[slot];
        }
    }
    return NULL;
}

static const BrowseRows *cached_rows(const BrowseScreen *browse)
{
    const BrowsePool *pool = browse->pool;
    for (int slot = 0; slot < BROWSE_ROW_CACHES; slot++) {
        if (pool->rows[slot].level == browse->level) {
            return &pool->rows[slot];
        }
    }
    return NULL;
}

static BrowseRows *rows_to_fill(BrowseScreen *browse)
{
    BrowsePool *pool = browse->pool;
    BrowseRows *rows = rows_of_level(pool, browse->level);
    if (rows == NULL) {
        rows = &pool->rows[0];
        for (int slot = 1; slot < BROWSE_ROW_CACHES; slot++) {
            if (pool->rows[slot].used < rows->used) {
                rows = &pool->rows[slot];
            }
        }
    }
    rows->used = ++pool->row_uses;
    return rows;
}

static void forget_rows(BrowseScreen *browse)
{
    BrowseRows *rows = rows_of_level(browse->pool, browse->level);
    if (rows != NULL) {
        rows->level = NO_LEVEL;
    }
}

static bool rows_current(const BrowseScreen *browse)
{
    const BrowseRows *rows = cached_rows(browse);
    return rows != NULL && rows->first == browse->list.top;
}

static int resume_offset(const BrowseScreen *browse)
{
    return browse->resume_row ? 1 : 0;
}

static bool item_at(const BrowseScreen *browse, int index, BrowseItem *item)
{
    index -= resume_offset(browse);
    if (index < 0) {
        return false;
    }
    return browse_item(browse->pool->config.library, browse->query, (uint32_t)index, item);
}

static void describe_spoken(const BrowseScreen *browse, BrowseItem item, char *detail)
{
    const SpokenStore *spoken = browse->pool->config.spoken;
    if (browse->shelf == SPOKEN_NONE || spoken == NULL) {
        return;
    }
    SpokenRow row = {
        .shelf = browse->shelf, .item = item, .detail = detail, .capacity = BROWSE_DETAIL_CAPACITY};
    spoken_store_describe(spoken, row);
}

static void load_resume_row(const BrowseScreen *browse, BrowseRows *rows, int row);

static void load_row(BrowseScreen *browse, BrowseRows *rows, int row, int index)
{
    BrowseText text = {rows->labels[row], BROWSE_LABEL_CAPACITY, rows->details[row],
                       BROWSE_DETAIL_CAPACITY};
    BrowseItem item;
    rows->details[row][0] = '\0';
    rows->opens[row] = false;
    if (index < resume_offset(browse)) {
        load_resume_row(browse, rows, row);
        return;
    }
    if (!item_at(browse, index, &item) ||
        !browse_item_text(browse->pool->config.library, browse->query, item, text)) {
        rows->labels[row][0] = '\0';
        rows->details[row][0] = '\0';
        return;
    }
    rows->opens[row] = item.kind != BROWSE_ITEM_TRACK;
    describe_spoken(browse, item, rows->details[row]);
}

static void refresh_rows(BrowseScreen *browse)
{
    if (rows_current(browse)) {
        return;
    }
    BrowseRows *rows = rows_to_fill(browse);
    rows->level = NO_LEVEL;
    int top = browse->list.top;
    int count = min_of(min_of(browse->list.visible_rows, BROWSE_ROWS), (int)browse->count - top);
    for (int row = 0; row < count; row++) {
        load_row(browse, rows, row, top + row);
    }
    rows->level = browse->level;
    rows->first = top;
    rows->count = count;
}

static const char *cached_text(const BrowseScreen *browse, int index, bool detail)
{
    const BrowseRows *rows = cached_rows(browse);
    int row = rows != NULL ? index - rows->first : -1;
    if (rows == NULL || row < 0 || row >= rows->count) {
        return "";
    }
    return detail ? rows->details[row] : rows->labels[row];
}

static int row_count(const void *context)
{
    const BrowseScreen *browse = context;
    return (int)browse->count;
}

static const char *row_label(const void *context, int index)
{
    return cached_text(context, index, false);
}

static const char *row_detail(const void *context, int index)
{
    const char *detail = cached_text(context, index, true);
    return detail[0] != '\0' ? detail : NULL;
}

static bool row_opens(const void *context, int index)
{
    const BrowseRows *rows = cached_rows(context);
    int row = rows != NULL ? index - rows->first : -1;
    return rows != NULL && row >= 0 && row < rows->count && rows->opens[row];
}

static bool is_lettered(BrowseKind kind)
{
    switch (kind) {
    case BROWSE_ARTISTS:
    case BROWSE_ALBUM_ARTISTS:
    case BROWSE_GENRES:
    case BROWSE_ALBUMS:
    case BROWSE_ALL_SONGS:
    case BROWSE_PLAYLISTS:
        return true;
    case BROWSE_GROUP_ALBUMS:
    case BROWSE_ALBUM_TRACKS:
    case BROWSE_FOLDER:
    case BROWSE_PLAYLIST_TRACKS:
    case BROWSE_RATED_TRACKS:
        break;
    }
    return false;
}

static int row_section(const void *context, int index)
{
    const BrowseScreen *browse = context;
    char label[BROWSE_LABEL_CAPACITY];
    char detail[BROWSE_DETAIL_CAPACITY];
    BrowseText text = {label, sizeof label, detail, sizeof detail};
    BrowseItem item;
    label[0] = '\0';
    if (item_at(browse, index, &item)) {
        browse_item_text(browse->pool->config.library, browse->query, item, text);
    }
    char initial[2] = {sort_key_initial(label), '\0'};
    return list_section_of_key(initial);
}

static bool is_loaded_track(const BrowseScreen *browse, int index)
{
    BrowseItem item;
    PlayerStatus status = player_status(browse->pool->config.player);
    return status.has_track && status.state != PLAYER_IDLE && item_at(browse, index, &item) &&
           item.kind == BROWSE_ITEM_TRACK && item.index == status.track;
}

static ScreenAction start_list(BrowseScreen *browse, BrowseQuery source, uint32_t position)
{
    BrowsePoolConfig *config = &browse->pool->config;
    PlayerListStart start = {.source = source,
                             .position = position,
                             .seed = hal_clock_microseconds(),
                             .in_order = browse->shelf != SPOKEN_NONE,
                             .from_start = browse->in_book};
    if (!player_play_from(config->player, start)) {
        return screen_action_none();
    }
    return screen_action_push(config->now_playing);
}

static ScreenAction play_from(BrowseScreen *browse, int index)
{
    if (is_loaded_track(browse, index)) {
        return screen_action_push(browse->pool->config.now_playing);
    }
    return start_list(browse, browse->query, (uint32_t)(index - resume_offset(browse)));
}

static bool playing_folder(const BrowseScreen *browse, uint16_t folder)
{
    LibraryTrack record;
    PlayerStatus status = player_status(browse->pool->config.player);
    return status.has_track && status.state != PLAYER_IDLE &&
           library_read_track(browse->pool->config.library, status.track, &record) &&
           record.folder == folder;
}

static bool resume_point(const BrowseScreen *browse, uint16_t *chapter, uint32_t *position_ms)
{
    const BrowsePoolConfig *config = &browse->pool->config;
    Bookmark bookmark;
    if (playing_folder(browse, browse->book)) {
        PlayerStatus status = player_status(config->player);
        *position_ms = status.position_ms;
        return spoken_chapter_of(config->library, status.track, chapter);
    }
    if (config->spoken == NULL || !spoken_store_book(config->spoken, browse->book, &bookmark) ||
        bookmark_finished(bookmark)) {
        return false;
    }
    *chapter = spoken_store_resume_chapter(config->spoken, browse->book);
    *position_ms = bookmark.position_ms;
    return true;
}

static void load_resume_row(const BrowseScreen *browse, BrowseRows *rows, int row)
{
    uint16_t chapter = 0;
    uint32_t position_ms = 0;
    char time[RESUME_TIME_CAPACITY];
    StringBuilder label = string_builder_make(rows->labels[row], BROWSE_LABEL_CAPACITY);
    string_builder_append(&label, RESUME_LABEL);
    if (!resume_point(browse, &chapter, &position_ms)) {
        return;
    }
    format_duration(position_ms, time, sizeof time);
    StringBuilder detail = string_builder_make(rows->details[row], BROWSE_DETAIL_CAPACITY);
    string_builder_append(&detail, "Ch ");
    string_builder_append_unsigned(&detail, (uint32_t)chapter + 1u);
    string_builder_append(&detail, " \xC2\xB7 ");
    string_builder_append(&detail, time);
}

static void refresh_book(BrowseScreen *browse)
{
    uint16_t chapter = 0;
    uint32_t position_ms = 0;
    browse->resume_row = false;
    browse->count = browse_count(browse->pool->config.library, browse->query);
    if (browse->in_book && resume_point(browse, &chapter, &position_ms)) {
        browse->resume_row = true;
        browse->count++;
    }
}

static ScreenAction open_child(BrowseScreen *browse, BrowseItem item)
{
    BrowseQuery child;
    if (!browse_child(browse->query, item, &child)) {
        return screen_action_none();
    }
    Screen *next = browse_pool_open(browse->pool, browse->level + 1, child);
    if (next == NULL) {
        return screen_action_none();
    }
    browse->pool->screens[browse->level + 1].shelf = browse->shelf;
    return screen_action_push(next);
}

static bool resumes_books(const BrowseScreen *browse, BrowseItem item)
{
    return browse->shelf == SPOKEN_AUDIOBOOK && browse->shelf_root &&
           item.kind == BROWSE_ITEM_FOLDER;
}

static ScreenAction open_book(BrowseScreen *browse, BrowseItem item)
{
    ScreenAction action = open_child(browse, item);
    if (action.target != NULL) {
        BrowseScreen *book = &browse->pool->screens[browse->level + 1];
        book->in_book = true;
        book->book = item.index;
        refresh_book(book);
    }
    return action;
}

static ScreenAction resume_book(BrowseScreen *browse)
{
    const BrowsePoolConfig *config = &browse->pool->config;
    LibraryFolder folder;
    if (config->spoken == NULL || !library_read_folder(config->library, browse->book, &folder) ||
        folder.track_count == 0) {
        return screen_action_none();
    }
    if (playing_folder(browse, browse->book)) {
        if (player_status(config->player).state == PLAYER_PAUSED) {
            player_toggle_pause(config->player);
        }
        return screen_action_push(config->now_playing);
    }
    uint16_t chapter = spoken_store_resume_chapter(config->spoken, browse->book);
    browse->in_book = false;
    ScreenAction action =
        start_list(browse, browse->query, (uint32_t)folder.subfolder_count + chapter);
    browse->in_book = true;
    return action;
}

static ScreenAction select_row(void *context, int index)
{
    BrowseScreen *browse = context;
    BrowseItem item;
    if (index < resume_offset(browse)) {
        return resume_book(browse);
    }
    if (!item_at(browse, index, &item)) {
        return screen_action_none();
    }
    if (item.kind == BROWSE_ITEM_TRACK) {
        return play_from(browse, index);
    }
    if (resumes_books(browse, item)) {
        return open_book(browse, item);
    }
    return open_child(browse, item);
}

static const char *up_next_message(PlayerUpNextResult result, bool next)
{
    switch (result) {
    case PLAYER_UP_NEXT_ADDED:
        return next ? "Playing next" : "Added to Up Next";
    case PLAYER_UP_NEXT_STARTED:
        return "Playing";
    case PLAYER_UP_NEXT_FULL:
        return "Up Next is full";
    case PLAYER_UP_NEXT_FAILED:
        break;
    }
    return "Couldn't play the song";
}

static ScreenAction queue_song(BrowsePool *pool, bool next)
{
    SongActions *actions = &pool->song_actions;
    Player *player = pool->config.player;
    PlayerUpNextResult result = next ? player_play_next(player, actions->track)
                                     : player_add_to_up_next(player, actions->track);
    if (pool->config.toast != NULL) {
        toast_show_icon(pool->config.toast, up_next_message(result, next), TOAST_ICON_CHECK, actions->now_ms);
    }
    return screen_action_pop();
}

static ScreenAction play_song_next(void *context)
{
    return queue_song(context, true);
}

static ScreenAction add_song_to_up_next(void *context)
{
    return queue_song(context, false);
}

static ScreenAction open_song_actions(BrowseScreen *browse, int index, uint16_t track)
{
    BrowsePool *pool = browse->pool;
    SongActions *actions = &pool->song_actions;
    actions->track = track;
    actions->now_ms = browse->now_ms;
    StringBuilder title = string_builder_make(actions->title, sizeof actions->title);
    string_builder_append(&title, row_label(browse, index));
    actions->items[0] = (MenuItem){.label = "Play Next", .select = play_song_next, .context = pool};
    actions->items[1] =
        (MenuItem){.label = "Add to Up Next", .select = add_song_to_up_next, .context = pool};
    MenuConfig config = {.title = actions->title,
                         .items = actions->items,
                         .item_count = SONG_ACTION_COUNT,
                         .theme = pool->config.theme};
    return screen_action_push(menu_screen_init(&actions->menu, config));
}

static ScreenAction hold_row(void *context, int index)
{
    BrowseScreen *browse = context;
    BrowseItem item;
    Player *player = browse->pool->config.player;
    if (player == NULL) {
        return screen_action_none();
    }
    if (item_at(browse, index, &item) && item.kind == BROWSE_ITEM_TRACK) {
        return player_status(player).has_track ? open_song_actions(browse, index, item.index)
                                               : play_from(browse, index);
    }
    player_toggle_pause(player);
    return screen_action_none();
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    BrowseScreen *browse = context;
    browse->now_ms = now_ms;
    if (event.key == KEY_PLAY && event.gesture == KEY_GESTURE_LONG_PRESS) {
        return hold_row(browse, browse->list.selected);
    }
    ListSelection selection = {.select = select_row, .hold = hold_row, .context = browse};
    return list_navigation_handle(&browse->list, event, now_ms, selection);
}

static void enter(void *context, uint32_t now_ms)
{
    BrowseScreen *browse = context;
    forget_rows(browse);
    browse->now_ms = now_ms;
    if (browse->in_book) {
        refresh_book(browse);
        list_view_select(&browse->list, browse->list.selected, now_ms);
    }
    if (browse->query.kind == BROWSE_RATED_TRACKS) {
        browse->count = browse_count(browse->pool->config.library, browse->query);
        list_view_select(&browse->list, browse->list.selected, now_ms);
    }
    list_view_restart_marquee(&browse->list, now_ms);
    refresh_rows(browse);
}

static void update(void *context, uint32_t now_ms)
{
    BrowseScreen *browse = context;
    browse->now_ms = now_ms;
    refresh_rows(browse);
}

static void draw_empty(Canvas *canvas, const Theme *theme, Rect content, const char *message)
{
    TextStyle style = {.font = theme->fonts.body, .color = theme->colors.text_secondary};
    canvas_fill_rect(canvas, content, theme->colors.background);
    if (text_width(style.font, lang_text(message)) > content.width) {
        label_draw_wrapped_centered(canvas, style, content, message);
        return;
    }
    Rect area = label_centered_area(style.font, content, message);
    label_draw(canvas, style, (Label){.area = area, .text = message});
}

static const char *empty_message(const BrowseScreen *browse)
{
    if (browse->query.kind == BROWSE_RATED_TRACKS) {
        return NO_RATED_MESSAGE;
    }
    if (browse->shelf_root) {
        return browse->shelf == SPOKEN_PODCAST ? NO_SHOWS_MESSAGE : NO_BOOKS_MESSAGE;
    }
    return EMPTY_MESSAGE;
}

static void draw(void *context, Canvas *canvas)
{
    const BrowseScreen *browse = context;
    const Theme *theme = browse->pool->config.theme;
    Rect content = theme_content_area(theme);
    header_draw(canvas, theme, browse->screen.title);
    if (browse->count == 0) {
        draw_empty(canvas, theme, content, empty_message(browse));
        return;
    }
    list_view_draw(&browse->list, canvas, content, browse->now_ms);
}

void browse_pool_init(BrowsePool *pool, BrowsePoolConfig config)
{
    pool->config = config;
    pool->row_uses = 0;
    for (int slot = 0; slot < BROWSE_ROW_CACHES; slot++) {
        pool->rows[slot] = (BrowseRows){.level = NO_LEVEL};
    }
}

Screen *browse_pool_open(BrowsePool *pool, int level, BrowseQuery query)
{
    if (level < 0 || level >= BROWSE_DEPTH) {
        return NULL;
    }
    BrowseScreen *browse = &pool->screens[level];
    browse->pool = pool;
    browse->level = level;
    browse->query = query;
    browse->shelf = SPOKEN_NONE;
    browse->shelf_root = false;
    browse->in_book = false;
    browse->resume_row = false;
    browse->book = 0;
    browse->count = browse_count(pool->config.library, query);
    browse_title(pool->config.library, query, browse->title, sizeof browse->title);
    const char *heading = browse_fixed_title(query);
    browse->model = (ListModel){.context = browse,
                                .count = row_count,
                                .label = row_label,
                                .detail = row_detail,
                                .opens = row_opens,
                                .section = is_lettered(query.kind) ? row_section : NULL};
    list_view_init(&browse->list, &browse->model, pool->config.theme, 0);
    browse->screen = (Screen){
        .calm = true,
        .idle_returns = true,
        .hold_ok = true,
        .title = heading != NULL ? heading : browse->title,
        .context = browse,
        .enter = enter,
        .handle_key = handle_key,
        .update = update,
        .draw = draw,
    };
    return &browse->screen;
}

static ScreenAction open_rated(void *context)
{
    FavoriteRow *row = context;
    return screen_action_push(browse_pool_open(row->pool, 0, browse_rated_query(row->stars)));
}

ScreenAction browse_pool_shuffle(BrowsePool *pool, BrowseQuery source)
{
    BrowsePoolConfig *config = &pool->config;
    Player *player = config->player;
    uint32_t count = browse_count(config->library, source);
    uint32_t seed = hal_clock_microseconds();
    ShuffleMode before = player->shuffle;
    player->shuffle = SHUFFLE_SONGS;
    PlayerListStart start = {.source = source, .position = count != 0 ? seed % count : 0, .seed = seed};
    if (count == 0 || !player_play_from(player, start)) {
        player->shuffle = before;
        if (count == 0 && config->toast != NULL) {
            toast_show(config->toast,
                       source.kind == BROWSE_RATED_TRACKS ? NO_RATED_MESSAGE : "No music found on the card",
                       hal_clock_milliseconds());
        }
        return screen_action_none();
    }
    return screen_action_push(config->now_playing);
}

static ScreenAction shuffle_rated(void *context)
{
    FavoriteRow *row = context;
    return browse_pool_shuffle(row->pool, browse_rated_query(0));
}

static const char *rated_count(const void *context)
{
    const FavoriteRow *shown = context;
    FavoriteRow *row = &shown->pool->favorite_rows[shown - shown->pool->favorite_rows];
    StringBuilder builder = string_builder_make(row->count, sizeof row->count);
    string_builder_append_unsigned(
        &builder, browse_count(row->pool->config.library, browse_rated_query(row->stars)));
    return row->count;
}

Screen *browse_pool_open_favorites(BrowsePool *pool)
{
    (void)browse_count(pool->config.library, browse_rated_query(0));
    for (int index = 0; index < FAVORITE_ROWS; index++) {
        FavoriteRow *row = &pool->favorite_rows[index];
        *row = (FavoriteRow){.pool = pool,
                             .stars = (uint8_t)(index == 0 ? 0 : FAVORITE_ROWS - index)};
        pool->favorite_items[index] = (MenuItem){
            .label = index == 0 ? "Shuffle" : browse_fixed_title(browse_rated_query(row->stars)),
            .select = index == 0 ? shuffle_rated : open_rated,
            .context = row,
            .value = rated_count,
            .opens = index != 0};
    }
    MenuConfig config = {.title = FAVORITES_TITLE,
                         .items = pool->favorite_items,
                         .item_count = FAVORITE_ROWS,
                         .theme = pool->config.theme};
    return menu_screen_init(&pool->favorites, config);
}

static BrowseQuery shelf_query(const BrowsePool *pool, SpokenKind shelf, bool *found)
{
    uint16_t folder = 0;
    BrowseQuery query = browse_root_query(BROWSE_FOLDER);
    *found = spoken_shelf_folder(pool->config.library, shelf, &folder);
    if (*found) {
        BrowseItem item = {.kind = BROWSE_ITEM_FOLDER, .index = folder};
        browse_child(query, item, &query);
    }
    return query;
}

Screen *browse_pool_open_shelf(BrowsePool *pool, int level, SpokenKind shelf)
{
    bool found = false;
    Screen *screen = browse_pool_open(pool, level, shelf_query(pool, shelf, &found));
    if (screen == NULL) {
        return NULL;
    }
    BrowseScreen *browse = &pool->screens[level];
    StringBuilder title = string_builder_make(browse->title, sizeof browse->title);
    browse->screen.title = shelf == SPOKEN_PODCAST ? PODCASTS_TITLE : AUDIOBOOKS_TITLE;
    string_builder_append(&title, browse->screen.title);
    browse->shelf = shelf;
    browse->shelf_root = true;
    browse->count = found ? browse->count : 0;
    return screen;
}

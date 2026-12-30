#include <stdio.h>
#include <string.h>
#include <time.h>

#include "big_library.h"
#include "browse_screen.h"
#include "check.h"
#include "default_theme.h"
#include "fake_hal.h"
#include "gfx/text.h"
#include "player.h"
#include "ratings_store.h"
#include "ui/label.h"

enum {
    SHUFFLE_ROW = 0,
    FIVE_STARS_ROW = 1,
    ONE_STAR_ROW = 5,
    BIG_TRACKS = 3000,
    BIG_RATED = 1000,
    MOST_READS_PER_TRACK = 4,
    TABLE_CAPACITY = 64 * 1024
};

static BigLibrary big;
static BrowsePool pool;
static Player player;
static Screen now_playing = {.title = "Now Playing"};
static uint32_t library_reads;
static ByteSource counted;

static Library *open_library(uint32_t tracks, uint32_t tracks_per_album)
{
    fake_hal_reset();
    fake_hal_add_file(RATINGS_STORE_PATH, NULL, RATINGS_FILE_BYTES);
    big_library_close(&big);
    Library *library = big_library_open(&big, tracks, tracks_per_album);
    player_init(&player, library);
    browse_pool_init(&pool, (BrowsePoolConfig){.library = library,
                                               .theme = &DEFAULT_THEME,
                                               .player = &player,
                                               .now_playing = &now_playing});
    return library;
}

static void rate(const Library *library, uint16_t track, uint8_t stars)
{
    CHECK(ratings_store_set(ratings_track_key(library, track), stars));
}

static const Library *rated_library(void)
{
    const Library *library = open_library(40, 4);
    rate(library, 3, 5);
    rate(library, 12, 5);
    rate(library, 7, 5);
    rate(library, 1, 4);
    rate(library, 39, 3);
    rate(library, 0, 2);
    rate(library, 20, 1);
    return library;
}

static MenuScreen *favorites(void)
{
    Screen *screen = browse_pool_open_favorites(&pool);
    screen->enter(screen->context, 0);
    return &pool.favorites;
}

static const char *row_label(const MenuScreen *menu, int index)
{
    return menu->model.label(menu->model.context, index);
}

static const char *row_value(const MenuScreen *menu, int index)
{
    return menu->model.detail(menu->model.context, index);
}

static BrowseScreen *open_row(int index)
{
    MenuItem item = pool.favorite_items[index];
    ScreenAction action = item.select(item.context);
    CHECK(action.target != NULL);
    action.target->enter(action.target->context, 0);
    return action.target->context;
}

static uint16_t track_at(const BrowseScreen *browse, uint32_t position)
{
    BrowseItem item = {0};
    CHECK(browse_item(pool.config.library, browse->query, position, &item));
    CHECK_EQUAL(BROWSE_ITEM_TRACK, item.kind);
    return item.index;
}

static ScreenAction play_row(BrowseScreen *browse, int index)
{
    list_view_select(&browse->list, index, 0);
    return browse->screen.handle_key(browse, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 0);
}

static bool queue_holds(uint16_t track)
{
    for (uint16_t position = 0; position < player.queue.count; position++) {
        uint16_t queued = 0;
        PlayQueueCursor cursor = {position, 0};
        if (play_queue_track_at(&player.queue, cursor, &queued) && queued == track) {
            return true;
        }
    }
    return false;
}

static void the_menu_has_shuffle_then_five_to_one_stars_with_counts(void)
{
    rated_library();
    MenuScreen *menu = favorites();
    CHECK_EQUAL(6, menu->model.count(menu->model.context));
    CHECK(strcmp("Shuffle", row_label(menu, SHUFFLE_ROW)) == 0);
    CHECK(strcmp(BROWSE_STARS, row_label(menu, FIVE_STARS_ROW)) == 0);
    CHECK(strcmp("\xE2\x98\x85", row_label(menu, ONE_STAR_ROW)) == 0);
    static const char *const COUNTS[] = {"7", "3", "1", "1", "1", "1"};
    for (int row = 0; row < 6; row++) {
        CHECK(strcmp(COUNTS[row], row_value(menu, row)) == 0);
    }
    CHECK(!menu->model.opens(menu->model.context, SHUFFLE_ROW));
    CHECK(menu->model.opens(menu->model.context, FIVE_STARS_ROW));
}

static void a_star_list_shows_its_songs_in_library_order(void)
{
    rated_library();
    favorites();
    BrowseScreen *five = open_row(FIVE_STARS_ROW);
    CHECK(strcmp(BROWSE_STARS, five->screen.title) == 0);
    CHECK_EQUAL(3, five->count);
    CHECK_EQUAL(3, track_at(five, 0));
    CHECK_EQUAL(7, track_at(five, 1));
    CHECK_EQUAL(12, track_at(five, 2));
    CHECK(five->model.section == NULL);
    five->screen.update(five, 0);
    CHECK(strcmp("Song 00003 - Artist 00000", five->model.label(five, 0)) == 0);
    BrowseScreen *one = open_row(ONE_STAR_ROW);
    CHECK_EQUAL(1, one->count);
    CHECK_EQUAL(20, track_at(one, 0));
}

static void ok_on_a_song_plays_the_list_as_the_queue(void)
{
    rated_library();
    favorites();
    BrowseScreen *five = open_row(FIVE_STARS_ROW);
    ScreenAction action = play_row(five, 1);
    CHECK(action.target == &now_playing);
    CHECK_EQUAL(7, player_status(&player).track);
    CHECK_EQUAL(BROWSE_RATED_TRACKS, player.queue.plan.source.kind);
    CHECK_EQUAL(3, player.queue.count);
    CHECK_EQUAL(2, player_status(&player).place.number);
    CHECK_EQUAL(3, player_status(&player).place.total);
    player_skip(&player, 1);
    CHECK_EQUAL(12, player_status(&player).track);
    player_skip(&player, -1);
    player_skip(&player, -1);
    CHECK_EQUAL(3, player_status(&player).track);
}

static void play_next_from_a_star_list_plays_once_and_survives_a_restart(void)
{
    const Library *library = rated_library();
    fake_hal_add_file(PLAYER_UP_NEXT_PATH, NULL, 4096);
    favorites();
    BrowseScreen *five = open_row(FIVE_STARS_ROW);
    CHECK(play_row(five, 0).target == &now_playing);
    CHECK_EQUAL(3, player_status(&player).track);
    BrowseScreen *one = open_row(ONE_STAR_ROW);
    list_view_select(&one->list, 0, 0);
    ScreenAction actions = one->screen.handle_key(one, (KeyEvent){KEY_PLAY, KEY_GESTURE_LONG_PRESS}, 0);
    CHECK_EQUAL(SCREEN_ACTION_PUSH, actions.type);
    CHECK_EQUAL(SCREEN_ACTION_POP, pool.song_actions.items[0].select(pool.song_actions.items[0].context).type);
    CHECK_EQUAL(1, player.up_next.count);
    CHECK(player_save(&player));
    Player again;
    player_init(&again, library);
    CHECK(player_restore(&again));
    CHECK_EQUAL(1, again.up_next.count);
    CHECK_EQUAL(20, again.up_next.tracks[0]);
    player_skip(&player, 1);
    CHECK_EQUAL(20, player_status(&player).track);
    player_skip(&player, 1);
    CHECK_EQUAL(7, player_status(&player).track);
    CHECK_EQUAL(BROWSE_RATED_TRACKS, player.queue.plan.source.kind);
}

static void holding_ok_on_a_song_with_nothing_loaded_plays_the_list_and_resumes(void)
{
    const Library *library = rated_library();
    fake_hal_add_file(PLAYER_UP_NEXT_PATH, NULL, 4096);
    CHECK(!player_status(&player).has_track);
    favorites();
    BrowseScreen *five = open_row(FIVE_STARS_ROW);
    list_view_select(&five->list, 1, 0);
    ScreenAction action = five->screen.handle_key(five, (KeyEvent){KEY_PLAY, KEY_GESTURE_LONG_PRESS}, 0);
    CHECK(action.target == &now_playing);
    CHECK_EQUAL(7, player_status(&player).track);
    CHECK_EQUAL(0, player.up_next.count);
    CHECK(player_save(&player));
    Player again;
    player_init(&again, library);
    CHECK(player_restore(&again));
    CHECK_EQUAL(7, player_status(&again).track);
}

static void the_shuffle_setting_shuffles_a_star_list_by_song(void)
{
    static const ShuffleMode MODES[] = {SHUFFLE_SONGS, SHUFFLE_ALBUMS};
    for (size_t mode = 0; mode < sizeof MODES / sizeof MODES[0]; mode++) {
        rated_library();
        player_set_shuffle(&player, MODES[mode], 7);
        favorites();
        BrowseScreen *five = open_row(FIVE_STARS_ROW);
        CHECK(play_row(five, 2).target == &now_playing);
        CHECK_EQUAL(12, player_status(&player).track);
        CHECK_EQUAL(3, player.queue.count);
        CHECK(queue_holds(3) && queue_holds(7) && queue_holds(12));
    }
}

static void shuffle_plays_every_rated_song_and_opens_now_playing(void)
{
    rated_library();
    favorites();
    MenuItem shuffle = pool.favorite_items[SHUFFLE_ROW];
    CHECK(shuffle.select(shuffle.context).target == &now_playing);
    CHECK_EQUAL(SHUFFLE_SONGS, player_status(&player).shuffle);
    CHECK_EQUAL(PLAYER_PLAYING, player_status(&player).state);
    CHECK_EQUAL(7, player.queue.count);
    static const uint16_t RATED[] = {0, 1, 3, 7, 12, 20, 39};
    for (size_t index = 0; index < sizeof RATED / sizeof RATED[0]; index++) {
        CHECK(queue_holds(RATED[index]));
    }
    CHECK(!queue_holds(2));
}

static void a_new_rating_shows_on_the_next_visit(void)
{
    const Library *library = rated_library();
    MenuScreen *menu = favorites();
    BrowseScreen *five = open_row(FIVE_STARS_ROW);
    rate(library, 5, 5);
    ratings_index_note(library, 5, 5);
    CHECK(strcmp("4", row_value(menu, FIVE_STARS_ROW)) == 0);
    CHECK(strcmp("8", row_value(menu, SHUFFLE_ROW)) == 0);
    five->screen.enter(five, 0);
    CHECK_EQUAL(4, five->count);
    CHECK_EQUAL(5, track_at(five, 1));
    rate(library, 7, 2);
    ratings_index_note(library, 7, 2);
    rate(library, 3, 0);
    ratings_index_note(library, 3, 0);
    five->screen.enter(five, 0);
    CHECK_EQUAL(2, five->count);
    CHECK_EQUAL(5, track_at(five, 0));
    CHECK_EQUAL(12, track_at(five, 1));
    CHECK(strcmp("2", row_value(menu, 4)) == 0);
    CHECK(strcmp("7", row_value(menu, SHUFFLE_ROW)) == 0);
}

static void a_rating_change_keeps_the_playing_star_list_in_step(void)
{
    const Library *library = rated_library();
    favorites();
    BrowseScreen *five = open_row(FIVE_STARS_ROW);
    CHECK(play_row(five, 0).target == &now_playing);
    rate(library, 7, 4);
    ratings_index_note(library, 7, 4);
    player_set_shuffle(&player, player.shuffle, player.queue.plan.seed);
    CHECK_EQUAL(3, player_status(&player).track);
    CHECK_EQUAL(2, player.queue.count);
    player_skip(&player, 1);
    CHECK_EQUAL(12, player_status(&player).track);
}

static void a_star_list_queue_comes_back_after_a_restart(void)
{
    const Library *library = rated_library();
    favorites();
    CHECK(play_row(open_row(FIVE_STARS_ROW), 1).target == &now_playing);
    CHECK(player_save(&player));
    player_init(&player, library);
    CHECK(player_restore(&player));
    CHECK_EQUAL(7, player_status(&player).track);
    CHECK_EQUAL(BROWSE_RATED_TRACKS, player.queue.plan.source.kind);
    CHECK_EQUAL(3, player.queue.count);
}

static void empty_rows_show_zero_and_say_how_to_rate(void)
{
    open_library(20, 4);
    MenuScreen *menu = favorites();
    for (int row = 0; row < 6; row++) {
        CHECK(strcmp("0", row_value(menu, row)) == 0);
    }
    MenuItem shuffle = pool.favorite_items[SHUFFLE_ROW];
    CHECK(shuffle.select(shuffle.context).target == NULL);
    CHECK(!player_status(&player).has_track);
    BrowseScreen *three = open_row(3);
    CHECK_EQUAL(0, three->count);
    CHECK(play_row(three, 0).target == NULL);
    static Color pixels[240 * 320];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    canvas_clear(&canvas, COLOR_RGB(0, 0, 0));
    three->screen.draw(three, &canvas);
    int text = 0;
    for (int y = 40; y < 320; y++) {
        for (int x = 0; x < 240; x++) {
            text += canvas_pixel_at(&canvas, x, y) != DEFAULT_THEME.colors.background ? 1 : 0;
        }
    }
    CHECK(text > 100);
}

static bool counting_read(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    const ByteSource *source = context;
    library_reads++;
    return source->read(source->context, offset, buffer, length);
}

static void three_thousand_songs_are_indexed_once_with_two_reads_each(void)
{
    Library *library = open_library(BIG_TRACKS, 12);
    for (uint16_t track = 0; track < BIG_RATED; track++) {
        rate(library, (uint16_t)(track * 3), (uint8_t)(track % 5 + 1));
    }
    counted = library->source;
    library->source = (ByteSource){counting_read, &counted};
    library_reads = 0;
    int serviced = fake_hal_audio_service_count();
    clock_t started = clock();
    MenuScreen *menu = favorites();
    CHECK(strcmp("1000", row_value(menu, SHUFFLE_ROW)) == 0);
    double seconds = (double)(clock() - started) / CLOCKS_PER_SEC;
    printf("indexed %u songs (%u rated) in %.1f ms, %u library reads\n", BIG_TRACKS, BIG_RATED,
           seconds * 1000.0, library_reads);
    CHECK(seconds < 0.5);
    CHECK(library_reads <= BIG_TRACKS * MOST_READS_PER_TRACK);
    CHECK(fake_hal_audio_service_count() - serviced >= BIG_TRACKS / 32);
    library_reads = 0;
    for (int row = 0; row < 6; row++) {
        CHECK(strcmp(row == 0 ? "1000" : "200", row_value(menu, row)) == 0);
    }
    CHECK_EQUAL(12, track_at(open_row(FIVE_STARS_ROW), 0));
    CHECK_EQUAL(27, track_at(open_row(FIVE_STARS_ROW), 1));
    library_reads = 0;
    CHECK_EQUAL(200, browse_count(library, browse_rated_query(5)));
    CHECK_EQUAL(0, library_reads);
    library->source = counted;
}

static const char *italian(const char *english)
{
    static char table[TABLE_CAPACITY];
    static char texts[4][256];
    static int next;
    char *found = texts[next++ % 4];
    FILE *file = fopen(ECHO_LANG_TABLE, "rb");
    CHECK(file != NULL);
    size_t size = file != NULL ? fread(table, 1, sizeof table - 1, file) : 0;
    if (file != NULL) {
        fclose(file);
    }
    table[size] = '\0';
    size_t length = strlen(english);
    for (char *line = table; *line != '\0';) {
        char *end = strchr(line, '\n');
        size_t line_length = end != NULL ? (size_t)(end - line) : strlen(line);
        if (line_length > length && strncmp(line, english, length) == 0 && line[length] == '\t') {
            size_t kept = 0;
            for (const char *from = line + length + 1; from < line + line_length; from++) {
                bool escaped = from[0] == '\\' && from[1] == 'n';
                found[kept++] = escaped ? '\n' : *from;
                from += escaped ? 1 : 0;
            }
            found[kept] = '\0';
            return found;
        }
        line = end != NULL ? end + 1 : line + line_length;
    }
    CHECK(false);
    return english;
}

static void the_texts_fit_240_pixels_in_english_and_italian(void)
{
    const Theme *theme = &DEFAULT_THEME;
    const ThemeMetrics *metrics = &theme->metrics;
    int title_room = metrics->screen_width - metrics->padding - metrics->header_inset;
    int row_room = metrics->screen_width - 2 * metrics->padding - metrics->detail_gap -
                   text_width(theme->fonts.body, "1024") - 12;
    int two_lines = 2 * font_line_height(theme->fonts.body);
    for (int language = 0; language < 2; language++) {
        const char *title = language == 0 ? "Favorites" : italian("Favorites");
        const char *shuffle = language == 0 ? "Shuffle" : italian("Shuffle");
        const char *hint = "Rate songs in Now Playing";
        hint = language == 0 ? hint : italian(hint);
        CHECK(text_width(theme->fonts.title, title) <= title_room);
        CHECK(text_width(theme->fonts.body, shuffle) <= row_room);
        CHECK(label_wrapped_height(theme->fonts.body, hint, metrics->screen_width) <= two_lines);
    }
    CHECK(strcmp("Preferiti", italian("Favorites")) == 0);
    CHECK(strcmp("Casuale", italian("Shuffle")) == 0);
    CHECK(text_width(theme->fonts.body, BROWSE_STARS) <= row_room);
    CHECK(text_width(theme->fonts.title, BROWSE_STARS) <= title_room);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(the_menu_has_shuffle_then_five_to_one_stars_with_counts),
        TEST_CASE(a_star_list_shows_its_songs_in_library_order),
        TEST_CASE(holding_ok_on_a_song_with_nothing_loaded_plays_the_list_and_resumes),
        TEST_CASE(ok_on_a_song_plays_the_list_as_the_queue),
        TEST_CASE(play_next_from_a_star_list_plays_once_and_survives_a_restart),
        TEST_CASE(the_shuffle_setting_shuffles_a_star_list_by_song),
        TEST_CASE(shuffle_plays_every_rated_song_and_opens_now_playing),
        TEST_CASE(a_new_rating_shows_on_the_next_visit),
        TEST_CASE(a_rating_change_keeps_the_playing_star_list_in_step),
        TEST_CASE(a_star_list_queue_comes_back_after_a_restart),
        TEST_CASE(empty_rows_show_zero_and_say_how_to_rate),
        TEST_CASE(three_thousand_songs_are_indexed_once_with_two_reads_each),
        TEST_CASE(the_texts_fit_240_pixels_in_english_and_italian),
    };
    int result = test_run_all(cases, TEST_CASE_COUNT(cases));
    big_library_close(&big);
    return result;
}

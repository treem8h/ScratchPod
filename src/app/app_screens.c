#include "app_screens.h"

#include <stdbool.h>
#include <stddef.h>

#include "bluetooth_manager.h"
#include "diagnostics_values.h"
#include "games_menu.h"
#include "hal/audio.h"
#include "hal/clock.h"
#include "hal/power.h"
#include "hal/system.h"

typedef enum MusicSource {
    MUSIC_COVER_FLOW,
    MUSIC_LIBRARY,
    MUSIC_FAVORITES
} MusicSource;

typedef struct MusicEntry {
    const char *label;
    MusicSource source;
    BrowseKind kind;
} MusicEntry;

enum {
    MUSIC_COVER_FLOW_ENTRY = 0,
    MUSIC_ARTISTS_ENTRY = 1,
    MUSIC_ALBUMS_ENTRY = 3,
    MUSIC_PLAYLISTS_ENTRY = 7,
    MUSIC_FAVORITES_ENTRY = 8
};

static const MusicEntry MUSIC_ENTRIES[MUSIC_ITEM_COUNT] = {
    {"Cover Flow", MUSIC_COVER_FLOW, BROWSE_ALBUMS},
    {"Artists", MUSIC_LIBRARY, BROWSE_ARTISTS},
    {"Album Artists", MUSIC_LIBRARY, BROWSE_ALBUM_ARTISTS},
    {"Albums", MUSIC_LIBRARY, BROWSE_ALBUMS},
    {"Genres", MUSIC_LIBRARY, BROWSE_GENRES},
    {"Folders", MUSIC_LIBRARY, BROWSE_FOLDER},
    {"All Songs", MUSIC_LIBRARY, BROWSE_ALL_SONGS},
    {"Playlists", MUSIC_LIBRARY, BROWSE_PLAYLISTS},
    {"Favorites", MUSIC_FAVORITES, BROWSE_ALBUMS},
};

static bool player_has_track(const void *context)
{
    return player_status(context).has_track;
}

MenuItem app_screens_open_item(const char *label, Screen *target)
{
    return (MenuItem){.label = label,
                      .select = menu_open_screen,
                      .context = target,
                      .value = NULL,
                      .opens = true};
}

Screen *app_screens_build_menu(MenuScreen *menu, const char *title, const MenuItem *items,
                               int count, const Theme *theme)
{
    return menu_screen_init(
        menu, (MenuConfig){.title = title, .items = items, .item_count = count, .theme = theme});
}

static Screen *browse_screen_for(BrowseEntry *entry)
{
    if (!entry->store->available) {
        return entry->shelf != SPOKEN_NONE && entry->empty != NULL ? entry->empty : entry->unavailable;
    }
    uint16_t folder = 0;
    if (entry->shelf != SPOKEN_NONE && entry->empty != NULL &&
        !spoken_shelf_folder(&entry->store->library, entry->shelf, &folder)) {
        return entry->empty;
    }
    if (entry->fixed != NULL) {
        return entry->fixed;
    }
    if (entry->favorites) {
        return browse_pool_open_favorites(entry->pool);
    }
    if (entry->shelf != SPOKEN_NONE) {
        return browse_pool_open_shelf(entry->pool, 0, entry->shelf);
    }
    return browse_pool_open(entry->pool, 0, entry->query);
}

static ScreenAction open_browse(void *context)
{
    return screen_action_push(browse_screen_for(context));
}

static MenuItem music_item(AppScreens *screens, const LibraryStore *store, int index)
{
    const MusicEntry *entry = &MUSIC_ENTRIES[index];
    screens->browse_entries[index] = (BrowseEntry){
        .pool = &screens->browse,
        .store = store,
        .unavailable = &screens->no_library.screen,
        .query = browse_root_query(entry->kind),
        .favorites = entry->source == MUSIC_FAVORITES,
        .fixed = entry->source == MUSIC_COVER_FLOW ? &screens->cover_flow.screen : NULL,
        .shelf = SPOKEN_NONE,
        .present = true,
    };
    return (MenuItem){.label = entry->label,
                      .select = open_browse,
                      .context = &screens->browse_entries[index],
                      .value = NULL,
                      .opens = true};
}

static ScreenAction shuffle_songs(void *context)
{
    BrowseEntry *entry = context;
    if (!entry->store->available) {
        return screen_action_push(entry->unavailable);
    }
    return browse_pool_shuffle(entry->pool, browse_root_query(BROWSE_ALL_SONGS));
}

static bool queue_has_songs(const void *context)
{
    const Player *player = context;
    return player->up_next.count > 0;
}

static void build_music(AppScreens *screens, AppScreensContext context)
{
    BrowsePoolConfig browse = {
        .library = &context.store->library,
        .theme = context.theme,
        .player = context.player,
        .now_playing = &screens->now_playing.screen,
        .toast = context.toast,
        .spoken = context.spoken,
    };
    browse_pool_init(&screens->browse, browse);
    CoverFlowConfig cover_flow = {
        .library = &context.store->library,
        .theme = context.theme,
        .covers = context.covers,
        .browse = &screens->browse,
        .player = context.player,
    };
    cover_flow_screen_init(&screens->cover_flow, cover_flow);
    for (int index = 0; index < MUSIC_ITEM_COUNT; index++) {
        screens->music_items[index] = music_item(screens, context.store, index);
    }
    screens->music_items[MUSIC_ITEM_COUNT] = (MenuItem){
        .label = "Search",
        .select = search_screen_open,
        .context = search_screen_init((SearchConfig){.library = &context.store->library,
                                                     .browse = &screens->browse,
                                                     .player = context.player,
                                                     .now_playing = &screens->now_playing.screen,
                                                     .theme = context.theme}),
        .opens = true};
    screens->shuffle_entry = (BrowseEntry){
        .pool = &screens->browse, .store = context.store, .unavailable = &screens->no_library.screen};
    screens->music_items[MUSIC_ITEM_COUNT + 1] = (MenuItem){
        .label = "Shuffle Songs", .select = shuffle_songs, .context = &screens->shuffle_entry};
    screens->music_items[MUSIC_ITEM_COUNT + 2] = app_screens_open_item("Up Next", &screens->up_next.screen);
    screens->music_items[MUSIC_ITEM_COUNT + 2].shown = queue_has_songs;
    screens->music_items[MUSIC_ITEM_COUNT + 2].shown_context = context.player;
    app_screens_build_menu(&screens->music, "Music", screens->music_items, MUSIC_ITEM_COUNT + 3,
                           context.theme);
}

static void build_settings(AppScreens *screens, AppScreensContext context)
{
    SettingsContext settings = {
        .store = context.settings,
        .player = context.player,
        .power = context.power,
        .toast = context.toast,
        .rescan_requested = context.rescan_requested,
        .sleep_option = 0,
    };
    settings_screens_init(&screens->settings, settings, context.theme);
}

static MenuItem shelf_item(AppScreens *screens, AppScreensContext context, SpokenKind shelf)
{
    bool podcasts = shelf == SPOKEN_PODCAST;
    MessageScreen *empty = &screens->empty_shelves[podcasts ? 1 : 0];
    message_screen_init(empty, (MessageConfig){
                                   .title = podcasts ? "Podcasts" : "Audiobooks",
                                   .message = podcasts ? "No podcasts\n\nCopy shows to /Podcasts"
                                                       : "No audiobooks\n\nCopy books to /Audiobooks on the card",
                                   .theme = context.theme,
                                   .centered = true});
    BrowseEntry *entry = &screens->shelf_entries[podcasts ? 1 : 0];
    *entry = (BrowseEntry){
        .pool = &screens->browse,
        .store = context.store,
        .unavailable = &screens->no_library.screen,
        .empty = &empty->screen,
        .shelf = shelf,
        .present = true,
    };
    return (MenuItem){.label = podcasts ? "Podcasts" : "Audiobooks",
                      .select = open_browse,
                      .context = entry,
                      .opens = true};
}

#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
static bool headphones_shown(const void *context)
{
    (void)context;
    return bluetooth_manager_preferred() >= 0 && hal_audio_jack() == HAL_AUDIO_JACK_NONE;
}

static const char *headphones_value(const void *context)
{
    (void)context;
    if (!bluetooth_manager_enabled()) {
        return "Off";
    }
    uint32_t now_ms = hal_clock_milliseconds();
    const char *last = NULL;
    for (uint8_t position = 0; bluetooth_manager_recent(position) >= 0; position++) {
        uint8_t index = (uint8_t)bluetooth_manager_recent(position);
        const char *name = bluetooth_manager_device(index)->name;
        switch (bluetooth_manager_quick(index, now_ms)) {
        case BLUETOOTH_QUICK_CONNECTED:
            return name;
        case BLUETOOTH_QUICK_TRYING:
            return "Connecting";
        case BLUETOOTH_QUICK_RESTARTING:
            return "Restarting";
        case BLUETOOTH_QUICK_FAILED:
            return "Failed";
        case BLUETOOTH_QUICK_HIDDEN:
        case BLUETOOTH_QUICK_OFFER:
            break;
        }
        if (last == NULL) {
            last = name;
        }
    }
    return last;
}

ScreenAction app_screens_open_module(ScratchEntry *entry, const HalScratchModule *module,
                                HalScratchProblem problem, const char *const *texts)
{
    entry->module = module;
    if (module == NULL) {
        const char *text = problem == HAL_SCRATCH_DAMAGED       ? texts[0]
                           : problem == HAL_SCRATCH_OTHER_BUILD ? texts[1]
                                                                : texts[2];
        toast_show(entry->toast, text, hal_clock_milliseconds());
        return screen_action_none();
    }
    entry->screen = module->open(entry->theme, entry->settings);
    return screen_action_push(entry->screen);
}

ScreenAction app_screens_open_scratch(void *context)
{
    static const char *const TEXTS[3] = {"Copy Neo support files to the SD card",
                                         "Copy Neo support files to the SD card",
                                         "Copy Neo support files to the SD card"};
    HalScratchProblem problem = HAL_SCRATCH_READY;
    const HalScratchModule *module = hal_scratch_module(&problem);
    return app_screens_open_module(context, module, problem, TEXTS);
}

static ScreenAction open_games(void *context)
{
    AppScreens *screens = context;
    int count = games_menu_scan(&screens->scratch, app_screens_open_item("Music Quiz", &screens->quiz.screen));
    return screen_action_push(app_screens_build_menu(&screens->games, "Games", games_menu_items(), count,
                                                     screens->scratch.theme));
}
#endif

#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
static Screen *build_extras(AppScreens *screens, AppScreensContext context)
{
    const Theme *theme = context.theme;
    MenuItem *items = screens->extras_items;
    quiz_screen_init(&screens->quiz, &context.store->library, context.player, theme);
    items[0] = (MenuItem){.label = "Games", .select = open_games, .context = screens, .opens = true};
    items[1] = screens->settings.power_items[0];
    items[2] = app_screens_open_item("Stopwatch", stopwatch_screen_init(&screens->stopwatch, theme));
    return app_screens_build_menu(&screens->extras, "Extras", items, EXTRAS_ITEM_COUNT, theme);
}
#endif

static void build_home(AppScreens *screens, AppScreensContext context)
{
    const Theme *theme = context.theme;
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    screens->home_items[0] = app_screens_open_item("Now Playing", &screens->now_playing.screen);
    screens->home_items[0].shown = player_has_track;
    screens->home_items[0].shown_context = context.player;
    screens->home_items[1] = app_screens_open_item("Music", &screens->music.screen);
    screens->home_items[2] = shelf_item(screens, context, SPOKEN_AUDIOBOOK);
    screens->home_items[3] = shelf_item(screens, context, SPOKEN_PODCAST);
    screens->home_items[4] = app_screens_open_item("Extras", build_extras(screens, context));
    screens->home_items[5] = app_screens_open_item("Settings", &screens->settings.menu.screen);
    screens->scratch = (ScratchEntry){
        .theme = theme, .settings = context.settings, .toast = context.toast};
    screens->home_items[6] = (MenuItem){
        .label = "Scratch", .select = app_screens_open_scratch, .context = &screens->scratch, .opens = true};
#ifdef ECHO_JACK_DIAGNOSTICS
    screens->home_items[7] = app_screens_open_item("Diagnostics", &screens->diagnostics.screen);
#endif
    screens->home_items[HOME_ITEM_COUNT - 1] =
        (MenuItem){.label = "Headphones",
                   .select = bluetooth_screen_open_headphones,
                   .context = &screens->settings.bluetooth,
                   .value = headphones_value,
                   .opens = true,
                   .shown = headphones_shown};
#else
    screens->home_items[0] = app_screens_open_item("Music", &screens->music.screen);
    screens->home_items[1] = shelf_item(screens, context, SPOKEN_AUDIOBOOK);
    screens->home_items[2] = shelf_item(screens, context, SPOKEN_PODCAST);
    screens->home_items[3] = app_screens_open_item("Settings", &screens->settings.menu.screen);
    screens->home_items[4] = app_screens_open_item("Diagnostics", &screens->diagnostics.screen);
    screens->home_items[5] = app_screens_open_item("Now Playing", &screens->now_playing.screen);
    screens->home_items[5].shown = player_has_track;
    screens->home_items[5].shown_context = context.player;
#endif
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    const char *title = "";
#else
    const char *title = "EchoPod";
#endif
    MenuConfig home = {.title = title,
                       .items = screens->home_items,
                       .item_count = HOME_ITEM_COUNT,
                       .theme = theme,
                       .value_max_width = -1};
    menu_screen_init(&screens->home, home);
}

Screen *app_screens_init(AppScreens *screens, AppScreensContext context)
{
    const Theme *theme = context.theme;
    MessageConfig no_library = {
        .title = "No library",
        .message = "Insert an SD card with music.\nThe library is built at start-up.",
        .theme = theme,
        .centered = true};
    UpNextConfig up_next = {
        .library = &context.store->library, .theme = theme, .player = context.player};
    NowPlayingConfig now_playing = {.toast = context.toast,
                                    .player = context.player,
                                    .library = &context.store->library,
                                    .theme = theme,
                                    .covers = context.covers,
                                    .up_next = up_next_screen_init(&screens->up_next, up_next),
                                    .lyrics = lyrics_screen_init(&screens->lyrics, context.player,
                                                                 context.covers, theme)};
    message_screen_init(&screens->no_library, no_library);
    now_playing_screen_init(&screens->now_playing, now_playing);
    build_music(screens, context);
    build_settings(screens, context);
#if (!defined(ECHO_BOARD_NEO) && !defined(ECHO_NEO_SIM)) || defined(ECHO_JACK_DIAGNOSTICS)
    diagnostics_menu_build(screens, context.options, theme);
#endif
    build_home(screens, context);
    return &screens->home.screen;
}

static int music_path(AppScreens *screens, int entry, Screen **path)
{
    BrowseEntry *browse = &screens->browse_entries[entry];
    if (!browse->store->available) {
        return 0;
    }
    list_view_select(&screens->music.list, entry, 0);
    path[0] = &screens->music.screen;
    path[1] = browse_screen_for(browse);
    return path[1] != NULL ? START_PATH_CAPACITY : 1;
}

int app_screens_start_path(AppScreens *screens, StartScreen start, Screen **path)
{
    switch (start) {
    case START_MAIN_MENU:
        return 0;
    case START_NOW_PLAYING:
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
        list_view_select(&screens->home.list, 0, 0);
#else
        list_view_select(&screens->home.list, 1, 0);
#endif
        path[0] = &screens->now_playing.screen;
        return 1;
    case START_ALBUMS:
        return music_path(screens, MUSIC_ALBUMS_ENTRY, path);
    case START_ARTISTS:
        return music_path(screens, MUSIC_ARTISTS_ENTRY, path);
    case START_FAVORITES:
        return music_path(screens, MUSIC_FAVORITES_ENTRY, path);
    case START_PLAYLISTS:
        return music_path(screens, MUSIC_PLAYLISTS_ENTRY, path);
    case START_COVER_FLOW:
        return music_path(screens, MUSIC_COVER_FLOW_ENTRY, path);
    }
    return 0;
}

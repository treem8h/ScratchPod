#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_screens.h"
#include "core/lang.h"
#include "core/string_builder.h"
#include "default_theme.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "lock_screen.h"
#include "ratings_store.h"
#include "ui/message_screen.h"
#include "ui/status_bar.h"
#include "ui/toast.h"

static Color pixels[240 * 320];
static FixtureLibrary fixture;
static LibraryStore library;
static Player player;
static CoverCache covers;
static AppScreens screens;
static SettingsStore settings;
static SpokenStore spoken;
static PowerPolicy power;
static Toast toast;
static AppOptions options;
static bool rescan;
static Canvas canvas;
static const char *directory;
static const char *suffix;
static uint32_t pack[LANG_PACK_BYTES / 4];

static bool save(const char *name)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s-%s.ppm", directory, name, suffix);
    FILE *out = fopen(path, "wb");
    if (!out) return false;
    fprintf(out, "P6\n240 320\n255\n");
    for (unsigned i = 0; i < 240 * 320; i++) {
        Color c = pixels[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) * 255 / 31),
            (unsigned char)(((c >> 5) & 63) * 255 / 63),
            (unsigned char)((c & 31) * 255 / 31)};
        if (fwrite(rgb, 1, 3, out) != 3) { fclose(out); return false; }
    }
    return fclose(out) == 0;
}

static void status(void)
{
    status_bar_draw(&canvas, &APP_THEME, (StatusBarState){
        .playback = STATUS_PLAYBACK_PLAYING, .battery_known = true, .battery_percent = 83});
}

static bool screen(Screen *target, const char *name)
{
    if (target->enter) target->enter(target->context, 1000);
    if (target->update) target->update(target->context, 1000);
    canvas_clear(&canvas, APP_THEME.colors.background);
    target->draw(target->context, &canvas);
    if (!target->full_screen) status();
    return save(name);
}

static bool hud(Screen *under, const char *text, ToastIcon icon, const char *name)
{
    canvas_clear(&canvas, APP_THEME.colors.background);
    under->draw(under->context, &canvas);
    status();
    toast_show_icon(&toast, text, icon, 1000);
    toast_draw(&toast, &canvas, &APP_THEME);
    return save(name);
}

static bool notice(const char *title, const char *message, MessageIcon icon, const char *name)
{
    static MessageScreen box;
    Screen *shown = message_screen_init(&box, (MessageConfig){
        .title = title, .message = message, .theme = &APP_THEME, .icon = icon});
    canvas_clear(&canvas, APP_THEME.colors.background);
    shown->draw(shown->context, &canvas);
    return save(name);
}

static bool render_all(void)
{
    app_theme_reset();
    Screen *language = settings_screens_open_language(&screens.settings).target;
    bool ok = screen(language, "01-prima-accensione-lingua");
    ok = ok && screen(&screens.home.screen, "02-home");
    ok = ok && screen(&screens.settings.menu.screen, "03-impostazioni");
    ok = ok && screen(&screens.settings.display_menu.screen, "04-impostazioni-schermo");
    ok = ok && screen(&screens.music.screen, "05-musica");
    ok = ok && screen(&screens.extras.screen, "06-extra");
    NowPlayingScreen *playing = &screens.now_playing;
    playing->screen.enter(playing, 1000);
    snprintf(playing->title, sizeof playing->title, "Night Drive");
    snprintf(playing->artist, sizeof playing->artist, "Neon Lines");
    snprintf(playing->album, sizeof playing->album, "Northbound");
    playing->status.duration_ms = 312000;
    playing->status.position_ms = 95100;
    canvas_clear(&canvas, APP_THEME.colors.background);
    playing->screen.draw(playing, &canvas);
    status();
    ok = ok && save("07-in-riproduzione");
    ok = ok && hud(&screens.music.screen, "Bluetooth Connected", TOAST_ICON_BLUETOOTH, "08-hud-bluetooth");
    ok = ok && hud(&screens.settings.menu.screen, "Turning off in 30 min", TOAST_ICON_NONE, "09-hud-timer");
    ok = ok && hud(&screens.music.screen, "Added to Up Next", TOAST_ICON_CHECK, "10-hud-coda");
    WheelLock lock;
    wheel_lock_begin(&lock, 0, 40);
    for (uint32_t i = 0; i < 12; i++)
        wheel_lock_key(&lock, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, i);
    canvas_clear(&canvas, APP_THEME.colors.background);
    wheel_lock_draw(&lock, &canvas, &APP_THEME);
    ok = ok && save("11-blocco");
    ok = ok && notice("Connected", "Eject before disconnecting", MESSAGE_ICON_BUSY, "12-usb-connesso");
    ok = ok && notice("OK to Disconnect", "", MESSAGE_ICON_DONE, "13-usb-scollega");
    static char progress[48];
    StringBuilder builder = string_builder_make(progress, sizeof progress);
    string_builder_append_unsigned(&builder, 152);
    string_builder_append(&builder, " tracks so far");
    ok = ok && notice("Scanning library", progress, MESSAGE_ICON_NONE, "14-scansione");
    ok = ok && screen(&screens.settings.stats.screen, "15-info");
    ok = ok && screen(browse_pool_open_favorites(&screens.browse), "16-preferiti");
    MenuItem five = screens.browse.favorite_items[1];
    ok = ok && screen(five.select(five.context).target, "17-preferiti-5-stelle");
    MenuItem two = screens.browse.favorite_items[4];
    ok = ok && screen(two.select(two.context).target, "18-preferiti-vuoto");
    ok = ok && hud(&screens.browse.favorites.screen, "Rate songs in Now Playing", TOAST_ICON_NONE,
                   "19-preferiti-casuale-senza-voti");
    ok = ok && screen(&screens.music.screen, "20-musica-casuali-e-successivi");
    Screen *songs = browse_pool_open(&screens.browse, 0, browse_root_query(BROWSE_ALL_SONGS));
    songs->enter(songs->context, 1000);
    Screen *actions = songs->handle_key(songs->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_LONG_PRESS}, 1000).target;
    ok = ok && actions != NULL && screen(actions, "21-azioni-brano");
    ok = ok && hud(songs, "Playing next", TOAST_ICON_CHECK, "22-hud-riproduci-dopo");
    ok = ok && screen(&screens.up_next.screen, "23-successivi");
    StopwatchScreen *watch = &screens.stopwatch;
    Screen *stopwatch = &watch->screen;
    *watch = (StopwatchScreen){.screen = watch->screen, .theme = watch->theme};
    stopwatch->handle_key(watch, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 0);
    stopwatch->handle_key(watch, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 0);
    stopwatch->handle_key(watch, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 61300);
    stopwatch->handle_key(watch, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 83700);
    stopwatch->update(watch, 95400);
    canvas_clear(&canvas, APP_THEME.colors.background);
    stopwatch->draw(watch, &canvas);
    status();
    ok = ok && save("24-cronometro-giro");
    stopwatch->handle_key(watch, (KeyEvent){KEY_WHEEL_UP, KEY_GESTURE_PRESS}, 95400);
    stopwatch->handle_key(watch, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 95400);
    stopwatch->update(watch, 99000);
    canvas_clear(&canvas, APP_THEME.colors.background);
    stopwatch->draw(watch, &canvas);
    status();
    ok = ok && save("25-cronometro-pausa");
    playing->controls_active = true;
    playing->controls_active_until_ms = UINT32_MAX;
    playing->selected_button = 4;
    canvas_clear(&canvas, APP_THEME.colors.background);
    playing->screen.draw(playing, &canvas);
    status();
    ok = ok && save("26-comandi-senza-pausa");
    playing->controls_active = false;
    ok = ok && hud(&playing->screen, "Favorites is full (1024 songs)", TOAST_ICON_NONE, "27-hud-preferiti-pieni");
    ok = ok && screen(&screens.no_library.screen, "28-nessuna-libreria");
    ok = ok && screen(&screens.settings.audio_menu.screen, "29-impostazioni-audio");
    ok = ok && screen(&screens.settings.display_menu.screen, "30-schermo-e-comandi");
    MenuItem side = screens.settings.display_items[3];
    ok = ok && screen(side.select(side.context).target, "31-tasti-laterali");
    MenuItem rescan_row = screens.settings.system_items[1];
    ok = ok && screen(rescan_row.select(rescan_row.context).target, "32-aggiorna-libreria-conferma");
    ok = ok && screen(&screens.settings.stats.screen, "33-info");
    ok = ok && screen(&screens.extras.screen, "34-extra");
    return ok;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "Usage: neo_render_lang OUTPUT_DIRECTORY COVER.rgb565 lingua-it.bin\n");
        return 2;
    }
    directory = argv[1];
    fake_hal_reset();
    library.library = *fixture_library_open(&fixture);
    library.available = true;
    player_init(&player, &library.library);
    fake_hal_add_file(RATINGS_STORE_PATH, NULL, RATINGS_FILE_BYTES);
    static const uint8_t STARS[FIXTURE_TRACKS] = {5, 5, 4, 5, 0, 3, 1, 0};
    for (uint16_t track = 0; track < FIXTURE_TRACKS; track++) {
        ratings_store_set(ratings_track_key(&library.library, track), STARS[track]);
    }
    if (!player_play_list(&player, (BrowseQuery){.kind = BROWSE_ALBUM_TRACKS,
        .group = LIBRARY_ARTISTS, .subject = 0, .artist = LIBRARY_NONE}, 0, 7)) return 1;
    fake_hal_add_file(PLAYER_UP_NEXT_PATH, NULL, 4096);
    if (player_play_next(&player, 5) == PLAYER_UP_NEXT_FAILED) return 1;
    if (player_add_to_up_next(&player, 6) == PLAYER_UP_NEXT_FAILED) return 1;
    FILE *art = fopen(argv[2], "rb");
    if (!art) return 1;
    size_t count = fread(covers.full, sizeof(Color), COVER_FULL_PIXELS, art);
    fclose(art);
    if (count != COVER_FULL_PIXELS) return 1;
    FILE *file = fopen(argv[3], "rb");
    if (!file) return 1;
    size_t size = fread(pack, 1, sizeof pack, file);
    fclose(file);
    if (size < LANG_HEADER_BYTES || pack[0] != LANG_MAGIC) return 1;
    covers.library = &library.library;
    covers.full_album = 0;
    covers.full_state = COVER_LOADED;
    settings.settings = settings_defaults();
    settings.settings.language = LANG_ENGLISH;
    app_theme_reset();
    AppScreensContext context = {.theme = &APP_THEME, .store = &library, .player = &player,
        .settings = &settings, .spoken = &spoken, .power = &power,
        .toast = &toast, .options = &options, .covers = &covers, .rescan_requested = &rescan};
    app_screens_init(&screens, context);
    canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    suffix = "en";
    lang_use(NULL, 0, UINTPTR_MAX);
    if (!render_all()) return 1;
    suffix = "it";
    settings.settings.language = LANG_ITALIAN;
    lang_use(pack, 0, UINTPTR_MAX);
    if (!render_all()) return 1;
    puts("Rendered the language previews.");
    return 0;
}

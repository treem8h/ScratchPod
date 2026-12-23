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
static FavoritesStore favorites;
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
    target->enter(target->context, 1000);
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
    ok = ok && hud(&screens.music.screen, "Added to Favorites", TOAST_ICON_CHECK, "10-hud-preferiti");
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
    favorites_store_load(&favorites, &library.library);
    player_init(&player, &library.library);
    if (!player_play_list(&player, (BrowseQuery){.kind = BROWSE_ALBUM_TRACKS,
        .group = LIBRARY_ARTISTS, .subject = 0, .artist = LIBRARY_NONE}, 0, 7)) return 1;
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
        .settings = &settings, .favorites = &favorites, .spoken = &spoken, .power = &power,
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

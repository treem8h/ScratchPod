#include <string.h>
#include <stdio.h>

#include "check.h"
#include "spoken_library.h"
#include "core/hash.h"
#include "default_theme.h"
#include "fake_hal.h"
#include "hal/system.h"
#include "settings_screens.h"
#include "fixture_library.h"

static void put_checksum(uint8_t *bytes, int offset)
{
    uint32_t checksum = hash_update(HASH_START, bytes, (size_t)offset);
    for (int i = 0; i < 4; i++) bytes[offset + i] = (uint8_t)(checksum >> (8 * i));
}

static void custom_eq_and_replay_gain_survive_reload(void)
{
    fake_hal_reset();
    SettingsStore original = {.settings = settings_defaults()};
    const int8_t gains[EQ_BAND_COUNT] = {4, 2, -1, 0, 3};
    memcpy(original.settings.eq_gains, gains, sizeof gains);
    original.settings.eq_preset = EQ_PRESET_CUSTOM;
    original.settings.eq_custom_set = true;
    original.settings.eq_enabled = true;
    original.settings.replay_gain_mode = REPLAY_GAIN_ALBUM;
    CHECK(settings_store_save(&original));
    SettingsStore restored;
    settings_store_load(&restored);
    CHECK(strcmp("Custom", settings_eq_name(&restored.settings)) == 0);
    CHECK(restored.settings.eq_custom_set);
    settings_store_apply_hardware(&restored.settings);
    CHECK(fake_hal_audio_eq_enabled());
    CHECK_EQUAL(REPLAY_GAIN_ALBUM, hal_audio_replay_gain_mode());
    CHECK(memcmp(gains, fake_hal_audio_eq_gains(), sizeof gains) == 0);
}

static void load_version_9(const uint8_t *eq, int user_count, const int8_t *user_gains,
                           Settings *out)
{
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&(Settings){.brightness = 5}, bytes);
    bytes[4] = 9;
    memcpy(bytes + 17, eq, 7);
    bytes[24] = (uint8_t)user_count;
    if (user_count > 0) {
        bytes[28] = 100;
        memcpy(bytes + 29, "Mine", 5);
        memcpy(bytes + 45, user_gains, EQ_BAND_COUNT);
    }
    put_checksum(bytes, SETTINGS_FILE_SIZE - 4);
    CHECK(settings_decode(bytes, sizeof bytes, out));
}

static void old_equalizer_settings_are_migrated(void)
{
    Settings s;
    const int8_t mine[EQ_BAND_COUNT] = {1, 2, 3, 4, 5};
    load_version_9((const uint8_t[]){1, 5, 3, 1, (uint8_t)-1, 2, 2}, 0, NULL, &s);
    CHECK(s.eq_enabled);
    CHECK(strcmp("Rock", settings_eq_name(&s)) == 0);
    CHECK(!s.eq_custom_set);
    load_version_9((const uint8_t[]){0, 14, 1, 0, 2, 3, 1}, 0, NULL, &s);
    CHECK(strcmp("Off", settings_eq_name(&s)) == 0);
    CHECK_EQUAL(22, s.eq_preset);
    load_version_9((const uint8_t[]){1, 255, 6, 5, 4, 3, (uint8_t)-2}, 0, NULL, &s);
    CHECK(strcmp("Custom", settings_eq_name(&s)) == 0);
    CHECK(s.eq_custom_set);
    CHECK_EQUAL(-2, s.eq_gains[4]);
    CHECK_EQUAL(-2, settings_eq_gains(&s)[4]);
    load_version_9((const uint8_t[]){1, 100, 1, 2, 3, 4, 5}, 1, mine, &s);
    CHECK_EQUAL(EQ_PRESET_CUSTOM, s.eq_preset);
    CHECK(memcmp(mine, s.eq_gains, sizeof mine) == 0);
    load_version_9((const uint8_t[]){1, 9, 4, 2, 0, 1, 1}, 1, mine, &s);
    CHECK(strcmp("Hip Hop", settings_eq_name(&s)) == 0);
    CHECK(s.eq_custom_set);
    CHECK(memcmp(mine, s.eq_gains, sizeof mine) == 0);
}

static void legacy_settings_are_migrated(void)
{
    fake_hal_reset();
    Settings old = settings_defaults();
    old.volume = 23;
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&old, bytes);
    bytes[4] = 4;
    put_checksum(bytes, 20);
    fake_hal_add_file(SETTINGS_STORE_PATH, bytes, SETTINGS_LEGACY_FILE_SIZE);
    SettingsStore restored;
    settings_store_load(&restored);
    CHECK_EQUAL(23, restored.settings.volume);
    CHECK(!restored.settings.eq_enabled);
    CHECK_EQUAL(REPLAY_GAIN_OFF, restored.settings.replay_gain_mode);
}

static void invalid_preset_data_is_rejected(void)
{
    Settings settings = settings_defaults();
    uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    bytes[24] = EQ_USER_PRESET_CAPACITY + 1;
    put_checksum(bytes, SETTINGS_FILE_SIZE - 4);
    CHECK(!settings_decode(bytes, sizeof bytes, &settings));
    settings_encode(&settings, bytes);
    bytes[18] = EQ_PRESET_COUNT;
    put_checksum(bytes, SETTINGS_FILE_SIZE - 4);
    CHECK(!settings_decode(bytes, sizeof bytes, &settings));
    settings_encode(&settings, bytes);
    bytes[25] = REPLAY_GAIN_MODE_COUNT;
    put_checksum(bytes, SETTINGS_FILE_SIZE - 4);
    CHECK(!settings_decode(bytes, sizeof bytes, &settings));
    CHECK(!settings_decode(bytes, 0, &settings));
}

static const MenuItem *find_item(const SettingsScreens *screens, const char *label)
{
    const MenuItem *arrays[] = {
        screens->items,
        screens->playback_items,
        screens->audio_items,
        screens->display_items,
        screens->power_items,
        screens->system_items
    };
    const int counts[] = {
        SETTINGS_CATEGORY_COUNT,
        SETTINGS_PLAYBACK_COUNT,
        SETTINGS_AUDIO_COUNT,
        SETTINGS_DISPLAY_COUNT,
        SETTINGS_POWER_COUNT,
        SETTINGS_SYSTEM_COUNT
    };
    for (int a = 0; a < 6; a++) {
        for (int i = 0; i < counts[a]; i++) {
            if (strcmp(arrays[a][i].label, label) == 0) {
                return &arrays[a][i];
            }
        }
    }
    return NULL;
}

static void audio_settings_are_reachable(void)
{
    fake_hal_reset();
    SettingsStore store = {.settings = settings_defaults()};
    SettingsScreens screens;
    (void)settings_screens_init(&screens, (SettingsContext){.store = &store}, &DEFAULT_THEME);
    CHECK_EQUAL(SETTINGS_CATEGORY_COUNT, screens.menu.config.item_count);
    CHECK(find_item(&screens, "Playback") != NULL);
    CHECK(find_item(&screens, "Audio") != NULL);
    CHECK(find_item(&screens, "Display & Controls") != NULL);
    CHECK(find_item(&screens, "Power & Sleep") != NULL);
    CHECK(find_item(&screens, "System") != NULL);
    const MenuItem *bluetooth_off = find_item(&screens, "Bluetooth off");
    CHECK(bluetooth_off != NULL);
    CHECK(strcmp(bluetooth_off->value(bluetooth_off->context), "5 min") == 0);
    CHECK_EQUAL(SCREEN_ACTION_PUSH, bluetooth_off->select(bluetooth_off->context).type);
    const MenuItem *dim = find_item(&screens, "Dim before off");
    CHECK(dim != NULL);
    CHECK(strcmp(dim->value(dim->context), "10 s") == 0);

    const MenuItem *eq = find_item(&screens, "EQ");
    const MenuItem *rg = find_item(&screens, "ReplayGain");
    CHECK(eq != NULL);
    CHECK(rg != NULL);
    CHECK_EQUAL(SCREEN_ACTION_PUSH, eq->select(eq->context).type);
    CHECK_EQUAL(SCREEN_ACTION_PUSH, rg->select(rg->context).type);
}

static void the_ipod_look_is_the_only_theme(void)
{
    fake_hal_reset();
    SettingsStore store = {.settings = settings_defaults()};
    static FixtureLibrary fixture;
    Player player;
    player_init(&player, fixture_library_open(&fixture));
    app_theme_reset();
    SettingsScreens screens;
    settings_screens_init(&screens, (SettingsContext){.store = &store, .player = &player}, &APP_THEME);
    CHECK(find_item(&screens, "Theme") == NULL);
    CHECK(find_item(&screens, "Button colour") == NULL);
    CHECK(find_item(&screens, "Wheel lock") != NULL);
    CHECK_EQUAL(COLOR_RGB(0, 112, 207), APP_THEME.colors.selection_background);
    CHECK_EQUAL(COLOR_RGB(247, 248, 250), APP_THEME.colors.background);
}

static void side_buttons_setting_offers_three_modes_and_saves_hybrid(void)
{
    fake_hal_reset();
    SettingsStore store = {.settings = settings_defaults()};
    static FixtureLibrary fixture;
    Player player;
    player_init(&player, fixture_library_open(&fixture));
    SettingsScreens screens;
    settings_screens_init(&screens, (SettingsContext){.store = &store, .player = &player}, &DEFAULT_THEME);
    const MenuItem *item = find_item(&screens, "Side buttons");
    CHECK(item != NULL);
    if (!item) return;
    Screen *choice = item->select(item->context).target;
    CHECK(choice != NULL);
    if (!choice) return;
    CHECK_EQUAL(3, screens.choice.config.option_count);
    CHECK(strcmp("Volume", screens.choice.config.options[0]) == 0);
    CHECK(strcmp("Tracks", screens.choice.config.options[1]) == 0);
    CHECK(strcmp("Both", screens.choice.config.options[2]) == 0);
    choice->enter(choice->context, 0);
    choice->handle_key(choice->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 10);
    choice->handle_key(choice->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 15);
    choice->handle_key(choice->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 20);
    CHECK_EQUAL(SIDE_BUTTONS_HYBRID, store.settings.side_buttons);
    SettingsStore restored;
    settings_store_load(&restored);
    CHECK_EQUAL(SIDE_BUTTONS_HYBRID, restored.settings.side_buttons);
}

static void render_settings_choice(const char *path, const char *label)
{
    fake_hal_reset();
    SettingsStore store = {.settings = settings_defaults()};
    static FixtureLibrary fixture;
    Player player;
    player_init(&player, fixture_library_open(&fixture));
    app_theme_reset();
    SettingsScreens screens;
    settings_screens_init(&screens, (SettingsContext){.store = &store, .player = &player}, &APP_THEME);
    const MenuItem *item = find_item(&screens, label);
    if (!item) return;
    Screen *choice = item->select(item->context).target;
    if (!choice) return;
if (!choice) return;
    choice->enter(choice->context, 0);
    screens.choice.list.selected = 1;
    static Color pixels[240 * 320];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    choice->draw(choice->context, &canvas);
    FILE *out = fopen(path, "wb");
    CHECK(out != NULL);
    if (!out) return;
    fprintf(out, "P6\n240 320\n255\n");
    for (unsigned i = 0; i < 240 * 320; i++) {
        Color c = pixels[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) * 255 / 31),
            (unsigned char)(((c >> 5) & 63) * 255 / 63),
            (unsigned char)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, out);
    }
    fclose(out);
}

static void about_shows_library_counts_duration_and_version(void)
{
    fake_hal_reset();
    static FixtureLibrary fixture;
    Player player;
    const Library *library = fixture_library_open(&fixture);
    player_init(&player, library);
    SettingsScreens screens;
    settings_screens_init(&screens, (SettingsContext){.player = &player}, &DEFAULT_THEME);
    const MenuItem *item = find_item(&screens, "About");
    CHECK(item == &screens.items[0]);
    CHECK(item != NULL);
    CHECK_EQUAL(SCREEN_ACTION_PUSH, item->select(item->context).type);
    StatsScreen *stats = &screens.stats;
    stats->screen.enter(stats, 0);
    stats->screen.update(stats, 1);
    CHECK(strcmp(stats->values[0], "8") == 0);
    CHECK(strcmp(stats->values[1], "4") == 0);
    CHECK(strcmp(stats->values[2], "5") == 0);
    uint64_t duration = 0;
    for (uint32_t i = 0; i < library_count(library, LIBRARY_TRACKS); i++) {
        LibraryTrack track;
        CHECK(library_read_track(library, i, &track));
        duration += track.duration_ms;
    }
    CHECK(stats->duration_ms == duration);
    CHECK(strstr(stats->values[3], "h ") != NULL);
    CHECK_EQUAL(5, stats->model.count(stats));
    CHECK(strcmp("Version", stats->model.label(stats, 4)) == 0);
    CHECK(strcmp(hal_system_version(), stats->model.detail(stats, 4)) == 0);
    CHECK_EQUAL(SCREEN_ACTION_POP, stats->screen.handle_key(stats,
                (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 2).type);
    stats->screen.enter(stats, 3);
}
static void rescan_asks_first_and_cancel_is_the_default(void)
{
    fake_hal_reset();
    SettingsStore store = {.settings = settings_defaults()};
    bool rescan = false;
    SettingsScreens screens;
    settings_screens_init(&screens, (SettingsContext){.store = &store, .rescan_requested = &rescan},
                          &DEFAULT_THEME);
    const MenuItem *item = find_item(&screens, "Rescan library");
    CHECK(item != NULL);
    if (!item) return;
    Screen *choice = item->select(item->context).target;
    CHECK(choice != NULL && !rescan);
    if (!choice) return;
    choice->enter(choice->context, 0);
    CHECK_EQUAL(SCREEN_ACTION_POP, choice->handle_key(choice->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 10).type);
    CHECK(!rescan);
    choice = item->select(item->context).target;
    choice->enter(choice->context, 20);
    choice->handle_key(choice->context, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 30);
    choice->handle_key(choice->context, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 40);
    CHECK(rescan);
}

static void about_counts_what_the_music_lists_show(void)
{
    fake_hal_reset();
    static SpokenLibrary spoken;
    const Library *library = spoken_library_open(&spoken);
    StatsScreen stats;
    stats_screen_init(&stats, library, &DEFAULT_THEME);
    stats.screen.enter(&stats, 0);
    for (int i = 0; i < 8; i++) stats.screen.update(&stats, (uint32_t)i);
    uint32_t songs = browse_count(library, browse_root_query(BROWSE_ALL_SONGS));
    CHECK(songs < library_count(library, LIBRARY_TRACKS));
    char text[16];
    snprintf(text, sizeof text, "%u", (unsigned)songs);
    CHECK(strcmp(text, stats.values[0]) == 0);
    snprintf(text, sizeof text, "%u", (unsigned)browse_count(library, browse_root_query(BROWSE_ALBUMS)));
    CHECK(strcmp(text, stats.values[2]) == 0);
    CHECK(stats.duration_ms == (uint64_t)songs * SPOKEN_SONG_MS);
    spoken_library_close(&spoken);
}

static void stats_handle_unreadable_library_and_large_durations(void)
{
    fake_hal_reset();
    static FixtureLibrary fixture;
    StatsScreen stats;
    stats_screen_init(&stats, fixture_library_open(&fixture), &DEFAULT_THEME);
    stats.screen.enter(&stats, 0);
    fixture.memory.failing = true;
    stats.screen.update(&stats, 1);
    CHECK(strcmp(stats.values[3], "Unavailable") == 0);
    stats.screen.update(&stats, 2);
    fixture.memory.failing = false;
    stats.screen.enter(&stats, 3);
    for (uint32_t i = 0; i < stats.track_count; i++) {
        uint32_t offset = fixture.library.sections[LIBRARY_TRACKS].offset +
                          i * fixture.library.sections[LIBRARY_TRACKS].record_size + 16;
        memset(fixture.bytes + offset, 0xff, 4);
    }
    stats.screen.update(&stats, 4);
    CHECK(stats.duration_ms == (uint64_t)UINT32_MAX * stats.track_count);
    CHECK(strcmp(stats.values[3], "9544h 22m") == 0);
    Library empty = {0};
    stats_screen_init(&stats, &empty, &DEFAULT_THEME);
    stats.screen.enter(&stats, 5);
    CHECK(strcmp(stats.values[0], "0") == 0);
    CHECK(strcmp(stats.values[3], "0h 0m") == 0);
}

#if defined(ECHO_NEO_SIM)
static void neo_hides_output_and_migrates_old_balanced_settings(void)
{
    fake_hal_reset();
    SettingsStore old = {.settings = settings_defaults()};
    old.settings.output = OUTPUT_BALANCED;
    CHECK(settings_store_save(&old));
    SettingsStore loaded;
    settings_store_load(&loaded);
    CHECK_EQUAL(OUTPUT_SINGLE_ENDED, loaded.settings.output);
    settings_store_apply_hardware(&old.settings);
    CHECK_EQUAL(HAL_AUDIO_OUTPUT_SINGLE_ENDED, fake_hal_audio_output());
    SettingsScreens screens;
    settings_screens_init(&screens, (SettingsContext){.store = &loaded}, &DEFAULT_THEME);
    CHECK(find_item(&screens, "Output") == NULL);
    CHECK(find_item(&screens, "Gapless") != NULL);
    CHECK(find_item(&screens, "Bluetooth") != NULL);
}
#endif

int main(int argc, char **argv)
{
    const TestCase cases[] = {
#if defined(ECHO_NEO_SIM)
        TEST_CASE(neo_hides_output_and_migrates_old_balanced_settings),
#endif
        TEST_CASE(side_buttons_setting_offers_three_modes_and_saves_hybrid),
        TEST_CASE(the_ipod_look_is_the_only_theme),
        TEST_CASE(custom_eq_and_replay_gain_survive_reload),
        TEST_CASE(old_equalizer_settings_are_migrated),
        TEST_CASE(legacy_settings_are_migrated),
        TEST_CASE(invalid_preset_data_is_rejected),
        TEST_CASE(audio_settings_are_reachable),
        TEST_CASE(about_shows_library_counts_duration_and_version),
        TEST_CASE(about_counts_what_the_music_lists_show),
        TEST_CASE(rescan_asks_first_and_cancel_is_the_default),
        TEST_CASE(stats_handle_unreadable_library_and_large_durations),
    };
    int result = test_run_all(cases, TEST_CASE_COUNT(cases));
    if (argc == 3) {
        render_settings_choice(argv[1], "Wheel lock");
        render_settings_choice(argv[2], "Side buttons");
    }
    return result;
}

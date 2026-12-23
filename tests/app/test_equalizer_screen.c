#include <string.h>
#include <stdio.h>

#include "check.h"
#include "default_theme.h"
#include "fake_hal.h"
#include "screens/equalizer_screen.h"

static SettingsStore store;
static EqualizerScreen eq_screen;
static Screen *screen;
static const KeyEvent OK = {KEY_PLAY, KEY_GESTURE_PRESS};
static const KeyEvent DOWN = {KEY_WHEEL_DOWN, KEY_GESTURE_PRESS};
static const KeyEvent UP = {KEY_WHEEL_UP, KEY_GESTURE_PRESS};

static void setup_screen(void)
{
    fake_hal_reset();
    store.settings = settings_defaults();
    store.has_saved = false;
    screen = equalizer_screen_init(&eq_screen, &store, &DEFAULT_THEME);
    screen->enter(screen->context, 0);
}

static ScreenAction choose_row(int row)
{
    eq_screen.list.selected = row;
    return screen->handle_key(screen->context, OK, 10);
}

static void list_matches_the_ipod_classic(void)
{
    static const char *const names[EQ_ROW_COUNT] = {
        "Off", "Acoustic", "Bass Booster", "Bass Reducer", "Classical", "Dance", "Deep",
        "Electronic", "Flat", "Hip Hop", "Jazz", "Late Night", "Latin", "Loudness", "Lounge",
        "Piano", "Pop", "R&B", "Rock", "Small Speakers", "Spoken Word", "Treble Booster",
        "Treble Reducer", "Vocal Booster", "Custom"};
    setup_screen();
    CHECK_EQUAL(EQ_ROW_COUNT, eq_screen.model.count(eq_screen.model.context));
    for (int row = 0; row < EQ_ROW_COUNT; row++) {
        CHECK(strcmp(names[row], eq_screen.model.label(eq_screen.model.context, row)) == 0);
    }
    CHECK_EQUAL(EQ_ROW_OFF, eq_screen.list.selected);
    CHECK(eq_screen.model.detail(eq_screen.model.context, EQ_ROW_OFF) != NULL);
    CHECK(eq_screen.model.detail(eq_screen.model.context, 1) == NULL);
    CHECK(strcmp("Off", settings_eq_name(&store.settings)) == 0);
}

static void choosing_a_preset_applies_it_and_returns(void)
{
    setup_screen();
    CHECK_EQUAL(SCREEN_ACTION_POP, choose_row(18).type);
    CHECK(store.settings.eq_enabled);
    CHECK(strcmp("Rock", settings_eq_name(&store.settings)) == 0);
    CHECK(fake_hal_audio_eq_enabled());
    CHECK(memcmp(eq_preset(17)->gains, fake_hal_audio_eq_gains(), EQ_BAND_COUNT) == 0);
    CHECK(store.has_saved);
    screen->enter(screen->context, 20);
    CHECK_EQUAL(18, eq_screen.list.selected);
    CHECK_EQUAL(SCREEN_ACTION_POP, choose_row(EQ_ROW_OFF).type);
    CHECK(!store.settings.eq_enabled);
    CHECK(!fake_hal_audio_eq_enabled());
    CHECK(strcmp("Off", settings_eq_name(&store.settings)) == 0);
}

static void custom_starts_from_the_active_preset_and_edits_bands(void)
{
    setup_screen();
    choose_row(18);
    ScreenAction action = choose_row(EQ_ROW_CUSTOM);
    CHECK_EQUAL(SCREEN_ACTION_PUSH, action.type);
    CHECK(memcmp(eq_preset(17)->gains, store.settings.eq_gains, EQ_BAND_COUNT) == 0);
    CHECK(strcmp("Custom", settings_eq_name(&store.settings)) == 0);
    Screen *custom = action.target;
    custom->enter(custom->context, 20);
    CHECK_EQUAL(0, eq_screen.custom_eq.selected);
    int8_t start = store.settings.eq_gains[1];
    custom->handle_key(custom->context, OK, 30);
    custom->handle_key(custom->context, DOWN, 40);
    custom->handle_key(custom->context, DOWN, 50);
    CHECK_EQUAL(start + 2, store.settings.eq_gains[1]);
    CHECK_EQUAL(start + 2, fake_hal_audio_eq_gains()[1]);
    for (int i = 0; i < 40; i++) custom->handle_key(custom->context, UP, 60);
    CHECK_EQUAL(EQ_GAIN_MIN, store.settings.eq_gains[1]);
    for (int i = 0; i < 40; i++) custom->handle_key(custom->context, DOWN, 70);
    CHECK_EQUAL(EQ_GAIN_MAX, store.settings.eq_gains[1]);
    CHECK_EQUAL(SCREEN_ACTION_POP,
                custom->handle_key(custom->context, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 80).type);
    SettingsStore restored;
    settings_store_load(&restored);
    CHECK_EQUAL(EQ_GAIN_MAX, restored.settings.eq_gains[1]);
    CHECK_EQUAL(EQ_PRESET_CUSTOM, restored.settings.eq_preset);

    choose_row(3);
    choose_row(EQ_ROW_CUSTOM);
    CHECK_EQUAL(EQ_GAIN_MAX, store.settings.eq_gains[1]);
}

static void reset_sets_every_band_to_zero(void)
{
    setup_screen();
    choose_row(1);
    Screen *custom = choose_row(EQ_ROW_CUSTOM).target;
    custom->enter(custom->context, 20);
    for (int band = 0; band < EQ_BAND_COUNT; band++) custom->handle_key(custom->context, OK, 30);
    CHECK_EQUAL(CUSTOM_EQ_RESET, eq_screen.custom_eq.selected);
    custom->handle_key(custom->context, DOWN, 40);
    custom->handle_key(custom->context, OK, 50);
    for (int band = 0; band < EQ_BAND_COUNT; band++) {
        CHECK_EQUAL(0, store.settings.eq_gains[band]);
        CHECK_EQUAL(0, fake_hal_audio_eq_gains()[band]);
    }
    CHECK_EQUAL(0, eq_screen.custom_eq.selected);
}

static void save_ppm(const char *path, const Color *pixels)
{
    FILE *output = fopen(path, "wb");
    CHECK(output != NULL);
    if (output == NULL) return;
    fprintf(output, "P6\n240 320\n255\n");
    for (unsigned i = 0; i < 240 * 320; i++) {
        Color c = pixels[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) * 255 / 31),
                                (unsigned char)(((c >> 5) & 63) * 255 / 63),
                                (unsigned char)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, output);
    }
    fclose(output);
}

static void render_previews(const char *list_path, const char *custom_path)
{
    setup_screen();
    static Color pixels[240 * 320];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    choose_row(18);
    screen->enter(screen->context, 0);
    canvas_clear(&canvas, DEFAULT_THEME.colors.background);
    screen->draw(screen->context, &canvas);
    save_ppm(list_path, pixels);
    Screen *custom = choose_row(EQ_ROW_CUSTOM).target;
    custom->enter(custom->context, 0);
    custom->handle_key(custom->context, OK, 1);
    custom->handle_key(custom->context, OK, 2);
    canvas_clear(&canvas, DEFAULT_THEME.colors.background);
    custom->draw(custom->context, &canvas);
    save_ppm(custom_path, pixels);
}

int main(int argc, char **argv)
{
    static const TestCase cases[] = {
        TEST_CASE(list_matches_the_ipod_classic),
        TEST_CASE(choosing_a_preset_applies_it_and_returns),
        TEST_CASE(custom_starts_from_the_active_preset_and_edits_bands),
        TEST_CASE(reset_sets_every_band_to_zero),
    };
    int result = test_run_all(cases, TEST_CASE_COUNT(cases));
    if (argc == 3) {
        render_previews(argv[1], argv[2]);
    }
    return result;
}

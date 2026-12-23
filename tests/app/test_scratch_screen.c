#include <stdio.h>

#include "check.h"
#include "default_theme.h"
#include "fake_hal.h"
#include "hal/scratch.h"
#include "screens/scratch_screen.h"

static ScratchScreen scratch;
static SettingsStore store;

static void start(void)
{
    fake_hal_reset();
    fake_hal_scratch_reset();
    store = (SettingsStore){.settings = settings_defaults()};
    scratch_screen_init(&scratch, &DEFAULT_THEME, &store);
    scratch.screen.enter(scratch.screen.context, 0);
}

static void raw(Key key, bool pressed, uint32_t time_ms)
{
    scratch_screen_raw(&scratch, (HalKeyTransition){key, pressed, time_ms});
}

static ScreenActionType key(Key pressed, KeyGesture gesture)
{
    return scratch.screen.handle_key(scratch.screen.context, (KeyEvent){pressed, gesture}, 0).type;
}

static void holding_volume_up_mutes_the_sample(void)
{
    start();
    hal_scratch_cut(true);
    raw(KEY_VOLUME_UP, true, 10);
    CHECK(!fake_hal_scratch().open);
    raw(KEY_VOLUME_UP, false, 40);
    CHECK(fake_hal_scratch().open);
}

static void volume_down_cues_and_a_long_hold_leaves(void)
{
    start();
    raw(KEY_VOLUME_DOWN, true, 10);
    raw(KEY_VOLUME_DOWN, false, 30);
    CHECK_EQUAL(1, fake_hal_scratch().cues);
    CHECK(!scratch_screen_take_exit(&scratch));
    raw(KEY_VOLUME_DOWN, true, 100);
    raw(KEY_VOLUME_DOWN, false, 1100);
    CHECK_EQUAL(2, fake_hal_scratch().cues);
    CHECK(scratch_screen_take_exit(&scratch));
    CHECK_EQUAL(SCREEN_ACTION_POP, key(KEY_BACK, KEY_GESTURE_PRESS));
}

static void ok_tap_toggles_the_motor_and_a_double_tap_picks_the_next_sample(void)
{
    start();
    raw(KEY_PLAY, true, 10);
    CHECK_EQUAL(0, fake_hal_scratch().motor_changes);
    raw(KEY_PLAY, false, 60);
    CHECK_EQUAL(1, fake_hal_scratch().motor_changes);
    CHECK(!fake_hal_scratch().motor);
    scratch.screen.update(scratch.screen.context, 400);
    CHECK_EQUAL(1, fake_hal_scratch().motor_changes);
    raw(KEY_PLAY, true, 500);
    raw(KEY_PLAY, false, 540);
    CHECK(fake_hal_scratch().motor);
    raw(KEY_PLAY, true, 620);
    raw(KEY_PLAY, false, 660);
    scratch.screen.update(scratch.screen.context, 1200);
    CHECK_EQUAL(1, fake_hal_scratch().next_samples);
    CHECK(!fake_hal_scratch().motor);
    raw(KEY_PLAY, true, 1300);
    raw(KEY_PLAY, false, 1340);
    CHECK(fake_hal_scratch().motor);
    raw(KEY_PLAY, true, 2000);
    raw(KEY_PLAY, false, 2300);
    raw(KEY_PLAY, true, 2400);
    raw(KEY_PLAY, false, 3700);
    scratch.screen.update(scratch.screen.context, 4000);
    CHECK(fake_hal_scratch().motor);
    CHECK_EQUAL(1, fake_hal_scratch().next_samples);
    CHECK(!scratch_screen_take_exit(&scratch));
    CHECK_EQUAL(SCREEN_ACTION_NONE, key(KEY_PLAY, KEY_GESTURE_PRESS));
    CHECK_EQUAL(SCREEN_ACTION_NONE, key(KEY_BACK, KEY_GESTURE_LONG_PRESS));
    CHECK_EQUAL(SCREEN_ACTION_POP, key(KEY_BACK, KEY_GESTURE_PRESS));
}

static void ok_held_with_the_wheel_sets_and_saves_the_volume(void)
{
    start();
    CHECK_EQUAL(SETTINGS_DEFAULT_SCRATCH_VOLUME, fake_hal_scratch().level);
    raw(KEY_WHEEL_DOWN, true, 5);
    CHECK_EQUAL(SETTINGS_DEFAULT_SCRATCH_VOLUME, store.settings.scratch_volume);
    raw(KEY_PLAY, true, 10);
    CHECK(fake_hal_scratch().wheel_held);
    for (int i = 0; i < 20; i++) {
        raw(KEY_WHEEL_DOWN, true, 20);
        raw(KEY_WHEEL_DOWN, false, 20);
    }
    raw(KEY_WHEEL_UP, true, 30);
    raw(KEY_PLAY, false, 100);
    CHECK(!fake_hal_scratch().wheel_held);
    CHECK_EQUAL(0, fake_hal_scratch().next_samples);
    CHECK_EQUAL(98, store.settings.scratch_volume);
    CHECK_EQUAL(98, fake_hal_scratch().level);
    SettingsStore reloaded = {0};
    settings_store_load(&reloaded);
    CHECK_EQUAL(98, reloaded.settings.scratch_volume);
}

static void render(const char *path, bool open, uint32_t now_ms)
{
    start();
    hal_scratch_cut(open);
    for (int step = 0; step <= 12; step++) {
        fake_hal_scratch_set_cursor((uint8_t)(10 + step * 2));
        scratch.screen.update(scratch.screen.context, now_ms + (uint32_t)step * 40);
    }
    static Color pixels[240 * 320];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 240, 320});
    canvas_clear(&canvas, DEFAULT_THEME.colors.background);
    scratch.screen.draw(scratch.screen.context, &canvas);
    FILE *out = fopen(path, "wb");
    if (out == NULL) {
        return;
    }
    fprintf(out, "P6\n480 640\n255\n");
    for (unsigned y = 0; y < 640; y++) {
        for (unsigned x = 0; x < 480; x++) {
            Color c = pixels[(y / 2) * 240 + x / 2];
            unsigned char rgb[3] = {(unsigned char)((c >> 11) * 255 / 31),
                                    (unsigned char)(((c >> 5) & 63) * 255 / 63),
                                    (unsigned char)((c & 31) * 255 / 31)};
            fwrite(rgb, 1, 3, out);
        }
    }
    fclose(out);
}

int main(int argc, char **argv)
{
    static const TestCase cases[] = {
        TEST_CASE(holding_volume_up_mutes_the_sample),
        TEST_CASE(volume_down_cues_and_a_long_hold_leaves),
        TEST_CASE(ok_tap_toggles_the_motor_and_a_double_tap_picks_the_next_sample),
        TEST_CASE(ok_held_with_the_wheel_sets_and_saves_the_volume),
    };
    int result = test_run_all(cases, TEST_CASE_COUNT(cases));
    if (argc == 3) {
        render(argv[1], true, 0);
        render(argv[2], false, 5000);
    }
    return result;
}

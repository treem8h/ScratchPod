#include "app/app.h"

#include <stddef.h>

#include "app_internal.h"
#include "app_screens.h"
#include "battery_log.h"
#include "boot_image.h"
#include "card_files.h"
#include "core/deadline.h"
#include "core/idle_timer.h"
#include "core/key_tracker.h"
#include "core/lang.h"
#include "core/low_battery.h"
#include "core/power_policy.h"
#include "core/string_builder.h"
#include "cover_cache.h"
#include "default_theme.h"
#include "ratings_store.h"
#include "gfx/frame_diff.h"
#include "gfx/strip_renderer.h"
#include "hal/audio.h"
#include "hal/bluetooth.h"
#include "bluetooth_manager.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/input.h"
#include "hal/power.h"
#include "hal/system.h"
#include "library_rescan.h"
#include "library_store.h"
#include "lock_screen.h"
#include "music_check.h"
#include "player.h"
#include "settings_store.h"
#include "ui/fade.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/message_screen.h"
#include "ui/screen_stack.h"
#include "ui/slide.h"
#include "ui/status_bar.h"
#include "ui/toast.h"

enum {
    POWER_LOCK_HOLD_MS = 1000,
    POWER_OFF_HOLD_MS = 3000,
    STRIP_HEIGHT = 34,
    RESCAN_PROGRESS_MS = 250,
    BATTERY_CHECK_MS = 250
};

static const KeyConfig KEY_CONFIG = {
    .timing =
        {
            .long_press_ms = 600,
            .repeat_delay_ms = 400,
            .repeat_interval_ms = 120,
        },
    .behaviors =
        {
            [KEY_VOLUME_UP] = KEY_BEHAVIOR_REPEAT,
            [KEY_VOLUME_DOWN] = KEY_BEHAVIOR_REPEAT,
            [KEY_PLAY] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_WHEEL_UP] = KEY_BEHAVIOR_REPEAT,
            [KEY_WHEEL_DOWN] = KEY_BEHAVIOR_REPEAT,
            [KEY_MENU] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_BACK] = KEY_BEHAVIOR_TAP_OR_HOLD,
            [KEY_POWER] = KEY_BEHAVIOR_TAP_OR_HOLD,
        },
    .long_press_ms =
        {
            [KEY_VOLUME_UP] = 1000,
            [KEY_VOLUME_DOWN] = 1000,
            [KEY_PLAY] = 1000,
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
            [KEY_POWER] = POWER_LOCK_HOLD_MS,
#else
            [KEY_POWER] = 2000,
#endif
        },
};

typedef struct AppState {
    KeyTracker keys;
    FrameStats frame_stats;
    ScreenStack stack;
    LibraryStore library;
    Player player;
    SettingsStore settings;
    SpokenStore spoken;
    CoverCache covers;
    PowerPolicy power;
    LowBattery low_battery;
    uint32_t battery_check_ms;
    bool usb_power;
    bool rescan_requested;
    bool music_check_requested;
    bool light_after_frame;
    bool dimmed;
    const char *goodbye_text;
    Toast toast;
    uint32_t shown_refusals;
    StatusBarState status_bar;
    AppScreens screens;
    MessageScreen notice;
    MessageScreen charging;
    FrameDiff frame_diff;
    Fade splash;
    Fade goodbye;
    Slide slide;
    Screen *leaving;
    bool saying_goodbye;
    uint32_t now_ms;
    AppOptions options;
    bool display_on;
    bool powered_off;
    WheelLock wheel_lock;
    HalAudioJack jack;
    uint32_t woke_ms;
    uint32_t started_ms;
    bool jack_settled;
    uint32_t events;
    uint32_t frame_key;
    uint32_t drawn_ms;
    bool moving;
} AppState;

static AppState app;
static IdleTimer bluetooth_idle;
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
static bool ok_pending;
static uint32_t ok_deadline;
static bool volume_pending;
static Key volume_key;
static uint32_t volume_down_ms;
static uint8_t chord_keys;
static const uint32_t CHORD_MS = 80;
static const uint32_t JACK_SETTLE_MS = 4000;
static bool volume_hud;
static uint32_t volume_hud_until_ms;
static uint32_t remote_toggle_ms;
static const uint32_t REMOTE_TOGGLE_GAP_MS = 400;
static bool power_backed;
static uint32_t power_back_ms;
static const uint32_t HOME_POWER_GUARD_MS = 700;
static const int HEADPHONE_VOLUME_STEPS = 3;
#endif

static const FadeTiming SPLASH_TIMING = {.fade_ms = 150, .hold_ms = 100, .rising = true};
static const uint32_t SCREEN_ON_CLOCK_MHZ = 200;
static const uint32_t IDLE_CLOCK_MHZ = 96;
static const uint32_t PAUSE_RELEASE_MS = 15000;
#ifdef ECHO_BOARD_NEO
static const uint32_t FRAME_MS = 16;
static const uint32_t CALM_FRAME_MS = 33;
static uint32_t next_frame_ms;
#endif
static const FadeTiming GOODBYE_TIMING = {.fade_ms = 600, .hold_ms = 400, .rising = false};
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
static const char SPLASH_TEXT[] = "";
#else
static const char SPLASH_TEXT[] = "EchoPod";
#endif
static const char GOODBYE_TEXT[] = "Goodbye";
static const char BATTERY_LOW_TEXT[] = "Battery low";
static Color strip_pixels[HAL_DISPLAY_WIDTH * STRIP_HEIGHT];
static uint32_t row_hashes[HAL_DISPLAY_HEIGHT];

static Screen *top_screen(void)
{
    return screen_stack_top(&app.stack);
}

#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
static bool fade_running_now(void)
{
    return app.saying_goodbye || !fade_finished(&app.splash, app.now_ms);
}

static void use_screen_key_behaviors(void);

static bool on_stack(const Screen *screen)
{
    for (int index = 0; index < screen_stack_depth(&app.stack); index++) {
        if (app.stack.screens[index] == screen) return true;
    }
    return false;
}

static bool in_scratch(void)
{
    return app.screens.scratch.module != NULL && screen_stack_depth(&app.stack) > 0 &&
           top_screen() == app.screens.scratch.screen;
}

static void open_scratch_anywhere(uint32_t now_ms)
{
    if (on_stack(app.screens.scratch.screen)) return;
    if (screen_stack_apply(&app.stack, app_screens_open_scratch(&app.screens.scratch), now_ms)) {
        use_screen_key_behaviors();
    }
}

static void release_volume(uint32_t now_ms)
{
    if (volume_pending && (int32_t)(now_ms - volume_down_ms) >= (int32_t)CHORD_MS) {
        volume_pending = false;
        key_tracker_key_down(&app.keys, volume_key, volume_down_ms);
    }
}

static bool chord_input(HalKeyTransition transition)
{
    if (transition.key != KEY_VOLUME_UP && transition.key != KEY_VOLUME_DOWN) {
        return false;
    }
    uint8_t bit = (uint8_t)(1u << transition.key);
    if ((chord_keys & bit) != 0) {
        chord_keys = transition.pressed ? chord_keys : (uint8_t)(chord_keys & ~bit);
        return true;
    }
    bool allowed = app.power.display_on && !app.wheel_lock.active && !fade_running_now();
    if (transition.pressed && allowed) {
        if (volume_pending && volume_key != transition.key) {
            volume_pending = false;
            chord_keys = (uint8_t)((1u << KEY_VOLUME_UP) | (1u << KEY_VOLUME_DOWN));
            app.power.last_activity_ms = transition.time_ms;
            open_scratch_anywhere(transition.time_ms);
            return true;
        }
        release_volume(transition.time_ms + CHORD_MS);
        volume_pending = true;
        volume_key = transition.key;
        volume_down_ms = transition.time_ms;
        return true;
    }
    if (!transition.pressed && volume_pending && volume_key == transition.key) {
        volume_pending = false;
        key_tracker_key_down(&app.keys, transition.key, volume_down_ms);
    }
    return false;
}
#endif

static void read_input(void)
{
    HalKeyTransition transition;
    while (hal_input_next_transition(&transition)) {
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
        const HalScratchModule *scratch = app.screens.scratch.module;
        bool locked = app.wheel_lock.active || !app.power.display_on;
        if ((chord_keys & (1u << transition.key)) != 0 && chord_input(transition)) {
            continue;
        }
        if (in_scratch() && transition.key != KEY_POWER && !locked) {
            app.power.last_activity_ms = transition.time_ms;
            app.power.awake_ms = transition.time_ms;
            scratch->raw(transition);
            if (!transition.pressed) {
                app_drop_key_release(transition.key);
                volume_pending = volume_pending && volume_key != transition.key;
            }
            if (scratch->take_exit()) {
                key_tracker_key_down(&app.keys, KEY_BACK, transition.time_ms);
                key_tracker_key_up(&app.keys, KEY_BACK, transition.time_ms);
            }
            continue;
        }
        if (chord_input(transition)) {
            continue;
        }
#endif
        if (transition.pressed) {
            key_tracker_key_down(&app.keys, transition.key, transition.time_ms);
        } else {
            key_tracker_key_up(&app.keys, transition.key, transition.time_ms);
        }
    }
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    release_volume(hal_clock_milliseconds());
#endif
}

static void use_screen_key_behaviors(void);

static uint32_t wanted_clock_mhz(void)
{
    if (app.display_on || !hal_audio_status().idle) {
        return SCREEN_ON_CLOCK_MHZ;
    }
    return IDLE_CLOCK_MHZ;
}

static void use_wanted_clock(void)
{
    uint32_t wanted = wanted_clock_mhz();
    if (hal_system_clock_mhz() != wanted) {
        hal_system_set_clock_mhz(wanted);
    }
}

static void light_after_first_frame(void)
{
    if (app.light_after_frame) {
        app.light_after_frame = false;
        hal_display_set_power(true);
    }
}

static void set_display(bool on)
{
    app.display_on = on;
    app.light_after_frame = on;
    if (!on) {
        app.wheel_lock = (WheelLock){0};
        hal_display_set_power(false);
    }
    use_wanted_clock();
    if (screen_stack_depth(&app.stack) > 0) {
        use_screen_key_behaviors();
    }
}

static void save_settings(void)
{
    settings_store_capture(&app.settings, player_status(&app.player));
    settings_store_save(&app.settings);
}

static void save_session(void)
{
    spoken_store_flush(&app.spoken, player_status(&app.player), hal_clock_milliseconds());
    player_save(&app.player);
    save_settings();
}

static void finish_shut_down(void)
{
    app.saying_goodbye = false;
    set_display(false);
    app.powered_off = true;
    hal_power_off();
}

static void shut_down(const char *text)
{
    app.goodbye_text = text;
    save_session();
    if (!app.display_on) {
        finish_shut_down();
        return;
    }
    fade_start(&app.goodbye, app.now_ms, GOODBYE_TIMING);
    app.saying_goodbye = true;
}

static bool fade_running(void)
{
    return app.saying_goodbye || !fade_finished(&app.splash, app.now_ms);
}

static void drain_key_events(void)
{
    KeyEvent event;
    while (key_tracker_next_event(&app.keys, &event)) {
    }
}

static void use_screen_key_behaviors(void)
{
    bool hold = !app.display_on || top_screen()->hold_volume_keys;
    KeyBehavior volume = hold ? KEY_BEHAVIOR_TAP_HOLD_REPEAT : KEY_BEHAVIOR_REPEAT;
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    if (app.settings.settings.side_buttons == SIDE_BUTTONS_TRACKS)
        volume = KEY_BEHAVIOR_TAP_OR_HOLD;
    if (app.settings.settings.side_buttons == SIDE_BUTTONS_HYBRID)
        volume = KEY_BEHAVIOR_TAP_HOLD_REPEAT;
#endif
    key_tracker_set_behavior(&app.keys, KEY_VOLUME_UP, volume);
    key_tracker_set_behavior(&app.keys, KEY_VOLUME_DOWN, volume);
}

static bool opens_now_playing(KeyEvent event)
{
    return event.key == KEY_MENU && event.gesture == KEY_GESTURE_PRESS &&
           app.player.has_track && top_screen() != &app.screens.now_playing.screen &&
           top_screen() != &app.screens.quiz.screen;
}

static ScreenAction push_now_playing(void)
{
    Screen *now_playing = &app.screens.now_playing.screen;
    int depth = screen_stack_depth(&app.stack);
    for (int index = depth - 2; index >= 0; index--) {
        if (app.stack.screens[index] == now_playing) {
            app.stack.depth = index + 2;
            break;
        }
        if (app.stack.screens[index + 1] == app.screens.scratch.screen) break;
    }
    return screen_action_push(now_playing);
}

static ScreenAction now_playing_action(void)
{
    return top_screen() == &app.screens.up_next.screen ? screen_action_pop() : push_now_playing();
}

static void start_slide(Screen *leaving, int depth_before, uint32_t now_ms)
{
    if (top_screen() == leaving) {
        return;
    }
    bool deeper = screen_stack_depth(&app.stack) > depth_before;
    app.leaving = leaving;
    slide_start(&app.slide, now_ms, deeper ? SLIDE_FORWARD : SLIDE_BACK);
}

static bool slide_running(void)
{
    return app.slide.active && !slide_finished(&app.slide, app.now_ms);
}

static void dispatch_to_screen(KeyEvent event, uint32_t now_ms)
{
    Screen *screen = top_screen();
    int depth_before = screen_stack_depth(&app.stack);
    bool now_playing = opens_now_playing(event);
    if (now_playing) bluetooth_manager_pairing(false);
    ScreenAction action = now_playing ? now_playing_action()
                                      : screen->handle_key(screen->context, event, now_ms);
    if (screen_stack_apply(&app.stack, action, now_ms)) {
        use_screen_key_behaviors();
        start_slide(screen, depth_before, now_ms);
    }
}

static bool may_show_now_playing(void)
{
    PlayerStatus status = player_status(&app.player);
    Screen *top = top_screen();
    return status.has_track && status.state == PLAYER_PLAYING &&
           top != &app.screens.now_playing.screen && !top->stays_on_wake;
}

static void show_now_playing(uint32_t now_ms)
{
    app.woke_ms = now_ms;
    if (may_show_now_playing() &&
        screen_stack_apply(&app.stack, push_now_playing(), now_ms)) {
        use_screen_key_behaviors();
    }
}

_Static_assert((int)BLUETOOTH_REMOTE_VOLUME_DOWN == (int)NOW_PLAYING_VOLUME_DOWN &&
               (int)BLUETOOTH_REMOTE_TOGGLE == (int)NOW_PLAYING_TOGGLE_PAUSE,
               "BluetoothRemote mirrors the first NowPlayingCommand values");

static void run_command(NowPlayingCommand command)
{
    switch (command) {
    case NOW_PLAYING_TOGGLE_PAUSE:
        player_toggle_pause(&app.player);
        break;
    case NOW_PLAYING_NEXT:
        player_skip(&app.player, 1);
        break;
    case NOW_PLAYING_PREVIOUS:
        player_skip(&app.player, -1);
        break;
    case NOW_PLAYING_VOLUME_UP:
        player_change_volume(&app.player, 1);
        break;
    case NOW_PLAYING_VOLUME_DOWN:
        player_change_volume(&app.player, -1);
        break;
    default:
        break;
    }
}

#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
static void show_volume(uint32_t now_ms)
{
    if (!app.power.display_on) {
        return;
    }
    volume_hud = true;
    volume_hud_until_ms = now_ms + NOW_PLAYING_VOLUME_FEEDBACK_MS;
    now_playing_show_volume(&app.screens.now_playing, now_ms);
}

static bool volume_hud_visible(void)
{
    if (volume_hud && deadline_reached(app.now_ms, volume_hud_until_ms)) volume_hud = false;
    return volume_hud;
}

bool app_volume_hud_visible(void)
{
    return volume_hud_visible();
}
#endif

static bool ignored_power_tap(KeyEvent event)
{
    return app.options.ignore_power_taps && event.key == KEY_POWER &&
           event.gesture == KEY_GESTURE_PRESS;
}

static void dispatch_event(KeyEvent event, uint32_t now_ms)
{
    app.events++;
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    bool dark_skip = false;
    if ((event.key == KEY_VOLUME_UP || event.key == KEY_VOLUME_DOWN) &&
        app.settings.settings.side_buttons != SIDE_BUTTONS_HYBRID) {
        if (!app.power.display_on && app.settings.settings.side_buttons == SIDE_BUTTONS_VOLUME &&
            event.gesture != KEY_GESTURE_PRESS) {
            if (event.gesture == KEY_GESTURE_REPEAT) return;
            dark_skip = true;
        }
        event.gesture = KEY_GESTURE_PRESS;
    }
#endif
    if (ignored_power_tap(event)) {
        return;
    }
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    if (event.key == KEY_POWER && event.gesture == KEY_GESTURE_LONG_PRESS) {
        app.power.display_on = false;
        app.power.last_activity_ms = now_ms;
        return;
    }
    if (event.key == KEY_POWER && event.gesture == KEY_GESTURE_PRESS && app.power.display_on &&
        !app.wheel_lock.active) {
        if (screen_stack_depth(&app.stack) > 1) {
            event.key = KEY_BACK;
            power_backed = true;
            power_back_ms = now_ms;
        } else if (power_backed && !deadline_reached(now_ms, power_back_ms + HOME_POWER_GUARD_MS)) {
            return;
        }
    }
#endif
    bool was_dark = !app.power.display_on;
    PowerKeyOutcome outcome = power_policy_key(&app.power, event, now_ms);
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    if (was_dark && app.power.display_on && event.key == KEY_POWER &&
        event.gesture == KEY_GESTURE_PRESS) {
        wheel_lock_begin(&app.wheel_lock, now_ms,
                         settings_wheel_lock_steps(&app.settings.settings));
    }
#else
    (void)was_dark;
#endif
    if (app.wheel_lock.active && app.power.display_on && event.key != KEY_POWER) {
        if (wheel_lock_key(&app.wheel_lock, event, now_ms)) {
            show_now_playing(now_ms);
        }
        return;
    }
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    if ((event.key == KEY_WHEEL_UP || event.key == KEY_WHEEL_DOWN) && !was_dark &&
        volume_hud_visible() && top_screen() != &app.screens.quiz.screen) {
        player_change_volume(&app.player, event.key == KEY_WHEEL_DOWN ? 1 : -1);
        show_volume(now_ms);
        return;
    }
    if ((!outcome.consumed || outcome.background) &&
        (event.key == KEY_VOLUME_UP || event.key == KEY_VOLUME_DOWN)) {
        int direction = event.key == KEY_VOLUME_UP ? 1 : -1;
        SideButtons mode = app.settings.settings.side_buttons;
        if (mode == SIDE_BUTTONS_TRACKS || dark_skip ||
            (mode == SIDE_BUTTONS_HYBRID && event.gesture == KEY_GESTURE_PRESS)) {
            player_skip(&app.player, direction);
        } else {
            player_change_volume(&app.player, direction);
            show_volume(now_ms);
        }
        return;
    }
#endif
    if (outcome.shutdown) {
        shut_down(GOODBYE_TEXT);
    } else if (outcome.background) {
        run_command(now_playing_command_for(event, false));
    } else if (!outcome.consumed) {
        dispatch_to_screen(event, now_ms);
    }
}

static void dispatch_key_events(uint32_t now_ms)
{
    KeyEvent event;
    while (!app.powered_off && key_tracker_next_event(&app.keys, &event)) {
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
        if (app.wheel_lock.active && app.power.display_on && event.key != KEY_POWER) {
            ok_pending = false;
            dispatch_event(event, now_ms);
            continue;
        }
        if (ok_pending && deadline_reached(now_ms, ok_deadline)) {
            ok_pending = false;
            dispatch_event((KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, now_ms);
        }
        uint8_t double_ok = app.display_on ? top_screen()->double_ok : SCREEN_DOUBLE_OK_BACK;
        if (event.key == KEY_PLAY && event.gesture == KEY_GESTURE_LONG_PRESS) {
            app.power.last_activity_ms = now_ms;
            if (app.display_on && top_screen()->hold_ok) {
                dispatch_event(event, now_ms);
            } else {
                player_toggle_pause(&app.player);
            }
            continue;
        }
        if (event.key == KEY_PLAY && event.gesture == KEY_GESTURE_PRESS) {
            if (double_ok == SCREEN_DOUBLE_OK_NONE) {
                dispatch_event(event, now_ms);
            } else if (ok_pending) {
                ok_pending = false;
                if (double_ok == SCREEN_DOUBLE_OK_CONTROLS) {
                    dispatch_event((KeyEvent){KEY_MENU, KEY_GESTURE_LONG_PRESS}, now_ms);
                } else if (app.display_on) {
                    dispatch_event((KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, now_ms);
                } else {
                    player_skip(&app.player, 1);
                }
            } else {
                ok_pending = true;
                ok_deadline = now_ms + NOW_PLAYING_OK_DELAY_MS;
            }
            continue;
        }
        if (ok_pending) {
            ok_pending = false;
            dispatch_event((KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, now_ms);
        }
#endif
        dispatch_event(event, now_ms);
    }
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    if (ok_pending && deadline_reached(now_ms, ok_deadline)) {
        ok_pending = false;
        dispatch_event((KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, now_ms);
    }
#endif
}

static bool battery_empty(uint32_t now_ms)
{
    if (!deadline_reached(now_ms, app.battery_check_ms)) {
        return false;
    }
    app.battery_check_ms = now_ms + BATTERY_CHECK_MS;
    HalBattery battery = hal_power_battery();
    bool plugged = battery.usb_power && !app.usb_power;
    app.usb_power = battery.usb_power;
#if !defined(ECHO_BOARD_NEO) && !defined(ECHO_NEO_SIM)
    (void)plugged;
#else
    MessageConfig *charge = &app.charging.config;
    if (!battery.usb_power && top_screen() == &app.charging.screen) {
        screen_stack_apply(&app.stack, screen_action_pop(), now_ms);
        use_screen_key_behaviors();
    }
    if (plugged && app.player.state != PLAYER_PLAYING && !on_stack(&app.charging.screen) && !in_scratch()) {
        message_screen_init(&app.charging, (MessageConfig){.title = "Charging", .message = "", .theme = &APP_THEME,
                                                           .icon = MESSAGE_ICON_BATTERY});
        screen_stack_apply(&app.stack, screen_action_push(&app.charging.screen), now_ms);
    }
    charge->level = battery.percent;
    charge->phase = (uint8_t)(now_ms / 1000u);
    charge->title = battery.charging || !battery.usb_power ? "Charging" : "Charged";
#endif
    LowBatteryReading reading = {
        .known = battery.known, .millivolts = battery.millivolts, .usb_power = battery.usb_power};
    return low_battery_update(&app.low_battery, reading, now_ms);
}

static void keep_awake_while_busy(uint32_t now_ms)
{
    if (app.usb_power || app.player.state == PLAYER_PLAYING) {
        power_policy_stay_awake(&app.power, now_ms);
    }
}

static void update_power(uint32_t now_ms)
{
    if (!app.saying_goodbye && battery_empty(now_ms)) {
        shut_down(BATTERY_LOW_TEXT);
        return;
    }
    keep_awake_while_busy(now_ms);
    if (power_policy_update(&app.power, now_ms)) {
        shut_down(GOODBYE_TEXT);
        return;
    }
    if (app.power.display_on == app.display_on) {
        return;
    }
    set_display(app.power.display_on);
    if (!app.display_on) {
        save_settings();
        return;
    }
    app.woke_ms = now_ms;
    if (!app.wheel_lock.active) {
        show_now_playing(now_ms);
    }
}

static void update_dim(uint32_t now_ms)
{
    const Settings *settings = &app.settings.settings;
    bool dim = app.display_on && power_policy_dim_due(&app.power, settings_dim_lead_ms(settings), now_ms);
    if (dim != app.dimmed) {
        app.dimmed = dim;
        hal_display_set_brightness(dim ? HAL_DISPLAY_BRIGHTNESS_MIN : settings->brightness);
    }
}

static void update_screen(uint32_t now_ms)
{
    Screen *screen = top_screen();
    if (screen->update != NULL && (app.display_on || screen != &app.screens.lyrics.screen)) {
        screen->update(screen->context, now_ms);
    }
}

static void draw_fade(Canvas *canvas, const Fade *fade, const char *text)
{
    const Theme *theme = &APP_THEME;
    Rect screen = {0, 0, HAL_DISPLAY_WIDTH, HAL_DISPLAY_HEIGHT};
    Color color =
        color_blend(theme->colors.background, theme->colors.text, fade_alpha(fade, app.now_ms));
    TextStyle style = {.font = theme->fonts.title, .color = color};
    label_draw(canvas, style,
               (Label){.area = label_centered_area(style.font, screen, text), .text = text});
}

static bool draw_running_fade(Canvas *canvas)
{
    if (app.saying_goodbye) {
        draw_fade(canvas, &app.goodbye, app.goodbye_text);
        return true;
    }
    if (!fade_finished(&app.splash, app.now_ms)) {
        if (!boot_image_draw(canvas, fade_alpha(&app.splash, app.now_ms))) {
            draw_fade(canvas, &app.splash, SPLASH_TEXT);
        }
        return true;
    }
    boot_image_close();
    return false;
}

static void draw_shifted(Screen *screen, Canvas *canvas, int x, Rect area)
{
    Canvas shifted = canvas_shifted(canvas, x, area);
    if (!rect_is_empty(shifted.clip)) {
        screen->draw(screen->context, &shifted);
    }
}

static void draw_slide(Canvas *canvas, Screen *arriving)
{
    const Theme *theme = &APP_THEME;
    Screen *leaving = app.leaving;
    bool whole = arriving->full_screen || leaving->full_screen;
    Rect area =
        whole ? (Rect){0, 0, HAL_DISPLAY_WIDTH, HAL_DISPLAY_HEIGHT} : theme_content_area(theme);
    int width = HAL_DISPLAY_WIDTH;
    draw_shifted(leaving, canvas, slide_leaving_x(&app.slide, app.now_ms, width), area);
    draw_shifted(arriving, canvas, slide_arriving_x(&app.slide, app.now_ms, width), area);
    if (!whole) {
        bool arrived = slide_shows_arriving_title(&app.slide, app.now_ms);
        header_draw(canvas, theme, arrived ? arriving->title : leaving->title);
    }
}

static void draw_frame(void *context, Canvas *canvas)
{
    const AppState *state = context;
    if (draw_running_fade(canvas)) {
        return;
    }
    if (state->wheel_lock.active) {
        wheel_lock_draw(&state->wheel_lock, canvas, &APP_THEME);
        return;
    }
    Screen *screen = screen_stack_top(&state->stack);
    if (slide_running()) {
        draw_slide(canvas, screen);
    } else {
        screen->draw(screen->context, canvas);
    }
    if (!screen->full_screen) {
        status_bar_draw(canvas, &APP_THEME, state->status_bar);
    }
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    if (volume_hud_visible() && screen != &app.screens.now_playing.screen) {
        now_playing_draw_volume_hud(canvas, &APP_THEME, app.player.volume);
    }
#endif
    toast_draw(&state->toast, canvas, &APP_THEME);
}

static void write_to_display(void *context, Rect area, const Color *pixels)
{
    (void)context;
    Rect changed;
    hal_audio_service();
    hal_bluetooth_service();
    if (!frame_diff_changed(&app.frame_diff, area, pixels, &changed)) {
        return;
    }
    const Color *first_row = pixels + (size_t)(changed.y - area.y) * (size_t)area.width;
    hal_display_write(changed.x, changed.y, changed.width, changed.height, first_row);
}

static StatusPlayback playback_of(PlayerState state)
{
    switch (state) {
    case PLAYER_PLAYING:
        return STATUS_PLAYBACK_PLAYING;
    case PLAYER_PAUSED:
        return STATUS_PLAYBACK_PAUSED;
    case PLAYER_IDLE:
        return STATUS_PLAYBACK_NONE;
    }
    return STATUS_PLAYBACK_NONE;
}

static StatusBarState current_status_bar(void)
{
    HalBattery battery = hal_power_battery();
    return (StatusBarState){
        .playback = playback_of(app.player.state),
        .battery_known = battery.known,
        .battery_percent = battery.percent,
        .charging = battery.charging,
        .bluetooth_on = bluetooth_manager_enabled(),
        .bluetooth_connected = bluetooth_manager_linked(),
        .now_ms = hal_clock_milliseconds(),
    };
}

static void render(FrameDrawer drawer, bool drawer_paints_everything)
{
    StripRenderer renderer = {
        .strip_pixels = strip_pixels,
        .screen_width = HAL_DISPLAY_WIDTH,
        .screen_height = HAL_DISPLAY_HEIGHT,
        .strip_height = STRIP_HEIGHT,
        .background = APP_THEME.colors.background,
        .drawer_paints_everything = drawer_paints_everything,
    };
    FrameSink sink = {.write = write_to_display, .context = NULL};
    strip_renderer_render(&renderer, drawer, sink);
    hal_display_present();
}

static bool frame_wanted(uint32_t now_ms)
{
    HalBattery battery = hal_power_battery();
    PlayerStatus status = player_status(&app.player);
    uint32_t key = (uint32_t)(uintptr_t)top_screen() * 31u + (uint32_t)screen_stack_depth(&app.stack);
    key = key * 31u + app.events;
    key = key * 31u + (uint32_t)(uintptr_t)app.toast.text + app.toast.visible;
    key = key * 31u + (uint32_t)battery.percent * 4u + battery.charging * 2u + battery.known;
    key = key * 31u + (uint32_t)bluetooth_manager_enabled() * 2u + bluetooth_manager_linked();
    key = key * 31u + (uint32_t)status.state * 65536u + status.track + status.volume * 7u;
    key = key * 31u + status.position_ms / 1000u + app.light_after_frame;
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    key = key * 31u + volume_hud_visible();
#endif
    if (top_screen() == &app.screens.now_playing.screen) {
        key = key * 31u + now_playing_frame_key(&app.screens.now_playing);
    }
    if (top_screen() == &app.screens.lyrics.screen) {
        key = key * 31u + lyrics_frame_key(&app.screens.lyrics);
    }
    bool changed = key != app.frame_key;
    app.frame_key = key;
    return changed || app.moving || !top_screen()->calm || now_ms - app.drawn_ms >= 1000u;
}

static void render_frame(void)
{
    app.status_bar = current_status_bar();
    bool screen_paints = top_screen()->paints_every_pixel && !fade_running() && !slide_running();
    render((FrameDrawer){.draw = draw_frame, .context = &app}, screen_paints);
}

static void draw_notice(void *context, Canvas *canvas)
{
    Screen *screen = context;
    screen->draw(screen->context, canvas);
}

static void start_playback(void)
{
    library_store_open(&app.library);
    player_init(&app.player, &app.library.library);
    settings_store_restore_playback(&app.settings, &app.player, hal_clock_microseconds());
    player_restore(&app.player);
    spoken_store_load(&app.spoken, &app.library.library);
    player_set_resume(&app.player, spoken_store_resume(&app.spoken));
    cover_cache_open(&app.covers, &app.library.library);
}

static void start_hardware(uint32_t now_ms)
{
    power_policy_init(&app.power, settings_screen_timeout_ms(&app.settings.settings), now_ms);
    power_policy_set_auto_off(&app.power, settings_auto_off_ms(&app.settings.settings), now_ms);
    settings_store_apply_hardware(&app.settings.settings);
    set_display(true);
}

static void open_start_screen(uint32_t now_ms)
{
    Screen *path[START_PATH_CAPACITY];
    int count = app_screens_start_path(&app.screens, app.settings.settings.start_screen, path);
    for (int index = 0; index < count; index++) {
        screen_stack_apply(&app.stack, screen_action_push(path[index]), now_ms);
    }
}

static void start_screens(uint32_t now_ms)
{
    AppScreensContext context = {
        .options = &app.options,
        .theme = &APP_THEME,
        .store = &app.library,
        .player = &app.player,
        .spoken = &app.spoken,
        .settings = &app.settings,
        .power = &app.power,
        .toast = &app.toast,
        .covers = &app.covers,
        .rescan_requested = &app.rescan_requested,
    };
    Screen *root = app_screens_init(&app.screens, context);
    screen_stack_init(&app.stack, root, now_ms);
    open_start_screen(now_ms);
    if (app.settings.settings.language == 0) {
        app.usb_power = true;
        screen_stack_apply(&app.stack, settings_screens_open_language(&app.screens.settings), now_ms);
    }
    use_screen_key_behaviors();
}

static void report_card_files(CardFilesReport files, uint32_t now_ms)
{
    if (files.card_full) {
        toast_show(&app.toast, "The card is full", now_ms);
    }
    if (files.library_created) {
        app.rescan_requested = true;
    } else if (music_check_firmware_is_new()) {
        app.music_check_requested = true;
    }
}

static void start_app(bool power_on)
{
    uint32_t now_ms = hal_clock_milliseconds();
    frame_diff_init(&app.frame_diff, row_hashes, HAL_DISPLAY_HEIGHT);
    app.moving = true;
    key_tracker_init(&app.keys, &KEY_CONFIG);
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    ok_pending = false;
    volume_hud = false;
    power_backed = false;
#endif
    frame_stats_reset(&app.frame_stats);
    app.options = (AppOptions){.ignore_power_taps = false};
    app.toast = (Toast){.visible = false};
    app.powered_off = false;
    app.wheel_lock = (WheelLock){0};
    app.saying_goodbye = false;
    app.goodbye_text = GOODBYE_TEXT;
    low_battery_init(&app.low_battery);
    app.battery_check_ms = now_ms;
    app.splash = (Fade){.active = false};
    app.now_ms = now_ms;
    CardFilesReport files = card_files_prepare();
    battery_log_start(now_ms);
    settings_store_load(&app.settings);
    hal_lang_load(app.settings.settings.language == LANG_ITALIAN);
    if (power_on) {
        bluetooth_manager_init(now_ms);
        app.jack = HAL_AUDIO_JACK_NONE;
        app.started_ms = now_ms;
        app.jack_settled = false;
    }
    app_theme_reset();
    start_playback();
    start_hardware(now_ms);
    start_screens(now_ms);
    report_card_files(files, now_ms);
}

void app_start(void)
{
    start_app(true);
}

void app_restart(void)
{
    start_app(false);
}

static void show_rescan_progress(uint32_t files, uint32_t tracks)
{
    static uint32_t shown_ms;
    uint32_t now_ms = hal_clock_milliseconds();
    if (files > 1 && now_ms - shown_ms < RESCAN_PROGRESS_MS) {
        return;
    }
    shown_ms = now_ms;
    static char text[48];
    StringBuilder builder = string_builder_make(text, sizeof text);
    string_builder_append_unsigned(&builder, tracks);
    string_builder_append(&builder, " tracks so far");
    app_show_notice("Scanning library", text);
}

static void show_cover_progress(uint32_t done, uint32_t total)
{
    static uint32_t shown_ms;
    uint32_t now_ms = hal_clock_milliseconds();
    if (done > 0 && done < total && now_ms - shown_ms < RESCAN_PROGRESS_MS) {
        return;
    }
    shown_ms = now_ms;
    static char text[48];
    StringBuilder builder = string_builder_make(text, sizeof text);
    string_builder_append_unsigned(&builder, done);
    string_builder_append(&builder, " of ");
    string_builder_append_unsigned(&builder, total);
    string_builder_append(&builder, " albums");
    app_show_notice("Finding covers", text);
}

void app_output_taken(void)
{
    if (bluetooth_manager_enabled()) {
        bluetooth_manager_set_enabled(false, app.now_ms);
        toast_show_icon(&app.toast, "Bluetooth Off", TOAST_ICON_BLUETOOTH, app.now_ms);
    }
}

#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)

static void follow_outputs(uint32_t now_ms)
{
    static const char *const EVENT_TEXT[] = {NULL, "Bluetooth Connected", "Bluetooth Disconnected",
                                             "Not Connected"};
    HalAudioJack jack = hal_audio_jack();
    app.jack_settled = app.jack_settled || now_ms - app.started_ms >= JACK_SETTLE_MS;
    if (app.jack_settled) {
        if (jack != HAL_AUDIO_JACK_NONE && app.jack == HAL_AUDIO_JACK_NONE) app_output_taken();
        app.jack = jack;
    }
    bool playing = app.player.state == PLAYER_PLAYING;
    BluetoothRemote remote = bluetooth_manager_take_remote();
    if (remote == BLUETOOTH_REMOTE_TOGGLE) {
        if (now_ms - remote_toggle_ms < REMOTE_TOGGLE_GAP_MS) remote = BLUETOOTH_REMOTE_NONE;
        else remote_toggle_ms = now_ms;
    }
    if ((remote == BLUETOOTH_REMOTE_NEXT || remote == BLUETOOTH_REMOTE_PREVIOUS) &&
        top_screen() == &app.screens.quiz.screen) {
        remote = BLUETOOTH_REMOTE_NONE;
    }
    if (remote >= BLUETOOTH_REMOTE_VOLUME_UP) {
        player_change_volume(&app.player, remote == BLUETOOTH_REMOTE_VOLUME_UP ? HEADPHONE_VOLUME_STEPS
                                                                               : -HEADPHONE_VOLUME_STEPS);
        show_volume(now_ms);
    } else {
        run_command((NowPlayingCommand)remote);
    }
    if (playing && remote == BLUETOOTH_REMOTE_TOGGLE) {
        app.player.pause_timed = true;
        app.player.paused_since_ms = now_ms - PAUSE_RELEASE_MS;
    }
    BluetoothEvent event = bluetooth_manager_take_event();
    if (event != BLUETOOTH_EVENT_NONE) {
        toast_show_icon(&app.toast, EVENT_TEXT[event],
                        event == BLUETOOTH_EVENT_FAILED ? TOAST_ICON_NONE : TOAST_ICON_BLUETOOTH, now_ms);
    }
}
#endif

static void explain_refusals(uint32_t now_ms)
{
    static char text[48];
    uint32_t count = app.player.refusal_count;
    bool fresh = count > app.shown_refusals;
    app.shown_refusals = count;
    if (fresh) {
        if (app.player.refusal.problem == HAL_AUDIO_PROBLEM_NO_HEADPHONES) {
            toast_show_icon(&app.toast, "Connect Headphones", TOAST_ICON_HEADPHONES, now_ms);
            return;
        }
        player_refusal_text(app.player.refusal, text, sizeof text);
        toast_show(&app.toast, text, now_ms);
    }
}

static void run_rescan(void)
{
    app_release_audio();
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    if (app.screens.scratch.screen != NULL && screen_stack_depth(&app.stack) > 0 &&
        top_screen() == app.screens.scratch.screen) {
        screen_stack_apply(&app.stack, screen_action_pop(), hal_clock_milliseconds());
        use_screen_key_behaviors();
    }
    app.screens.scratch.module = NULL;
    app.screens.scratch.screen = NULL;
#endif
    app_show_notice("Scanning library", "Starting...");
    cover_cache_close(&app.covers);
    library_store_close(&app.library);
    RescanProgress progress = {show_rescan_progress, show_cover_progress};
    RescanOutcome outcome = library_rescan_run(progress);
    search_screen_forget();
    static char message[48];
    const char *text = library_rescan_message(outcome, message, sizeof message);
    if (outcome.result == SCAN_OK) {
        music_check_remember(music_check_fingerprint());
        app_restart();
    } else {
        library_store_open(&app.library);
        cover_cache_open(&app.covers, &app.library.library);
    }
    app_wake();
    toast_show_icon(&app.toast, text, outcome.result == SCAN_OK ? TOAST_ICON_CHECK : TOAST_ICON_NONE,
                    hal_clock_milliseconds());
}

void app_release_audio(void)
{
    spoken_store_flush(&app.spoken, player_status(&app.player), hal_clock_milliseconds());
    player_release_output(&app.player);
}

void app_remember_dac_volume(uint8_t level)
{
    app.settings.settings.dac_volume = level;
    settings_store_save(&app.settings);
}

void app_request_rescan(void)
{
    app.rescan_requested = true;
}

void app_request_rescan_if_music_changed(void)
{
    app.music_check_requested = true;
}

void app_step(void)
{
    if (app.powered_off) {
        return;
    }
    if (app.music_check_requested) {
        app.music_check_requested = false;
        ratings_index_reset();
        bool changed = hal_system_restart_pending();
        if (!changed) {
            app_show_notice("Music", "Checking for changes...");
            changed = !music_check_unchanged() || !library_store_open(&app.library);
        }
        if (!changed) {
            music_check_note_firmware();
        }
        app.rescan_requested |= changed;
    }
    if (app.rescan_requested) {
        app.rescan_requested = false;
        run_rescan();
        return;
    }
    uint32_t started_us = hal_clock_microseconds();
    uint32_t now_ms = hal_clock_milliseconds();
    app.now_ms = now_ms;
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    hal_audio_set_scratch_bed(in_scratch());
    hal_scratch_set_live(app.power.display_on && !app.wheel_lock.active);
#endif
    hal_audio_service();
    wheel_lock_update(&app.wheel_lock, now_ms);
    hal_bluetooth_service();
    bluetooth_manager_update(now_ms);
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    follow_outputs(now_ms);
#endif
    if (idle_timer_due(&bluetooth_idle,
                       bluetooth_manager_enabled() && !bluetooth_manager_linked() &&
                           !(app.display_on && bluetooth_manager_pairing_on()),
                       app.woke_ms, now_ms,
                       settings_bluetooth_off_ms(&app.settings.settings))) {
        app_output_taken();
    }
    read_input();
    key_tracker_update(&app.keys, now_ms);
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    const KeyState *power = &app.keys.states[KEY_POWER];
    if (power->held && power->long_press_sent && now_ms - power->pressed_at_ms >= POWER_OFF_HOLD_MS &&
        !app.saying_goodbye && !app.powered_off) {
        shut_down(GOODBYE_TEXT);
    }
#endif
    if (fade_running()) {
        drain_key_events();
    } else {
        dispatch_key_events(now_ms);
    }
    if (app.saying_goodbye && fade_finished(&app.goodbye, now_ms)) {
        finish_shut_down();
    }
    if (!app.powered_off) {
        player_update(&app.player, now_ms);
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
        player_release_when_paused(&app.player, now_ms, in_scratch() ? 0 : PAUSE_RELEASE_MS);
#else
        player_release_when_paused(&app.player, now_ms, PAUSE_RELEASE_MS);
#endif
        spoken_store_follow(&app.spoken, player_status(&app.player), now_ms);
        explain_refusals(now_ms);
        update_power(now_ms);
        update_dim(now_ms);
        uint32_t wait_ms = settings_now_playing_return_ms(&app.settings.settings);
        if (wait_ms > 0 && app.display_on && !app.wheel_lock.active && top_screen()->idle_returns &&
            !slide_running() && now_ms - app.power.last_activity_ms >= wait_ms && may_show_now_playing() &&
            screen_stack_apply(&app.stack, push_now_playing(), now_ms)) {
            use_screen_key_behaviors();
        }
    }
    if (app.powered_off) {
        return;
    }
    if (!app.display_on) {
        use_wanted_clock();
    }
    battery_log_update(now_ms, (BatteryLogState){
        .screen_on = app.display_on,
        .playback = (uint8_t)app.player.state,
        .bluetooth = (uint8_t)(bluetooth_manager_enabled() + bluetooth_manager_linked())});
    toast_update(&app.toast, now_ms);
    update_screen(now_ms);
    bool fast = fade_running() || slide_running() || top_screen() == &app.screens.cover_flow.screen;
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    fast = fast || top_screen() == app.screens.scratch.screen;
#endif
#ifdef ECHO_BOARD_NEO
    if (app.display_on && !app.light_after_frame && !deadline_reached(now_ms, next_frame_ms)) {
        return;
    }
    next_frame_ms = now_ms + (fast ? FRAME_MS : CALM_FRAME_MS);
#endif
    if (app.display_on && (fast || frame_wanted(now_ms))) {
        label_scrolled = false;
        render_frame();
        app.moving = label_scrolled;
        app.drawn_ms = now_ms;
        light_after_first_frame();
    }
    frame_stats_record(&app.frame_stats, hal_clock_microseconds() - started_us);
}

void app_show_notice(const char *title, const char *message)
{
    app_show_notice_icon(title, message, MESSAGE_ICON_NONE);
}

void app_show_notice_icon(const char *title, const char *message, MessageIcon icon)
{
    MessageConfig config = {.title = title, .message = message, .theme = &APP_THEME, .icon = icon};
    Screen *screen = message_screen_init(&app.notice, config);
    if (!app.display_on) {
        set_display(true);
    }
    render((FrameDrawer){.draw = draw_notice, .context = screen}, false);
    light_after_first_frame();
}

void app_show_splash(void)
{
    boot_image_open();
    app.now_ms = hal_clock_milliseconds();
    fade_start(&app.splash, app.now_ms, SPLASH_TIMING);
}

void app_wake(void)
{
    power_policy_wake(&app.power, hal_clock_milliseconds());
}

void app_drop_key_release(Key key)
{
    app.keys.states[key].held = false;
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    chord_keys = (uint8_t)(chord_keys & ~(1u << key));
#endif
}

void app_drop_key_presses(void)
{
    HalKeyTransition transition;
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    volume_pending = false;
#endif
    while (hal_input_next_transition(&transition)) {
        if (!transition.pressed) app_drop_key_release(transition.key);
    }
}

const FrameStats *app_frame_stats(void)
{
    return &app.frame_stats;
}

const char *app_screen_title(void)
{
    if (app.wheel_lock.active) return "Locked";
    return top_screen()->title;
}

int app_screen_depth(void)
{
    return screen_stack_depth(&app.stack);
}

void app_stop(void)
{
    if (!app.powered_off) {
        save_session();
    }
}

PlayerStatus app_player_status(void)
{
    return player_status(&app.player);
}

const char *app_toast_text(void)
{
    return app.toast.visible ? app.toast.text : NULL;
}

const char *app_diagnostics_value(int index)
{
    const MenuItem *item = &app.screens.diagnostics_items[index];
    return item->value != NULL ? item->value(item->context) : NULL;
}

bool app_now_playing_controls_shown(void)
{
    const NowPlayingScreen *now_playing = &app.screens.now_playing;
    return now_playing->controls_active && app.now_ms < now_playing->controls_active_until_ms;
}

uint16_t app_player_up_next_count(void)
{
    return app.player.up_next.count;
}

bool app_stopwatch_running(void)
{
    return app.screens.stopwatch.running;
}

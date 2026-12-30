#include "now_playing_screen.h"

#include <stddef.h>

#include "core/format.h"
#include "core/string_builder.h"
#include "gfx/image.h"
#include "ratings_store.h"
#include "settings/settings.h"
#include "ui/header.h"
#include "ui/glyphs.h"
#include "ui/icons.h"
#include "ui/label.h"
#include "ui/marquee.h"

enum {
    COVER_TOP = 30,
    COVER_GAP = 12,
    TITLE_TOP = 28,
    ARTIST_TOP = 50,
    ALBUM_TOP = 70,
    TEXT_LINE_HEIGHT = 22,
    FORMAT_TOP = 97,
    DETAIL_TOP = 116,
    MODES_TOP = 131,
    SMALL_LINE_HEIGHT = 16,
    CODEC_PADDING = 4,
    CODEC_GAP = 7,
    OUTLINE = 1,
    PROGRESS_TOP = 148,
    PROGRESS_HEIGHT = 3,
    TIMES_TOP = 153,
    TIME_CAPACITY = 16,
    BADGE_SIZE = 40,
    BADGE_ICON_SIZE = 18,
    STATUS_CAPACITY = 64,
    BITRATE_CAPACITY = 24,
    RATE_CAPACITY = 16,
    PORTRAIT_COVER_SIZE = 112,
    PORTRAIT_COVER_TOP = 28,
    PORTRAIT_TITLE_TOP = 146,
    PORTRAIT_ARTIST_TOP = 170,
    PORTRAIT_ALBUM_TOP = 192,
    PORTRAIT_FORMAT_TOP = 216,
    PORTRAIT_DETAIL_TOP = 236,
    PORTRAIT_MODES_TOP = 258,
    PORTRAIT_PROGRESS_TOP = 288,
    PORTRAIT_TIMES_TOP = 296,
    IPOD_COVER_LEFT = 58,
    IPOD_COVER_WIDTH = 124,
    IPOD_COVER_TOP = 30,
    IPOD_COVER_SIZE = COVER_FULL_SIZE,
    IPOD_COVER_DROP = 9,
    IPOD_COVER_RISE = 7,
    IPOD_REFLECTION = 22,
    IPOD_MODE_WIDTH = 20,
    IPOD_MODE_GAP = 6,
    IPOD_MODE_MARGIN = 11,
    IPOD_TITLE_TOP = 180,
    IPOD_COUNT_TOP = 244,
    IPOD_BAR_GAP = 14,
    IPOD_BAR_TOP = 279,
    IPOD_BAR_HEIGHT = 17,
    IPOD_BAR_MIRROR = 10,
    IPOD_TIMES_TOP = 285,
    IPOD_HOUR_MS = 3600000,
    IPOD_LINE_STEP = 20,
    VOLUME_GAP = 7,
    VOLUME_HUD_HEIGHT = 34,
    MODE_CONTROL = 3,
    RATING_CONTROL = 4,
    LYRICS_CONTROL = 5,
    CONTROL_COUNT = 6,
    STAR_SIZE = 9,
    STAR_STEP = 15
};

static const uint8_t STAR_ALPHA[] = {0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x0D, 0x00, 0x00, 0x00, 0x05,
                                     0xF5, 0x00, 0x03, 0x8B, 0xDF, 0xDB, 0x83, 0x08, 0xFF, 0xFF, 0xF8,
                                     0x00, 0x08, 0xFF, 0xF8, 0x00, 0x00, 0x9F, 0xDF, 0x90, 0x00, 0x0C,
                                     0x70, 0x7C, 0x00, 0x01, 0x20, 0x00, 0x21, 0x00};
static const GlyphMask GLYPH_STAR = {STAR_SIZE, STAR_SIZE, STAR_ALPHA};

static inline bool theme_is_portrait(const Theme *theme)
{
#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
    (void)theme;
    return true;
#else
    return theme->metrics.screen_height > theme->metrics.screen_width;
#endif
}

static const char NOTHING_PLAYING[] = "Nothing playing";

static NowPlayingCommand by_gesture(KeyGesture gesture, NowPlayingCommand press,
                                    NowPlayingCommand hold)
{
    switch (gesture) {
    case KEY_GESTURE_PRESS:
        return press;
    case KEY_GESTURE_LONG_PRESS:
        return hold;
    case KEY_GESTURE_REPEAT:
        return NOW_PLAYING_NONE;
    }
    return NOW_PLAYING_NONE;
}

uint32_t now_playing_scrub_target(uint32_t position_ms, uint32_t duration_ms, int32_t delta_ms)
{
    int64_t target = (int64_t)position_ms + delta_ms;
    if (target < 0) {
        return 0;
    }
    return target > duration_ms ? duration_ms : (uint32_t)target;
}

static NowPlayingCommand scrub_command_for(KeyEvent event)
{
    bool held = event.gesture != KEY_GESTURE_PRESS;
    switch (event.key) {
    case KEY_WHEEL_DOWN:
    case KEY_VOLUME_UP:
        return held ? NOW_PLAYING_SCRUB_FORWARD_FAST : NOW_PLAYING_SCRUB_FORWARD;
    case KEY_WHEEL_UP:
    case KEY_VOLUME_DOWN:
        return held ? NOW_PLAYING_SCRUB_BACK_FAST : NOW_PLAYING_SCRUB_BACK;
    case KEY_PLAY:
        return by_gesture(event.gesture, NOW_PLAYING_SCRUB_COMMIT, NOW_PLAYING_NONE);
    case KEY_BACK:
        return by_gesture(event.gesture, NOW_PLAYING_SCRUB_CANCEL, NOW_PLAYING_HOME);
    case KEY_MENU:
    case KEY_POWER:
        return NOW_PLAYING_NONE;
    }
    return NOW_PLAYING_NONE;
}

NowPlayingCommand now_playing_command_for(KeyEvent event, bool scrubbing)
{
    if (scrubbing) {
        return scrub_command_for(event);
    }
    switch (event.key) {
    case KEY_WHEEL_DOWN:
    case KEY_VOLUME_UP:
        return by_gesture(event.gesture, NOW_PLAYING_VOLUME_UP, NOW_PLAYING_NEXT);
    case KEY_WHEEL_UP:
    case KEY_VOLUME_DOWN:
        return by_gesture(event.gesture, NOW_PLAYING_VOLUME_DOWN, NOW_PLAYING_PREVIOUS);
    case KEY_PLAY:
        return by_gesture(event.gesture, NOW_PLAYING_TOGGLE_PAUSE, NOW_PLAYING_SCRUB_START);
    case KEY_BACK:
        return by_gesture(event.gesture, NOW_PLAYING_LEAVE, NOW_PLAYING_HOME);
    case KEY_MENU:
        return by_gesture(event.gesture, NOW_PLAYING_UP_NEXT, NOW_PLAYING_NONE);
    case KEY_POWER:
        return NOW_PLAYING_NONE;
    }
    return NOW_PLAYING_NONE;
}

int now_playing_progress_width(uint32_t position_ms, uint32_t duration_ms, int width)
{
    if (duration_ms == 0) {
        return 0;
    }
    if (position_ms >= duration_ms) {
        return width;
    }
    return (int)((uint64_t)position_ms * (uint64_t)width / duration_ms);
}

NowPlayingFeedback now_playing_feedback_for(NowPlayingCommand command, PlayerState after)
{
    switch (command) {
    case NOW_PLAYING_VOLUME_UP:
    case NOW_PLAYING_VOLUME_DOWN:
        return NOW_PLAYING_FEEDBACK_VOLUME;
    case NOW_PLAYING_NEXT:
        return NOW_PLAYING_FEEDBACK_NEXT;
    case NOW_PLAYING_PREVIOUS:
        return NOW_PLAYING_FEEDBACK_PREVIOUS;
    case NOW_PLAYING_TOGGLE_PAUSE:
        return after == PLAYER_PAUSED ? NOW_PLAYING_FEEDBACK_PAUSE : NOW_PLAYING_FEEDBACK_PLAY;
    default:
        return NOW_PLAYING_FEEDBACK_NONE;
    }
}

bool now_playing_feedback_visible(NowPlayingFeedback feedback, uint32_t started_ms, uint32_t now_ms)
{
    if (feedback == NOW_PLAYING_FEEDBACK_NONE) {
        return false;
    }
    uint32_t duration = feedback == NOW_PLAYING_FEEDBACK_VOLUME ? NOW_PLAYING_VOLUME_FEEDBACK_MS
                                                                : NOW_PLAYING_BADGE_MS;
    return now_ms - started_ms < duration;
}

int now_playing_volume_width(uint8_t volume, int width)
{
    uint8_t level = volume < SETTINGS_VOLUME_MAX ? volume : SETTINGS_VOLUME_MAX;
    return level * width / SETTINGS_VOLUME_MAX;
}

static void move_scrub(NowPlayingScreen *now_playing, int32_t delta_ms)
{
    now_playing->scrub_position_ms = now_playing_scrub_target(
        now_playing->scrub_position_ms, now_playing->status.duration_ms, delta_ms);
}

static void start_scrub(NowPlayingScreen *now_playing)
{
    now_playing->scrubbing = now_playing->status.has_track && now_playing->status.duration_ms > 0;
    now_playing->feedback = NOW_PLAYING_FEEDBACK_NONE;
    now_playing->volume_mode = false;
    now_playing->scrub_position_ms = now_playing->status.position_ms;
    now_playing->scrub_commit_ms = 0;
}

static void commit_scrub(NowPlayingScreen *now_playing)
{
    player_seek(now_playing->config.player, now_playing->scrub_position_ms);
    now_playing->scrubbing = false;
    now_playing->scrub_commit_ms = 0;
}

static ScreenAction run_scrub_command(NowPlayingScreen *now_playing, NowPlayingCommand command)
{
    switch (command) {
    case NOW_PLAYING_SCRUB_START:
        start_scrub(now_playing);
        break;
    case NOW_PLAYING_SCRUB_FORWARD:
        move_scrub(now_playing, NOW_PLAYING_SCRUB_STEP_MS);
        break;
    case NOW_PLAYING_SCRUB_FORWARD_FAST:
        move_scrub(now_playing, NOW_PLAYING_SCRUB_FAST_STEP_MS);
        break;
    case NOW_PLAYING_SCRUB_BACK:
        move_scrub(now_playing, -NOW_PLAYING_SCRUB_STEP_MS);
        break;
    case NOW_PLAYING_SCRUB_BACK_FAST:
        move_scrub(now_playing, -NOW_PLAYING_SCRUB_FAST_STEP_MS);
        break;
    case NOW_PLAYING_SCRUB_COMMIT:
        commit_scrub(now_playing);
        break;
    default:
        now_playing->scrubbing = false;
        break;
    }
    return screen_action_none();
}

static ScreenAction run_command(NowPlayingScreen *now_playing, NowPlayingCommand command)
{
    Player *player = now_playing->config.player;
    switch (command) {
    case NOW_PLAYING_TOGGLE_PAUSE:
        player_toggle_pause(player);
        break;
    case NOW_PLAYING_NEXT:
        player_skip(player, 1);
        break;
    case NOW_PLAYING_PREVIOUS:
        player_skip(player, -1);
        break;
    case NOW_PLAYING_VOLUME_UP:
        player_change_volume(player, 1);
        break;
    case NOW_PLAYING_VOLUME_DOWN:
        player_change_volume(player, -1);
        break;
    case NOW_PLAYING_LEAVE:
        return screen_action_pop();
    case NOW_PLAYING_UP_NEXT:
        return now_playing->config.up_next != NULL ? screen_action_push(now_playing->config.up_next)
                                                   : screen_action_none();
    case NOW_PLAYING_HOME:
        now_playing->scrubbing = false;
        return screen_action_pop_to_root();
    case NOW_PLAYING_SCRUB_START:
    case NOW_PLAYING_SCRUB_FORWARD:
    case NOW_PLAYING_SCRUB_FORWARD_FAST:
    case NOW_PLAYING_SCRUB_BACK:
    case NOW_PLAYING_SCRUB_BACK_FAST:
    case NOW_PLAYING_SCRUB_COMMIT:
    case NOW_PLAYING_SCRUB_CANCEL:
        return run_scrub_command(now_playing, command);
    case NOW_PLAYING_NONE:
        break;
    }
    return screen_action_none();
}

static void load_texts(NowPlayingScreen *now_playing, uint16_t track_index)
{
    const Library *library = now_playing->config.library;
    LibraryTrack track;
    LibraryAlbum album;
    LibraryGroup artist;
    now_playing->title[0] = '\0';
    now_playing->artist[0] = '\0';
    now_playing->album[0] = '\0';
    if (!library_read_track(library, track_index, &track)) {
        return;
    }
    library_read_string(library, track.title, now_playing->title, NOW_PLAYING_TEXT_CAPACITY);
    if (library_read_group(library, LIBRARY_ARTISTS, track.artist, &artist)) {
        library_read_string(library, artist.name, now_playing->artist, NOW_PLAYING_TEXT_CAPACITY);
    }
    now_playing->album_index = track.album;
    if (library_read_album(library, track.album, &album)) {
        library_read_string(library, album.title, now_playing->album, NOW_PLAYING_TEXT_CAPACITY);
    }
}

static void refresh(NowPlayingScreen *now_playing, uint32_t now_ms)
{
    now_playing->now_ms = now_ms;
    now_playing->status = player_status(now_playing->config.player);
    bool changed = !now_playing->has_text || now_playing->text_track != now_playing->status.track;
    if (now_playing->scrubbing && (!now_playing->status.has_track || changed)) {
        now_playing->scrubbing = false;
    }
    if (now_playing->status.has_track && changed) {
        load_texts(now_playing, now_playing->status.track);
        now_playing->rating_key = ratings_track_key(now_playing->config.library, now_playing->status.track);
        now_playing->rating = ratings_store_get(now_playing->rating_key);
        now_playing->rating_mode = false;
        now_playing->has_text = true;
        now_playing->text_track = now_playing->status.track;
        now_playing->text_changed_ms = now_ms;
    }
}

void now_playing_show_volume(NowPlayingScreen *now_playing, uint32_t now_ms)
{
    now_playing->scrubbing = false;
    now_playing->scrub_commit_ms = 0;
    now_playing->feedback = NOW_PLAYING_FEEDBACK_VOLUME;
    now_playing->feedback_started_ms = now_ms;
    refresh(now_playing, now_ms);
}

#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
static const int32_t OK_GRACE_MS = NOW_PLAYING_OK_DELAY_MS;
#else
static const int32_t OK_GRACE_MS = 0;
#endif

static ScreenAction wheel_scrub(NowPlayingScreen *now_playing, KeyEvent event, uint32_t now_ms)
{
    if (!now_playing->scrubbing) {
        start_scrub(now_playing);
    } else if (now_ms - now_playing->wheel_ms < NOW_PLAYING_SCRUB_FAST_GAP_MS) {
        event.gesture = KEY_GESTURE_REPEAT;
    }
    now_playing->wheel_ms = now_ms;
    run_scrub_command(now_playing, now_playing_command_for(event, true));
    now_playing->scrub_commit_ms = now_playing->scrubbing ? now_ms + NOW_PLAYING_SCRUB_IDLE_MS : 0;
    refresh(now_playing, now_ms);
    return screen_action_none();
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    NowPlayingScreen *now_playing = context;
    refresh(now_playing, now_ms);
    const Theme *theme = now_playing->config.theme;
    bool is_portrait = theme_is_portrait(theme);
    bool controls_visible =
        now_playing->controls_active && (now_ms < now_playing->controls_active_until_ms);
    bool wheel = event.key == KEY_WHEEL_DOWN || event.key == KEY_WHEEL_UP;
    bool volume_key = event.key == KEY_VOLUME_UP || event.key == KEY_VOLUME_DOWN;
    if (event.key == KEY_MENU && event.gesture == KEY_GESTURE_LONG_PRESS &&
        (now_playing->rating_mode || now_playing->scrubbing || controls_visible)) {
        event = (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS};
    }
    if (now_playing->rating_mode && event.gesture != KEY_GESTURE_LONG_PRESS && !volume_key) {
        int stars = now_playing->rating + (event.key == KEY_WHEEL_DOWN) - (event.key == KEY_WHEEL_UP);
        now_playing->rating = (uint8_t)(stars < 0 ? 0 : stars > RATINGS_MAX ? RATINGS_MAX : stars);
        Player *player = now_playing->config.player;
        uint8_t rating = now_playing->rating;
        if (event.key == KEY_PLAY && ratings_store_get(now_playing->rating_key) != rating) {
            if (ratings_store_set(now_playing->rating_key, rating)) {
                ratings_index_note(now_playing->config.library, now_playing->status.track, rating);
                if (player->queue.plan.source.kind == BROWSE_RATED_TRACKS) {
                    player_set_shuffle(player, player->shuffle, player->queue.plan.seed);
                }
            } else if (now_playing->config.toast != NULL) {
                toast_show(now_playing->config.toast, "Favorites is full (1024 songs)", now_ms);
            }
        }
        if (event.key == KEY_PLAY || event.key == KEY_BACK) {
            now_playing->rating = ratings_store_get(now_playing->rating_key);
            now_playing->rating_mode = false;
        }
        now_playing->controls_active_until_ms = now_ms + NOW_PLAYING_CONTROLS_MS;
        return screen_action_none();
    }
    bool free_wheel = now_playing->scrubbing ? now_playing->scrub_commit_ms != 0
                                             : !controls_visible && !now_playing->volume_mode;
    if (is_portrait && wheel && free_wheel) {
        return wheel_scrub(now_playing, event, now_ms);
    }

    if (is_portrait && !now_playing->scrubbing) {

        if (event.key == KEY_BACK && event.gesture == KEY_GESTURE_PRESS && controls_visible) {
            now_playing->controls_active = false;
            refresh(now_playing, now_ms);
            return screen_action_none();
        }
        if (event.key == KEY_VOLUME_UP || event.key == KEY_VOLUME_DOWN) {
            player_change_volume(now_playing->config.player, event.key == KEY_VOLUME_UP ? 1 : -1);
            now_playing_show_volume(now_playing, now_ms);
            return screen_action_none();
        }
        bool tap = event.key == KEY_PLAY && event.gesture == KEY_GESTURE_PRESS;
        bool open = (event.key == KEY_MENU && event.gesture == KEY_GESTURE_LONG_PRESS) ||
                    (tap && !controls_visible);
        if (wheel || open) {
            int step = event.key == KEY_WHEEL_DOWN ? 1 : event.key == KEY_WHEEL_UP ? -1 : 0;
            if (!wheel) {
                now_playing->selected_button = 1;
            }
            if (tap) {
                player_toggle_pause(now_playing->config.player);
            }
            now_playing->controls_active = true;
            now_playing->selected_button =
                (uint8_t)((now_playing->selected_button + CONTROL_COUNT + step) % CONTROL_COUNT);
            now_playing->controls_active_until_ms = now_ms + NOW_PLAYING_CONTROLS_MS;
            refresh(now_playing, now_ms);
            return screen_action_none();
        }

        if (event.key == KEY_PLAY) {
            if (event.gesture == KEY_GESTURE_LONG_PRESS) {
                start_scrub(now_playing);
                refresh(now_playing, now_ms);
                return screen_action_none();
            }
            {
                switch (now_playing->selected_button) {
                case 0:
                    player_skip(now_playing->config.player, -1);
                    now_playing->feedback = NOW_PLAYING_FEEDBACK_PREVIOUS;
                    now_playing->feedback_started_ms = now_ms;
                    break;
                case 1:
                    player_toggle_pause(now_playing->config.player);
                    break;
                case 2:
                    player_skip(now_playing->config.player, 1);
                    now_playing->feedback = NOW_PLAYING_FEEDBACK_NEXT;
                    now_playing->feedback_started_ms = now_ms;
                    break;
                case MODE_CONTROL: {
                    RepeatMode repeat = now_playing->status.repeat == REPEAT_ALL ? REPEAT_ONE
                        : now_playing->status.repeat == REPEAT_OFF &&
                          now_playing->status.shuffle != SHUFFLE_OFF ? REPEAT_ALL : REPEAT_OFF;
                    bool shuffle = now_playing->status.shuffle == SHUFFLE_OFF &&
                                   now_playing->status.repeat == REPEAT_OFF;
                    player_set_shuffle(now_playing->config.player,
                                       shuffle ? SHUFFLE_SONGS : SHUFFLE_OFF, now_ms);
                    player_set_repeat(now_playing->config.player, repeat);
                    break;
                }
                case RATING_CONTROL:
                    now_playing->rating_mode = true;
                    break;
                case LYRICS_CONTROL:
                    if (now_playing->config.lyrics != NULL) {
                        return screen_action_push(now_playing->config.lyrics);
                    }
                    break;
                default:
                    break;
                }
                now_playing->controls_active_until_ms = now_ms + NOW_PLAYING_CONTROLS_MS;
                refresh(now_playing, now_ms);
                return screen_action_none();
            }
        }
    }

    NowPlayingCommand command = now_playing_command_for(event, now_playing->scrubbing);
    ScreenAction action = run_command(now_playing, command);
    if (command == NOW_PLAYING_SCRUB_COMMIT || command == NOW_PLAYING_SCRUB_CANCEL) {
        now_playing->controls_active_until_ms = now_ms + NOW_PLAYING_CONTROLS_MS;
        now_playing->scrub_commit_ms = 0;
    }
    refresh(now_playing, now_ms);
    NowPlayingFeedback feedback = now_playing_feedback_for(command, now_playing->status.state);
    if (feedback != NOW_PLAYING_FEEDBACK_NONE) {
        now_playing->feedback = feedback;
        now_playing->feedback_started_ms = now_ms;
    }
    return action;
}

static void enter(void *context, uint32_t now_ms)
{
    NowPlayingScreen *now_playing = context;
    now_playing->has_text = false;
    now_playing->scrubbing = false;
    now_playing->controls_active = false;
    now_playing->volume_mode = false;
    now_playing->rating_mode = false;
    now_playing->controls_active_until_ms = 0;
    now_playing->feedback = NOW_PLAYING_FEEDBACK_NONE;
    refresh(now_playing, now_ms);
}

static bool showing(const NowPlayingScreen *now_playing, NowPlayingFeedback feedback)
{
    return now_playing->feedback == feedback &&
           now_playing_feedback_visible(feedback, now_playing->feedback_started_ms,
                                        now_playing->now_ms);
}

static void update(void *context, uint32_t now_ms)
{
    NowPlayingScreen *now_playing = context;
    refresh(now_playing, now_ms);
    if (now_playing->scrubbing && now_playing->scrub_commit_ms != 0 &&
        (int32_t)(now_ms - now_playing->scrub_commit_ms) >= OK_GRACE_MS) {
        now_playing->scrubbing = false;
        now_playing->scrub_commit_ms = 0;
    }
    if ((now_playing->controls_active || now_playing->volume_mode) && !now_playing->rating_mode &&
        now_ms >= now_playing->controls_active_until_ms) {
        now_playing->controls_active = false;
        now_playing->volume_mode = false;
    }
    if (now_playing->config.covers != NULL && now_playing->status.has_track) {
        cover_cache_load_full(now_playing->config.covers, now_playing->album_index);
    }
}

static bool current_cover(const NowPlayingScreen *now_playing, Image *image)
{
    const CoverCache *covers = now_playing->config.covers;
    return covers != NULL && now_playing->has_text &&
           cover_cache_full(covers, now_playing->album_index, image) == COVER_LOADED;
}

static void draw_cover(const NowPlayingScreen *now_playing, Canvas *canvas)
{
    static const Color BLANK[4] = {COLOR_RGB(222, 225, 230), COLOR_RGB(222, 225, 230),
                                   COLOR_RGB(206, 210, 216), COLOR_RGB(206, 210, 216)};
    Image cover;
    if (!current_cover(now_playing, &cover)) {
        cover = (Image){BLANK, 2, 2};
    }
    image_draw_tilted(canvas, cover,
                      (Quad){IPOD_COVER_LEFT, IPOD_COVER_WIDTH, IPOD_COVER_TOP, IPOD_COVER_SIZE,
                             IPOD_COVER_TOP + IPOD_COVER_DROP,
                             IPOD_COVER_SIZE - IPOD_COVER_DROP - IPOD_COVER_RISE},
                      now_playing->config.theme->colors.background, IPOD_REFLECTION);
}

static Rect line_area(const Theme *theme, int top, int height)
{
    int padding = theme->metrics.padding;
    return (Rect){padding, top, theme->metrics.screen_width - 2 * padding, height};
}

static void draw_text_line(const NowPlayingScreen *now_playing, Canvas *canvas, Label label,
                           TextStyle style)
{
    int width = text_width(style.font, label.text);
    if (width <= label.area.width) {
        label.area.x += (label.area.width - width) / 2;
        label.area.width = width;
        label_draw(canvas, style, label);
        return;
    }
    MarqueeTiming timing = now_playing->config.theme->marquee;
    uint32_t elapsed = now_playing->now_ms - now_playing->text_changed_ms;
    int offset = marquee_offset(timing, width, label.area.width, elapsed);
    label_draw_scrolling(canvas, style, label, (Marquee){.offset = offset, .gap = timing.gap_px});
}

static void draw_track_text(const NowPlayingScreen *now_playing, Canvas *canvas)
{
    const Theme *theme = now_playing->config.theme;
    TextStyle title = {.font = theme->fonts.title, .color = theme->colors.text};
    TextStyle artist = {.font = theme->fonts.body, .color = theme->colors.text_secondary};
    const char *lines[] = {now_playing->title, now_playing->artist, now_playing->album};
    for (int line = 0; line < 3; line++) {
        Rect area = line_area(theme, IPOD_TITLE_TOP + line * IPOD_LINE_STEP, TEXT_LINE_HEIGHT);
        draw_text_line(now_playing, canvas, (Label){area, lines[line]}, line ? artist : title);
    }
}

static uint32_t shown_position(const NowPlayingScreen *now_playing)
{
    return now_playing->scrubbing ? now_playing->scrub_position_ms
                                  : now_playing->status.position_ms;
}

const BarBand IPOD_BAR_BANDS[2][6] = {
    {{1, COLOR_RGB(237, 237, 237), COLOR_RGB(237, 237, 237)},
     {7, COLOR_RGB(252, 252, 252), COLOR_RGB(232, 232, 232)},
     {7, COLOR_RGB(229, 229, 229), COLOR_RGB(238, 238, 238)},
     {1, COLOR_RGB(224, 224, 224), COLOR_RGB(224, 224, 224)},
     {1, COLOR_RGB(209, 209, 209), COLOR_RGB(209, 209, 209)},
     {IPOD_BAR_MIRROR, COLOR_RGB(248, 248, 248), COLOR_RGB(255, 255, 255)}},
    {{1, COLOR_RGB(213, 227, 245), COLOR_RGB(213, 227, 245)},
     {7, COLOR_RGB(144, 173, 225), COLOR_RGB(88, 162, 245)},
     {7, COLOR_RGB(66, 156, 241), COLOR_RGB(80, 199, 252)},
     {1, COLOR_RGB(83, 191, 229), COLOR_RGB(83, 191, 229)},
     {1, COLOR_RGB(123, 199, 227), COLOR_RGB(123, 199, 227)},
     {IPOD_BAR_MIRROR, COLOR_RGB(190, 236, 252), COLOR_RGB(255, 255, 255)}},
};

static void draw_ipod_bar(Canvas *canvas, Rect bar, int filled, bool scrubbing)
{
    Color white = COLOR_RGB(255, 255, 255);
    for (int part = 0; part < 2; part++) {
        int y = bar.y;
        for (int band = 0; band < 6; band++) {
            const BarBand *b = &IPOD_BAR_BANDS[part][band];
            canvas_fill_gradient(canvas, (Rect){bar.x, y, part ? filled : bar.width, b->rows},
                                 b->from, b->to);
            y += b->rows;
        }
    }
    glyph_draw(canvas, &GLYPH_BAR_LEFT, (Point){bar.x, bar.y}, white, white, white);
    glyph_draw(canvas, &GLYPH_BAR_RIGHT, (Point){bar.x + bar.width - 2, bar.y}, white, white, white);
    if (scrubbing) {
        glyph_draw(canvas, &GLYPH_SCRUBBER,
                   (Point){bar.x + filled - 5, bar.y + (IPOD_BAR_HEIGHT - 11) / 2},
                   COLOR_RGB(80, 88, 100), COLOR_RGB(52, 58, 68), COLOR_RGB(24, 28, 36));
    }
}

void now_playing_draw_volume_row(Canvas *canvas, Rect row, uint8_t volume)
{
    Color top = COLOR_RGB(80, 88, 100);
    Color middle = COLOR_RGB(52, 58, 68);
    Color bottom = COLOR_RGB(24, 28, 36);
    int icon_y = row.y + (IPOD_BAR_HEIGHT - GLYPH_VOLUME_LOW.height) / 2;
    int right = row.x + row.width - GLYPH_VOLUME_HIGH.width;
    glyph_draw(canvas, &GLYPH_VOLUME_LOW, (Point){row.x, icon_y}, top, middle, bottom);
    glyph_draw(canvas, &GLYPH_VOLUME_HIGH, (Point){right, icon_y}, top, middle, bottom);
    int left = row.x + GLYPH_VOLUME_LOW.width + VOLUME_GAP;
    Rect bar = {left, row.y, right - VOLUME_GAP - left, IPOD_BAR_HEIGHT};
    draw_ipod_bar(canvas, bar, now_playing_volume_width(volume, bar.width), false);
}

void now_playing_draw_volume_hud(Canvas *canvas, const Theme *theme, uint8_t volume)
{
    int width = theme->metrics.screen_width;
    int top = theme->metrics.screen_height - VOLUME_HUD_HEIGHT;
    canvas_fill_rect(canvas, (Rect){0, top, width, VOLUME_HUD_HEIGHT}, COLOR_RGB(255, 255, 255));
    canvas_fill_rect(canvas, (Rect){0, top, width, OUTLINE}, theme->colors.divider);
    int padding = theme->metrics.padding;
    now_playing_draw_volume_row(canvas, (Rect){padding, top + 7, width - 2 * padding, IPOD_BAR_HEIGHT},
                    volume);
}

static bool controls_showing(const NowPlayingScreen *now_playing)
{
    return now_playing->controls_active &&
           now_playing->now_ms < now_playing->controls_active_until_ms;
}

static bool volume_showing(const NowPlayingScreen *now_playing)
{
    bool focused = controls_showing(now_playing) && now_playing->selected_button >= RATING_CONTROL &&
                   !now_playing->rating_mode;
    return !now_playing->scrubbing && !focused &&
           (now_playing->volume_mode || showing(now_playing, NOW_PLAYING_FEEDBACK_VOLUME));
}

static void draw_right_aligned(Canvas *canvas, TextStyle style, Rect area, const char *text)
{
    int width = text_width(style.font, text);
    Rect right = {area.x + area.width - width, area.y, width, area.height};
    label_draw(canvas, style, (Label){.area = right, .text = text});
}

static void draw_times(const NowPlayingScreen *now_playing, Canvas *canvas)
{
    const Theme *theme = now_playing->config.theme;
    if (volume_showing(now_playing)) {
        Rect row = line_area(theme, IPOD_BAR_TOP, IPOD_BAR_HEIGHT);
        now_playing_draw_volume_row(canvas, row, now_playing->status.volume);
        return;
    }
    uint32_t position_ms = shown_position(now_playing);
    uint32_t duration_ms = now_playing->status.duration_ms;
    uint32_t remaining_ms = duration_ms > position_ms ? duration_ms - position_ms : 0;
    char elapsed[TIME_CAPACITY];
    char remaining[TIME_CAPACITY] = "-";
    format_duration(position_ms, elapsed, sizeof elapsed);
    format_duration(remaining_ms, remaining + 1, sizeof remaining - 1);
    Rect area = line_area(theme, IPOD_TIMES_TOP, SMALL_LINE_HEIGHT);
    TextStyle style = {.font = theme->fonts.small, .color = theme->colors.text};
    if (duration_ms < IPOD_HOUR_MS) {
        style.font = theme->fonts.title;
        area.y -= 3;
    }
    int left = area.x + text_width(style.font, elapsed) + IPOD_BAR_GAP;
    int right = area.x + area.width - text_width(style.font, remaining) - IPOD_BAR_GAP;
    Rect bar = {left, IPOD_BAR_TOP, right - left, IPOD_BAR_HEIGHT};
    draw_ipod_bar(canvas, bar, now_playing_progress_width(position_ms, duration_ms, bar.width),
                  now_playing->scrubbing);
    label_draw(canvas, style, (Label){.area = area, .text = elapsed});
    draw_right_aligned(canvas, style, area, remaining);
}

static void draw_stars(Canvas *canvas, int x, int y, int step, uint8_t stars, bool dots, Color color)
{
    for (int star = 0; star < (dots ? RATINGS_MAX : stars); star++, x += step) {
        if (star < stars) {
            glyph_draw(canvas, &GLYPH_STAR, (Point){x, y}, color, color, color);
        } else {
            canvas_fill_rect(canvas, (Rect){x + 3, y + 4, 3, 3}, color);
        }
    }
}

static void draw_details(const NowPlayingScreen *now_playing, Canvas *canvas)
{
    const Theme *theme = now_playing->config.theme;
    const PlayerStatus *status = &now_playing->status;
    bool active = controls_showing(now_playing);
    bool seeking = (now_playing->scrubbing && now_playing->scrub_commit_ms == 0) ||
                   (active && now_playing->selected_button == LYRICS_CONTROL);
    TextStyle hint = {.font = theme->fonts.title, .color = theme->colors.text};
    char count[STATUS_CAPACITY];
    StringBuilder builder = string_builder_make(count, sizeof count);
    if (seeking) {
        hint = (TextStyle){.font = theme->fonts.small, .color = theme->colors.text_secondary};
        string_builder_append(&builder, now_playing->scrubbing ? "Wheel: Seek | OK: Jump" : "OK: Show lyrics");
    } else if (!active && !now_playing->volume_mode && status->place.total > 0) {
        string_builder_append_unsigned(&builder, status->place.number);
        string_builder_append(&builder, " of ");
        string_builder_append_unsigned(&builder, status->place.total);
    }
    Color grey = COLOR_RGB(40, 42, 46);
    if (now_playing->rating_mode || (active && now_playing->selected_button == RATING_CONTROL)) {
        int left = (theme->metrics.screen_width - STAR_STEP * (RATINGS_MAX - 1) - STAR_SIZE) / 2;
        draw_stars(canvas, left, IPOD_COUNT_TOP + 5, STAR_STEP, now_playing->rating, true,
                   now_playing->rating_mode ? theme->colors.selection_background : grey);
        builder = string_builder_make(count, sizeof count);
        string_builder_append(&builder, now_playing->rating_mode ? "Wheel: Rate | OK: Save" : "OK: Rate song");
        hint = (TextStyle){.font = theme->fonts.small, .color = theme->colors.text_secondary};
        label_draw(canvas, hint, (Label){label_centered_area(hint.font, line_area(theme, 258, 16), count), count});
    } else {
        Rect area = label_centered_area(hint.font, line_area(theme, IPOD_COUNT_TOP, 20), count);
        label_draw(canvas, hint, (Label){area, count});
        draw_stars(canvas, IPOD_MODE_MARGIN, IPOD_COVER_TOP, STAR_SIZE, now_playing->rating, false, grey);
    }
    Point at = {theme->metrics.screen_width - IPOD_MODE_MARGIN - IPOD_MODE_WIDTH, IPOD_COVER_TOP};
    if (status->repeat != REPEAT_OFF) {
        glyph_draw(canvas,
                   status->repeat == REPEAT_ONE ? &GLYPH_MODE_REPEAT_ONE : &GLYPH_MODE_REPEAT, at,
                   grey, grey, grey);
        at.x -= IPOD_MODE_WIDTH + IPOD_MODE_GAP;
    }
    if (status->shuffle != SHUFFLE_OFF) {
        glyph_draw(canvas, &GLYPH_MODE_SHUFFLE, at, grey, grey, grey);
    }
}

static void draw_badge_icon(Canvas *canvas, NowPlayingFeedback feedback, Rect area, Color color)
{
    switch (feedback) {
    case NOW_PLAYING_FEEDBACK_NEXT:
        icon_draw_next(canvas, area, color);
        return;
    case NOW_PLAYING_FEEDBACK_PREVIOUS:
        icon_draw_previous(canvas, area, color);
        return;
    case NOW_PLAYING_FEEDBACK_PAUSE:
        icon_draw_pause(canvas, area, color);
        return;
    case NOW_PLAYING_FEEDBACK_PLAY:
        icon_draw_play(canvas, area, color);
        return;
    default:
        return;
    }
}

static void draw_badge(const NowPlayingScreen *now_playing, Canvas *canvas)
{
    NowPlayingFeedback feedback = now_playing->feedback;
    if (feedback == NOW_PLAYING_FEEDBACK_VOLUME || !showing(now_playing, feedback)) {
        return;
    }
    const Theme *theme = now_playing->config.theme;
    int center_x = theme->metrics.screen_width / 2;
    int center_y = IPOD_COVER_TOP + IPOD_COVER_SIZE / 2;
    Rect badge = {center_x - BADGE_SIZE / 2, center_y - BADGE_SIZE / 2, BADGE_SIZE, BADGE_SIZE};
    Rect icon = {center_x - BADGE_ICON_SIZE / 2, center_y - BADGE_ICON_SIZE / 2, BADGE_ICON_SIZE,
                 BADGE_ICON_SIZE};
    canvas_fill_rect(canvas, badge, theme->colors.background);
    draw_badge_icon(canvas, feedback, icon, theme->colors.text);
}

static void draw_nothing_playing(const Theme *theme, Canvas *canvas)
{
    TextStyle style = {.font = theme->fonts.body, .color = theme->colors.text_secondary};
    Rect content = theme_content_area(theme);
    Rect area = label_centered_area(style.font, content, NOTHING_PLAYING);
    label_draw(canvas, style, (Label){.area = area, .text = NOTHING_PLAYING});
}

static void draw_rounded_pill(Canvas *canvas, Rect r, Color fill, Color border, Color top_shine)
{
    static const int8_t PARTS[][5] = {
        {3, 0, -6, 0, 0}, {0, 3, 3, -6, 0}, {-3, 3, 3, -6, 0},
        {2, 1, -4, 1, 0}, {1, 2, -2, 1, 0}, {1, -3, -2, 1, 0}, {2, -2, -4, 1, 0},
        {2, 0, -4, 1, 2}, {1, 1, 1, 1, 2}, {-2, 1, 1, 1, 2},
        {2, -1, -4, 1, 1}, {1, -2, 1, 1, 1}, {-2, -2, 1, 1, 1},
        {0, 3, 1, -6, 1}, {-1, 3, 1, -6, 1},
    };
    Color colors[] = {fill, border, top_shine};
    for (unsigned i = 0; i < sizeof PARTS / sizeof PARTS[0]; i++) {
        const int8_t *part = PARTS[i];
        Rect area = {r.x + part[0] + (part[0] < 0 ? r.width : 0),
                     r.y + part[1] + (part[1] < 0 ? r.height : 0),
                     part[2] + (part[2] <= 0 ? r.width : 0),
                     part[3] + (part[3] <= 0 ? r.height : 0)};
        canvas_fill_rect(canvas, area, colors[(unsigned)part[4]]);
    }
}

static const GlyphMask *const CONTROL_GLYPHS[] = {&GLYPH_PREVIOUS, &GLYPH_PLAY, &GLYPH_NEXT,
                                                  &GLYPH_REPEAT};

static void draw_controls(const NowPlayingScreen *now_playing, Canvas *canvas)
{
    const Theme *theme = now_playing->config.theme;
    bool active = controls_showing(now_playing);
    if (now_playing->scrubbing || now_playing->rating_mode ||
        (active && now_playing->selected_button >= RATING_CONTROL) || (!active && !now_playing->volume_mode)) {
        return;
    }

    enum {
        BTN_TOP = 258,
        BTN_HEIGHT = 22,
        BTN_SMALL_W = 34,
        BTN_GAP = 10,
        BTN_COUNT = 4,
        BTN_START_X = (240 - BTN_COUNT * BTN_SMALL_W - (BTN_COUNT - 1) * BTN_GAP) / 2
    };

    int top = BTN_TOP - 6;
    canvas_fill_rect(canvas, (Rect){0, top - 6, theme->metrics.screen_width, BTN_HEIGHT + 8},
                     theme->colors.background);
    int x = BTN_START_X;
    for (int i = 0; i < BTN_COUNT; i++) {
        int w = BTN_SMALL_W;
        int control = i;
        Rect btn = {x, top, w, BTN_HEIGHT};
        x += w + BTN_GAP;

        bool is_sel = (now_playing->selected_button == control);
        Color icon_color = is_sel ? COLOR_RGB(255, 255, 255) : COLOR_RGB(68, 76, 86);
        if (is_sel) {
            draw_rounded_pill(canvas, btn, theme->colors.selection_background,
                              theme->colors.selection_top, theme->colors.selection_shine);
        }
        const PlayerStatus *status = &now_playing->status;
        const GlyphMask *glyph = CONTROL_GLYPHS[control];
        if (control == 1 && status->state == PLAYER_PLAYING) {
            glyph = &GLYPH_PAUSE;
        }
        if (control == MODE_CONTROL) {
            glyph = status->repeat == REPEAT_ONE   ? &GLYPH_REPEAT_ONE
                    : status->repeat == REPEAT_ALL ? &GLYPH_REPEAT
                    : status->shuffle != SHUFFLE_OFF ? &GLYPH_SHUFFLE
                                                     : &GLYPH_REPEAT;
            if (!is_sel) {
                icon_color = status->repeat != REPEAT_OFF || status->shuffle != SHUFFLE_OFF
                                 ? theme->colors.selection_background
                                 : COLOR_RGB(184, 190, 200);
            }
        }
        glyph_draw(canvas, glyph, (Point){btn.x + 10, btn.y + 5}, icon_color, icon_color,
                   icon_color);
    }
}

static void draw(void *context, Canvas *canvas)
{
    NowPlayingScreen playback = *(const NowPlayingScreen *)context;
    Theme theme = *playback.config.theme;
    theme.colors.background = COLOR_RGB(255, 255, 255);
    playback.config.theme = &theme;
    canvas_fill_rect(canvas, theme_content_area(&theme), theme.colors.background);
    header_draw(canvas, &theme, playback.screen.title);
    if (!playback.status.has_track) {
        draw_nothing_playing(&theme, canvas);
        return;
    }
    draw_cover(&playback, canvas);
    draw_badge(&playback, canvas);
    draw_track_text(&playback, canvas);
    draw_details(&playback, canvas);
    draw_controls(&playback, canvas);
    draw_times(&playback, canvas);
}

Screen *now_playing_screen_init(NowPlayingScreen *now_playing, NowPlayingConfig config)
{
    now_playing->config = config;
    now_playing->has_text = false;
    now_playing->scrubbing = false;
    now_playing->scrub_position_ms = 0;
    now_playing->scrub_commit_ms = 0;
    now_playing->feedback = NOW_PLAYING_FEEDBACK_NONE;
    now_playing->feedback_started_ms = 0;
    now_playing->selected_button = 1;
    now_playing->controls_active = false;
    now_playing->volume_mode = false;
    now_playing->rating_mode = false;
    now_playing->rating = 0;
    now_playing->controls_active_until_ms = 0;
    now_playing->status = (PlayerStatus){.state = PLAYER_IDLE};
    now_playing->screen = (Screen){
        .title = "Now Playing",
        .context = now_playing,
        .hold_volume_keys = true,
        .calm = true,
        .double_ok = SCREEN_DOUBLE_OK_CONTROLS,
        .enter = enter,
        .handle_key = handle_key,
        .update = update,
        .draw = draw,
    };
    return &now_playing->screen;
}

uint32_t now_playing_frame_key(const NowPlayingScreen *now_playing)
{
    const CoverCache *covers = now_playing->config.covers;
    uint32_t key = now_playing->scrubbing * 2u + now_playing->controls_active;
    key = key * 31u + now_playing->volume_mode * 2u + now_playing->rating_mode;
    key = key * 31u + now_playing->rating * 16u + now_playing->selected_button;
    key = key * 31u + now_playing->scrub_position_ms / 1000u + now_playing->text_track;
    key = key * 31u + now_playing_feedback_visible(now_playing->feedback, now_playing->feedback_started_ms,
                                                    now_playing->now_ms);
    return key * 31u + (covers != NULL ? (uint32_t)covers->full_state * 65536u + covers->full_album : 0u);
}

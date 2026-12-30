#include "quiz_screen.h"

#include "core/string_builder.h"
#include "high_ram.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/navigation.h"

enum {
    TITLE_CAPACITY = 48,
    SHOW_MS = 1500,
    ROW_TOP = 70,
    ROW_HEIGHT = 30,
    BAR_TOP = 54
};

static char titles[QUIZ_CHOICES][TITLE_CAPACITY] HIGH_RAM;

uint32_t quiz_points(uint32_t elapsed_ms)
{
    return elapsed_ms >= QUIZ_ROUND_MS ? 0 : (QUIZ_ROUND_MS - elapsed_ms + 999) / 1000;
}

static bool chosen(const QuizScreen *quiz, int count, uint16_t track)
{
    for (int index = 0; index < count; index++) {
        if (quiz->tracks[index] == track) {
            return true;
        }
    }
    return false;
}

static void new_round(QuizScreen *quiz)
{
    uint32_t count = library_music_count(quiz->library, LIBRARY_TRACKS);
    if (count < QUIZ_CHOICES) {
        quiz->round = QUIZ_ROUNDS;
        return;
    }
    for (int index = 0; index < QUIZ_CHOICES; index++) {
        uint16_t track;
        do {
            track = (uint16_t)random_below(&quiz->random, count);
        } while (chosen(quiz, index, track));
        quiz->tracks[index] = track;
        LibraryTrack record;
        titles[index][0] = '\0';
        if (library_read_track(quiz->library, track, &record)) {
            (void)library_read_string(quiz->library, record.title, titles[index], TITLE_CAPACITY);
        }
    }
    quiz->answer = (uint8_t)random_below(&quiz->random, QUIZ_CHOICES);
    quiz->selected = 0;
    quiz->picked = QUIZ_NONE;
    quiz->started_ms = quiz->now_ms;
    LibraryTrack track;
    LibraryAlbum album;
    uint16_t answer = quiz->tracks[quiz->answer];
    if (library_read_track(quiz->library, answer, &track) && library_read_album(quiz->library, track.album, &album)) {
        BrowseQuery query = {.kind = BROWSE_ALBUM_TRACKS, .group = LIBRARY_ARTISTS, .subject = track.album,
                             .artist = LIBRARY_NONE};
        if (player_play_list(quiz->player, query, (uint32_t)(answer - album.first_track), quiz->now_ms)) {
            player_seek(quiz->player, track.duration_ms / 3);
        }
    }
}

static void start(QuizScreen *quiz)
{
    quiz->round = 0;
    quiz->score = 0;
    new_round(quiz);
}

static void enter(void *context, uint32_t now_ms)
{
    QuizScreen *quiz = context;
    quiz->now_ms = now_ms;
    quiz->random = random_seeded(now_ms);
    if (!quiz->borrowed) {
        quiz->before = player_snapshot(quiz->player);
        quiz->borrowed = true;
        player_hold_saves(quiz->player, &quiz->before);
    }
    start(quiz);
}

static void update(void *context, uint32_t now_ms)
{
    QuizScreen *quiz = context;
    quiz->now_ms = now_ms;
    if (quiz->round >= QUIZ_ROUNDS) {
        return;
    }
    if (quiz->picked == QUIZ_NONE && now_ms - quiz->started_ms >= QUIZ_ROUND_MS) {
        quiz->picked = QUIZ_LATE;
        quiz->picked_ms = now_ms;
    }
    if (quiz->picked != QUIZ_NONE && now_ms - quiz->picked_ms >= SHOW_MS) {
        quiz->round++;
        if (quiz->round < QUIZ_ROUNDS) {
            new_round(quiz);
        } else if (player_status(quiz->player).state == PLAYER_PLAYING) {
            player_toggle_pause(quiz->player);
        }
    }
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    QuizScreen *quiz = context;
    quiz->now_ms = now_ms;
    Navigation navigation = navigation_from_key(event);
    if (navigation.intent == NAVIGATION_SELECT && quiz->round >= QUIZ_ROUNDS) {
        start(quiz);
    } else if (navigation.intent == NAVIGATION_SELECT && quiz->picked == QUIZ_NONE) {
        quiz->picked = quiz->selected;
        quiz->picked_ms = now_ms;
        quiz->score = (uint16_t)(quiz->score + (quiz->picked == quiz->answer ? quiz_points(now_ms - quiz->started_ms) : 0));
    } else if (navigation.intent == NAVIGATION_NEXT || navigation.intent == NAVIGATION_PREVIOUS) {
        int selected = quiz->selected + (navigation.intent == NAVIGATION_NEXT ? 1 : -1);
        quiz->selected = (uint8_t)(selected < 0 ? 0 : selected >= QUIZ_CHOICES ? QUIZ_CHOICES - 1 : selected);
    } else {
        ScreenAction action = navigation_exit_action(event);
        if (action.type == SCREEN_ACTION_POP || action.type == SCREEN_ACTION_POP_TO_ROOT) {
            quiz->borrowed = false;
            player_return_to(quiz->player, &quiz->before);
        }
        return action;
    }
    return screen_action_none();
}

static void draw_text(Canvas *canvas, TextStyle style, Rect area, const char *text, bool centered)
{
    label_draw(canvas, style, (Label){centered ? label_centered_area(style.font, area, text) : area, text});
}

static void draw(void *context, Canvas *canvas)
{
    const QuizScreen *quiz = context;
    const Theme *theme = quiz->theme;
    Rect content = theme_content_area(theme);
    canvas_fill_rect(canvas, content, COLOR_RGB(255, 255, 255));
    header_draw(canvas, theme, "Music Quiz");
    char line[32];
    StringBuilder builder = string_builder_make(line, sizeof line);
    TextStyle body = {.font = theme->fonts.title, .color = theme->colors.text};
    TextStyle small = {.font = theme->fonts.small, .color = theme->colors.text_secondary};
    int padding = theme->metrics.padding;
    if (library_music_count(quiz->library, LIBRARY_TRACKS) < QUIZ_CHOICES) {
        draw_text(canvas, body, (Rect){0, 120, content.width, 24}, "Not enough songs", true);
        draw_text(canvas, small, (Rect){0, 150, content.width, 20}, "The quiz needs at least 5", true);
        return;
    }
    if (quiz->round >= QUIZ_ROUNDS) {
        string_builder_append(&builder, "Score: ");
        string_builder_append_unsigned(&builder, quiz->score);
        draw_text(canvas, body, (Rect){0, 120, content.width, 24}, line, true);
        draw_text(canvas, small, (Rect){0, 150, content.width, 20}, "OK: Play Again", true);
        return;
    }
    string_builder_append(&builder, "Round ");
    string_builder_append_unsigned(&builder, quiz->round + 1u);
    string_builder_append(&builder, " of 10");
    draw_text(canvas, small, (Rect){padding, 30, content.width, 18}, line, false);
    builder = string_builder_make(line, sizeof line);
    string_builder_append(&builder, "Score ");
    string_builder_append_unsigned(&builder, quiz->score);
    Rect right = {content.width - padding - text_width(small.font, line), 30, content.width, 18};
    draw_text(canvas, small, right, line, false);
    uint32_t elapsed = (quiz->picked == QUIZ_NONE ? quiz->now_ms : quiz->picked_ms) - quiz->started_ms;
    int track_width = content.width - 2 * padding;
    canvas_fill_rect(canvas, (Rect){padding, BAR_TOP, track_width, 6}, COLOR_RGB(225, 228, 233));
    canvas_fill_gradient(canvas, (Rect){padding, BAR_TOP, track_width * (int)quiz_points(elapsed) / 10, 6},
                         theme->colors.selection_top, theme->colors.selection_background);
    for (int index = 0; index < QUIZ_CHOICES; index++) {
        Rect row = {0, ROW_TOP + index * ROW_HEIGHT, content.width, ROW_HEIGHT - 2};
        TextStyle style = {.font = theme->fonts.body, .color = theme->colors.text};
        bool answered = quiz->picked != QUIZ_NONE;
        Color fill = answered && index == quiz->answer ? theme->colors.success
                     : answered && index == quiz->picked ? theme->colors.danger
                                                         : theme->colors.selection_background;
        if ((answered && (index == quiz->answer || index == quiz->picked)) || (!answered && index == quiz->selected)) {
            canvas_fill_gradient(canvas, row, answered ? fill : theme->colors.selection_top, fill);
            style.color = theme->colors.selection_text;
        }
        titles[index][TITLE_CAPACITY - 1] = '\0';
        draw_text(canvas, style, (Rect){padding, row.y, content.width - 2 * padding, row.height}, titles[index], false);
    }
}

Screen *quiz_screen_init(QuizScreen *quiz, const Library *library, Player *player, const Theme *theme)
{
    *quiz = (QuizScreen){.library = library, .player = player, .theme = theme, .picked = QUIZ_NONE};
    quiz->screen = (Screen){.title = "Music Quiz", .context = quiz, .double_ok = SCREEN_DOUBLE_OK_NONE, .stays_on_wake = true, .enter = enter,
                            .handle_key = handle_key, .update = update, .draw = draw};
    return &quiz->screen;
}

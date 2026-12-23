#include "scratch_screen.h"

#include "core/lang.h"
#include "core/string_builder.h"
#include "gfx/text.h"
#include "ui/header.h"
#include "ui/icons.h"
#include "ui/label.h"

enum {
    RECORD_RADIUS = 86,
    RECORD_TOP = 18,
    LABEL_RADIUS = 38,
    SPINDLE_RADIUS = 3,
    GROOVE_SPACING = 5,
    MARK_SIZE = 6,
    WAVE_GAP = 8,
    WAVE_HEIGHT = 26,
    FADER_GAP = 8,
    FADER_HEIGHT = 20,
    FADER_TRACK = 4,
    FADER_KNOB = 24,
    FADER_LEFT = 120,
    MOTOR_WIDTH = 100,
    HINT_LINE = 15,
    VOLUME_BAR_WIDTH = 54,
    VOLUME_BAR_HEIGHT = 4,
    VOLUME_BOX_WIDTH = 172,
    VOLUME_BOX_HEIGHT = 58,
    LINE_HEIGHT = 18,
    MARGIN = 8,
    SINE_STEPS = 16,
    SINE_ONE = 256,
    VOLUME_MAX = 100,
    HEAT_FULL = 255,
    HEAT_DECAY = 200,
    GROOVE_TONES = 3
};

static const char *tr(const ScratchScreen *scratch, const char *english, const char *italian)
{
    bool it = scratch->settings != NULL && scratch->settings->settings.language == LANG_ITALIAN;
    return it ? italian : english;
}

static const uint16_t QUARTER_SINE[SINE_STEPS + 1] = {0,   25,  50,  74,  98,  121, 142, 162, 181,
                                                      198, 213, 226, 237, 245, 251, 255, 256};
static const uint8_t GROOVE_LEVELS[GROOVE_TONES] = {46, 64, 38};

static int sine(int step)
{
    int quarter = step / SINE_STEPS % 4;
    int index = step % SINE_STEPS;
    int value = quarter % 2 == 0 ? QUARTER_SINE[index] : QUARTER_SINE[SINE_STEPS - index];
    return quarter < 2 ? value : -value;
}

static Color grey_of(Color color)
{
    unsigned red = (unsigned)(color >> 11) * 255 / 31;
    unsigned green = (unsigned)((color >> 5) & 63) * 255 / 63;
    unsigned blue = (unsigned)(color & 31) * 255 / 31;
    uint8_t level = (uint8_t)((red * 77 + green * 150 + blue * 29) >> 8);
    return color_from_rgb(level, level, level);
}

static void save_volume(ScratchScreen *scratch)
{
    if (scratch->volume_changed && scratch->settings != NULL) {
        settings_store_save(scratch->settings);
    }
    scratch->volume_changed = false;
}

static uint8_t volume_of(const ScratchScreen *scratch)
{
    return scratch->settings != NULL ? scratch->settings->settings.scratch_volume
                                     : (uint8_t)SETTINGS_DEFAULT_SCRATCH_VOLUME;
}

static void follow_cursor(ScratchScreen *scratch)
{
    for (int i = 0; i < HAL_SCRATCH_PEAKS; i++) {
        scratch->heat[i] = (uint8_t)(scratch->heat[i] * HEAT_DECAY / HEAT_FULL);
    }
    int from = scratch->last_cursor;
    int to = scratch->status.cursor;
    int step = from <= to ? 1 : -1;
    for (int i = from; i != to + step; i += step) {
        scratch->heat[i] = HEAT_FULL;
    }
    scratch->last_cursor = scratch->status.cursor;
}

static void refresh(ScratchScreen *scratch)
{
    scratch->status = hal_scratch_status();
    const HalScratchStatus *status = &scratch->status;
    StringBuilder line = string_builder_make(scratch->line, sizeof scratch->line);
    if (status->loaded > 0 && status->enabled) {
        string_builder_append_unsigned(&line, (uint32_t)status->slot + 1u);
        string_builder_append(&line, "/");
        string_builder_append_unsigned(&line, status->loaded);
    }
    StringBuilder volume = string_builder_make(scratch->volume, sizeof scratch->volume);
    string_builder_append(&volume, "Volume ");
    string_builder_append_unsigned(&volume, volume_of(scratch));
    string_builder_append(&volume, "%");
    follow_cursor(scratch);
    scratch->volume_showing =
        scratch->ok_held && (scratch->volume_changed ||
                             scratch->now_ms - scratch->ok_down_ms >= SCRATCH_VOLUME_HINT_MS);
    if (scratch->now_ms - scratch->volume_shown_ms < SCRATCH_VOLUME_SHOW_MS &&
        scratch->volume_shown_ms != 0) {
        scratch->volume_showing = true;
    }
}

static void enter(void *context, uint32_t now_ms)
{
    ScratchScreen *scratch = context;
    scratch->exit_requested = false;
    scratch->leaving = false;
    scratch->ok_held = false;
    scratch->tap_pending = false;
    scratch->motor = true;
    scratch->now_ms = now_ms;
    scratch->entered_ms = now_ms;
    scratch->volume_shown_ms = 0;
    scratch->last_cursor = 0;
    for (int i = 0; i < HAL_SCRATCH_PEAKS; i++) {
        scratch->heat[i] = 0;
    }
    scratch->loaded = hal_scratch_load();
    hal_scratch_set_level(volume_of(scratch));
    hal_scratch_enable(scratch->loaded > 0);
    hal_scratch_cut(scratch->loaded > 0);
    refresh(scratch);
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    ScratchScreen *scratch = context;
    (void)now_ms;
    if (event.key != KEY_BACK || event.gesture != KEY_GESTURE_PRESS) {
        return screen_action_none();
    }
    scratch->leaving = false;
    hal_scratch_enable(false);
    save_volume(scratch);
    return screen_action_pop();
}

static void update(void *context, uint32_t now_ms)
{
    ScratchScreen *scratch = context;
    scratch->now_ms = now_ms;
    refresh(scratch);
}

static void fill_disc(Canvas *canvas, int cx, int cy, int radius, Color color)
{
    int first = cy - radius > canvas->clip.y ? cy - radius : canvas->clip.y;
    int bottom = canvas->clip.y + canvas->clip.height - 1;
    int last = cy + radius < bottom ? cy + radius : bottom;
    int half = 0;
    for (int y = first; y <= last; y++) {
        int dy = y - cy;
        half = radius;
        while (half * half + dy * dy > radius * radius) {
            half--;
        }
        canvas_fill_rect(canvas, (Rect){cx - half, y, 2 * half + 1, 1}, color);
    }
}

static void fill_mark(Canvas *canvas, int cx, int cy, int radius, int angle, Color color)
{
    for (int r = radius - 3 * MARK_SIZE; r <= radius; r += MARK_SIZE / 2) {
        int x = cx + sine(angle) * r / SINE_ONE;
        int y = cy - sine(angle + SINE_STEPS) * r / SINE_ONE;
        canvas_fill_rect(canvas, (Rect){x - MARK_SIZE / 2, y - MARK_SIZE / 2, MARK_SIZE, MARK_SIZE},
                         color);
    }
}

static void draw_record(Canvas *canvas, const ScratchScreen *scratch, int cx, int cy)
{
    const Theme *theme = scratch->theme;
    bool open = scratch->status.open;
    Color accent = open ? theme->colors.selection_background
                        : grey_of(theme->colors.selection_background);
    Color vinyl = color_from_rgb(14, 14, 16);
    fill_disc(canvas, cx, cy, RECORD_RADIUS, vinyl);
    int tone = 0;
    for (int radius = RECORD_RADIUS - 3; radius > LABEL_RADIUS + 6; radius -= GROOVE_SPACING) {
        uint8_t level = GROOVE_LEVELS[tone++ % GROOVE_TONES];
        Color groove = color_from_rgb(level, level, (uint8_t)(level + 4));
        if (open) {
            groove = color_blend(groove, accent, 3);
        }
        fill_disc(canvas, cx, cy, radius, groove);
        fill_disc(canvas, cx, cy, radius - 1, vinyl);
    }
    fill_disc(canvas, cx, cy, LABEL_RADIUS + 3, color_from_rgb(8, 8, 9));
    fill_disc(canvas, cx, cy, LABEL_RADIUS, accent);
    int angle = scratch->status.angle;
    fill_mark(canvas, cx, cy, RECORD_RADIUS - 4, angle, open ? theme->colors.text : grey_of(theme->colors.text_tertiary));
    fill_mark(canvas, cx, cy, RECORD_RADIUS - 4, angle + 2 * SINE_STEPS, color_from_rgb(70, 70, 76));
    fill_mark(canvas, cx, cy, LABEL_RADIUS - 2, angle, theme->colors.selection_text);
    TextStyle name = {.font = theme->fonts.body, .color = theme->colors.selection_text};
    Rect area = {cx - LABEL_RADIUS, cy + 8, 2 * LABEL_RADIUS, LINE_HEIGHT};
    label_draw(canvas, name,
               (Label){.area = label_centered_area(name.font, area, scratch->status.name),
                       .text = scratch->status.name});
    fill_disc(canvas, cx, cy, SPINDLE_RADIUS, color_from_rgb(200, 200, 205));
}

static void draw_wave(Canvas *canvas, const ScratchScreen *scratch, int top)
{
    const Theme *theme = scratch->theme;
    const HalScratchStatus *status = &scratch->status;
    int width = theme->metrics.screen_width - 2 * MARGIN;
    int middle = top + WAVE_HEIGHT / 2;
    Color cold = theme->colors.text_tertiary;
    Color hot = status->open ? theme->colors.selection_background : theme->colors.text;
    for (int i = 0; i < HAL_SCRATCH_PEAKS; i++) {
        int peak = status->peaks != NULL ? status->peaks[i] : 0;
        int height = 1 + peak * (WAVE_HEIGHT - 1) / 255;
        int x = MARGIN + i * width / HAL_SCRATCH_PEAKS;
        int next = MARGIN + (i + 1) * width / HAL_SCRATCH_PEAKS;
        Color color = color_between(cold, hot, scratch->heat[i], HEAT_FULL);
        canvas_fill_rect(canvas, (Rect){x, middle - height / 2, next - x - 1, height}, color);
    }
    int x = MARGIN + status->cursor * width / HAL_SCRATCH_PEAKS;
    canvas_fill_rect(canvas, (Rect){x, top - 2, 2, WAVE_HEIGHT + 4}, theme->colors.text);
}

static void draw_motor(Canvas *canvas, const ScratchScreen *scratch, int top)
{
    const Theme *theme = scratch->theme;
    bool on = scratch->status.motor;
    Rect pill = {MARGIN, top, MOTOR_WIDTH, FADER_HEIGHT};
    Color fill = on ? theme->colors.selection_background : theme->colors.divider;
    Color ink = on ? theme->colors.selection_text : theme->colors.text_secondary;
    canvas_fill_rect(canvas, pill, fill);
    Rect icon = {pill.x + 6, top + 5, 10, 10};
    if (on) {
        icon_draw_play(canvas, icon, ink);
    } else {
        icon_draw_stop(canvas, icon, ink);
    }
    const char *text = scratch->status.held ? tr(scratch, "HAND", "MANO")
                       : on ? tr(scratch, "MOTOR ON", "MOTORE")
                            : tr(scratch, "STOPPED", "FERMO");
    TextStyle style = {.font = theme->fonts.small, .color = ink};
    Rect area = {pill.x + 20, top, pill.width - 22, FADER_HEIGHT};
    label_draw(canvas, style, (Label){.area = label_centered_area(style.font, area, text), .text = text});
}

static void draw_fader(Canvas *canvas, const ScratchScreen *scratch, int top)
{
    const Theme *theme = scratch->theme;
    int width = theme->metrics.screen_width;
    bool open = scratch->status.open;
    Rect track = {FADER_LEFT + FADER_KNOB / 2, top + (FADER_HEIGHT - FADER_TRACK) / 2,
                  width - MARGIN - FADER_LEFT - FADER_KNOB, FADER_TRACK};
    canvas_fill_rect(canvas, track, theme->colors.divider);
    int knob_x = open ? track.x - FADER_KNOB / 2 : track.x + track.width - FADER_KNOB / 2;
    Color knob = open ? theme->colors.selection_background : theme->colors.text_tertiary;
    canvas_fill_rect(canvas, (Rect){knob_x, top, FADER_KNOB, FADER_HEIGHT}, knob);
    canvas_fill_rect(canvas, (Rect){knob_x + FADER_KNOB / 2 - 1, top + 3, 2, FADER_HEIGHT - 6},
                     theme->colors.background);
}

static void draw_volume(Canvas *canvas, const ScratchScreen *scratch, Rect content)
{
    const Theme *theme = scratch->theme;
    int level = volume_of(scratch);
    if (!scratch->volume_showing) {
        Rect bar = {content.x + content.width - MARGIN - VOLUME_BAR_WIDTH, content.y + 7,
                    VOLUME_BAR_WIDTH, VOLUME_BAR_HEIGHT};
        canvas_fill_rect(canvas, bar, theme->colors.divider);
        canvas_fill_rect(canvas, (Rect){bar.x, bar.y, bar.width * level / VOLUME_MAX, bar.height},
                         theme->colors.text_secondary);
        return;
    }
    int cy = content.y + RECORD_TOP + RECORD_RADIUS;
    Rect box = {(content.width - VOLUME_BOX_WIDTH) / 2, cy - VOLUME_BOX_HEIGHT / 2, VOLUME_BOX_WIDTH,
                VOLUME_BOX_HEIGHT};
    canvas_fill_rect(canvas, box, theme->colors.selection_background);
    canvas_fill_rect(canvas, (Rect){box.x + 2, box.y + 2, box.width - 4, box.height - 4},
                     theme->colors.background);
    TextStyle text = {.font = theme->fonts.title, .color = theme->colors.text};
    label_draw(canvas, text,
               (Label){.area = label_centered_area(text.font, (Rect){box.x, box.y + 4, box.width, LINE_HEIGHT + 4},
                                                   scratch->volume),
                       .text = scratch->volume});
    Rect bar = {box.x + 10, box.y + LINE_HEIGHT + 10, box.width - 20, 8};
    canvas_fill_rect(canvas, bar, theme->colors.divider);
    canvas_fill_rect(canvas, (Rect){bar.x, bar.y, bar.width * level / VOLUME_MAX, bar.height},
                     theme->colors.selection_background);
    TextStyle hint = {.font = theme->fonts.small, .color = theme->colors.text_secondary};
    const char *turn = tr(scratch, "turn the wheel", "gira la rotella");
    label_draw(canvas, hint,
               (Label){.area = label_centered_area(hint.font, (Rect){box.x, bar.y + 10, box.width, 14}, turn),
                       .text = turn});
}

static void draw_hints(Canvas *canvas, const ScratchScreen *scratch, int top)
{
    const Theme *theme = scratch->theme;
    TextStyle small = {.font = theme->fonts.small, .color = theme->colors.text_tertiary};
    const char *lines[2] = {
        tr(scratch, "OK motor  OK x2 next  OK+wheel vol", "OK motore  OK x2 avanti  OK+rotella vol"),
        tr(scratch, "Vol+ cut  Vol- cue  Power exit", "Vol+ taglio  Vol- cue  Power esci")};
    if (scratch->loaded == 0) {
        lines[0] = tr(scratch, "No samples in /.echo/scratch", "Nessun campione in /.echo/scratch");
        lines[1] = tr(scratch, "Play a song first", "Prima suona un brano");
    }
    for (int i = 0; i < 2; i++) {
        Rect area = {0, top + i * HINT_LINE, theme->metrics.screen_width, HINT_LINE};
        label_draw(canvas, small,
                   (Label){.area = label_centered_area(small.font, area, lines[i]), .text = lines[i]});
    }
}

static void draw(void *context, Canvas *canvas)
{
    const ScratchScreen *scratch = context;
    const Theme *theme = scratch->theme;
    Rect content = theme_content_area(theme);
    header_draw(canvas, theme, scratch->screen.title);
    int cy = content.y + RECORD_TOP + RECORD_RADIUS;
    draw_record(canvas, scratch, content.width / 2, cy);
    TextStyle small = {.font = theme->fonts.body, .color = theme->colors.text_tertiary};
    label_draw(canvas, small,
               (Label){.area = {content.x + MARGIN, content.y, 60, LINE_HEIGHT}, .text = scratch->line});
    draw_volume(canvas, scratch, content);
    int wave_top = cy + RECORD_RADIUS + WAVE_GAP;
    draw_wave(canvas, scratch, wave_top);
    int fader_top = wave_top + WAVE_HEIGHT + FADER_GAP;
    draw_motor(canvas, scratch, fader_top);
    draw_fader(canvas, scratch, fader_top);
    draw_hints(canvas, scratch, fader_top + FADER_HEIGHT + 6);
}

static void change_volume(ScratchScreen *scratch, int direction, uint32_t now_ms)
{
    if (scratch->settings == NULL) {
        return;
    }
    int volume = scratch->settings->settings.scratch_volume + direction * SCRATCH_VOLUME_STEP;
    volume = volume < 0 ? 0 : volume > VOLUME_MAX ? VOLUME_MAX : volume;
    scratch->settings->settings.scratch_volume = (uint8_t)volume;
    scratch->volume_changed = true;
    scratch->volume_shown_ms = now_ms == 0 ? 1 : now_ms;
    hal_scratch_set_level((uint8_t)volume);
}

void scratch_screen_raw(ScratchScreen *scratch, HalKeyTransition transition)
{
    switch (transition.key) {
    case KEY_VOLUME_UP:
        hal_scratch_cut(!transition.pressed);
        break;
    case KEY_VOLUME_DOWN:
        if (transition.pressed) {
            scratch->cue_down_ms = transition.time_ms;
            hal_scratch_cue();
        } else if (transition.time_ms - scratch->cue_down_ms >= SCRATCH_EXIT_HOLD_MS) {
            hal_scratch_cut(false);
            scratch->exit_requested = true;
            scratch->leaving = true;
        }
        break;
    case KEY_PLAY:
        if (transition.pressed) {
            scratch->ok_held = true;
            scratch->volume_changed = false;
            scratch->ok_down_ms = transition.time_ms;
            hal_scratch_hold_wheel(true);
            break;
        }
        hal_scratch_hold_wheel(false);
        if (scratch->ok_held && !scratch->volume_changed &&
            transition.time_ms - scratch->ok_down_ms < SCRATCH_TAP_MS) {
            bool second = scratch->tap_pending &&
                          transition.time_ms - scratch->tap_ms < SCRATCH_DOUBLE_TAP_MS;
            scratch->tap_pending = !second;
            scratch->tap_ms = transition.time_ms;
            scratch->motor = !scratch->motor;
            hal_scratch_set_motor(scratch->motor);
            if (second) {
                hal_scratch_next_sample();
            }
        }
        scratch->ok_held = false;
        save_volume(scratch);
        break;
    case KEY_WHEEL_UP:
    case KEY_WHEEL_DOWN:
        if (scratch->ok_held && transition.pressed) {
            change_volume(scratch, transition.key == KEY_WHEEL_DOWN ? 1 : -1, transition.time_ms);
        }
        break;
    default:
        break;
    }
}

bool scratch_screen_take_exit(ScratchScreen *scratch)
{
    bool requested = scratch->exit_requested;
    scratch->exit_requested = false;
    return requested;
}

Screen *scratch_screen_init(ScratchScreen *scratch, const Theme *theme, SettingsStore *settings)
{
    *scratch = (ScratchScreen){.theme = theme, .settings = settings};
    scratch->screen = (Screen){
        .title = "Scratch",
        .stays_on_wake = true,
        .context = scratch,
        .enter = enter,
        .handle_key = handle_key,
        .update = update,
        .draw = draw,
    };
    return &scratch->screen;
}

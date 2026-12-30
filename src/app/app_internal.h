#pragma once

#include "player.h"

PlayerStatus app_player_status(void);
const char *app_toast_text(void);
const char *app_diagnostics_value(int index);
bool app_volume_hud_visible(void);
bool app_now_playing_controls_shown(void);
uint16_t app_player_up_next_count(void);
bool app_stopwatch_running(void);

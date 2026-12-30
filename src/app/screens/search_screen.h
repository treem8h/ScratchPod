#pragma once

#include <stdbool.h>

#include "browse_screen.h"
#include "library/library.h"
#include "player.h"
#include "ui/screen.h"
#include "ui/theme.h"

typedef struct SearchConfig {
    const Library *library;
    BrowsePool *browse;
    Player *player;
    Screen *now_playing;
    const Theme *theme;
} SearchConfig;

void *search_screen_init(SearchConfig config);
ScreenAction search_screen_open(void *context);
void search_screen_forget(void);
bool search_matches(const char *query, const char *text);
const char *search_screen_query(void);

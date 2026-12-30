#include "games_menu.h"

#if defined(ECHO_BOARD_NEO) || defined(ECHO_NEO_SIM)
#include <stddef.h>

#include "core/lang.h"
#include "hal/storage.h"

enum {
    GAMES_MAX = 20,
    GAME_TITLE_CAPACITY = 20,
    GAME_NAME_CAPACITY = 24,
    GAME_PATH_CAPACITY = 32,
    GAME_HEADER_BYTES = 0x38,
    GAME_TITLE_AT = 0x20,
    GAME_ABI_AT = 0x1C,
    GAME_ID_AT = 0x34,
    GAME_ABI = 1
};

typedef struct GameEntry {
    char title[GAME_TITLE_CAPACITY];
    char name[GAME_NAME_CAPACITY];
} GameEntry;

typedef struct GamesMemory {
    MenuItem items[GAMES_MAX + 1];
    GameEntry games[GAMES_MAX];
    char path[GAME_PATH_CAPACITY];
    ScratchEntry *scratch;
    HalDirEntry entry;
} GamesMemory;

#ifdef ECHO_BOARD_NEO
_Static_assert(sizeof(GamesMemory) <= HAL_GAMES_MEMORY_BYTES, "the games list fits its High RAM block");
#endif

static int join(char *out, int at, int capacity, const char *text)
{
    if (at >= capacity) {
        return capacity;
    }
    while (*text != '\0' && at < capacity - 1) {
        out[at++] = *text++;
    }
    out[at] = '\0';
    return *text == '\0' ? at : capacity;
}

static void game_path(GamesMemory *memory, const GameEntry *game)
{
    join(memory->path, join(memory->path, 0, GAME_PATH_CAPACITY, "/.echo/"), GAME_PATH_CAPACITY,
         game->name);
}

ScreenAction app_screens_open_game(void *context)
{
    static const char *const TEXTS[3] = {"Game file is damaged", "Game is from another build",
                                         "Game file not found"};
    GamesMemory *memory = hal_games_memory();
    game_path(memory, context);
    HalScratchProblem problem = HAL_SCRATCH_READY;
    const HalScratchModule *module = hal_game_module(memory->path, &problem);
    return app_screens_open_module(memory->scratch, module, problem, TEXTS);
}

static bool bin_name(const char *name)
{
    int length = 0;
    while (name[length] != '\0') {
        length++;
    }
    return length > 4 && name[0] != '.' && name[length - 4] == '.' && (name[length - 3] | 32) == 'b' &&
           (name[length - 2] | 32) == 'i' && (name[length - 1] | 32) == 'n';
}

static bool italian_only(const uint8_t *header)
{
    uint32_t id = (uint32_t)header[GAME_ID_AT] | (uint32_t)header[GAME_ID_AT + 1] << 8 |
                  (uint32_t)header[GAME_ID_AT + 2] << 16 | (uint32_t)header[GAME_ID_AT + 3] << 24;
    return id == 0x7A697571u || id == 0x6F726170u;
}

static bool read_title(GamesMemory *memory, GameEntry *game)
{
    uint8_t header[GAME_HEADER_BYTES];
    HalFile file;
    game_path(memory, game);
    bool read = false;
    if (hal_file_open(&file, memory->path)) {
        read = file.size > GAME_HEADER_BYTES && hal_file_read(file, 0, header, GAME_HEADER_BYTES);
        hal_file_close(&file);
    }
    const char *title = (const char *)&header[GAME_TITLE_AT];
    if (!read || header[0] != 'E' || header[1] != 'G' || header[GAME_ABI_AT] != GAME_ABI ||
        header[GAME_ABI_AT + 1] != 0 || title[0] == '\0' || title[GAME_TITLE_CAPACITY - 1] != '\0') {
        title = game->name;
        while (*title != '\0' && *title != '/') {
            title++;
        }
        title = *title == '/' ? title + 1 : game->name;
    } else if (italian_only(header)) {
        const SettingsStore *settings = memory->scratch->settings;
        if (settings == NULL || settings->settings.language != LANG_ITALIAN) {
            return false;
        }
    }
    join(game->title, 0, GAME_TITLE_CAPACITY, title);
    return true;
}

static int add_game(GamesMemory *memory, int count, const char *folder, const char *name)
{
    GameEntry *game = &memory->games[count];
    if (count >= GAMES_MAX ||
        join(game->name, join(game->name, 0, GAME_NAME_CAPACITY, folder), GAME_NAME_CAPACITY, name) >=
            GAME_NAME_CAPACITY) {
        return count;
    }
    return read_title(memory, game) ? count + 1 : count;
}

static int scan_games(GamesMemory *memory)
{
    int count = 0;
    HalDir dir;
    if (hal_dir_open(&dir, "/.echo/games")) {
        while (hal_dir_next(&dir, &memory->entry)) {
            if (!memory->entry.directory && bin_name(memory->entry.name)) {
                count = add_game(memory, count, "games/", memory->entry.name);
            }
        }
        hal_dir_close(&dir);
    }
    HalFile legacy;
    if (count == 0 && hal_file_open(&legacy, "/.echo/neo_game.bin")) {
        hal_file_close(&legacy);
        count = add_game(memory, count, "", "neo_game.bin");
    }
    return count;
}

static bool label_before(const char *left, const char *right)
{
    for (;; left++, right++) {
        char a = *left >= 'a' && *left <= 'z' ? (char)(*left - 32) : *left;
        char b = *right >= 'a' && *right <= 'z' ? (char)(*right - 32) : *right;
        if (a != b || a == '\0') {
            return a < b;
        }
    }
}

int games_menu_scan(ScratchEntry *scratch, MenuItem quiz)
{
    GamesMemory *memory = hal_games_memory();
    memory->scratch = scratch;
    int count = scan_games(memory);
    memory->items[count] = quiz;
    for (int i = 0; i < count; i++) {
        memory->items[i] = (MenuItem){.label = memory->games[i].title,
                                      .select = app_screens_open_game,
                                      .context = &memory->games[i],
                                      .opens = true};
    }
    for (int i = 1; i <= count; i++) {
        MenuItem item = memory->items[i];
        int at = i;
        for (; at > 0 && label_before(item.label, memory->items[at - 1].label); at--) {
            memory->items[at] = memory->items[at - 1];
        }
        memory->items[at] = item;
    }
    return count + 1;
}

const MenuItem *games_menu_items(void)
{
    GamesMemory *memory = hal_games_memory();
    return memory->items;
}
#else
typedef int GamesMenuUnused;
#endif

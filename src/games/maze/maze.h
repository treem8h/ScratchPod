#pragma once

#include "gs.h"

extern const GsGame maze_game;

/* Read-only view of the game state, for tests. */
enum {
    MAZE_COLS = 29,
    MAZE_ROWS = 37,
    MAZE_TILE = 8,
    MAZE_X = 4,
    MAZE_Y = 22,
    MAZE_ENEMIES = 4
};

enum { MAZE_UP = 0, MAZE_RIGHT = 1, MAZE_DOWN = 2, MAZE_LEFT = 3 };

enum { MAZE_T_FLOOR, MAZE_T_NOTE, MAZE_T_MUTE, MAZE_T_WALL, MAZE_T_DOOR, MAZE_T_PEN, MAZE_T_TUNNEL };

enum { MAZE_MODE_TITLE, MAZE_MODE_READY, MAZE_MODE_PLAY, MAZE_MODE_CATCH, MAZE_MODE_DYING, MAZE_MODE_CLEAR,
       MAZE_MODE_OVER };

enum { MAZE_E_PEN, MAZE_E_LEAVE, MAZE_E_ROAM, MAZE_E_RETREAT, MAZE_E_ENTER };

enum { MAZE_SCREECH, MAZE_HUM, MAZE_HISS, MAZE_CRACKLE };

typedef struct MazeView {
    int mode;
    int level;
    int lives;
    uint32_t score;
    uint32_t best;
    int notes_left;
    int hero_x;  /* centre, pixels inside the maze */
    int hero_y;
    int hero_dir;
    int hero_queued; /* -1 left, 0 none, +1 right */
    bool hero_moving;
    int dash_frames;
    int mute_frames;
    int enemy_x[MAZE_ENEMIES];
    int enemy_y[MAZE_ENEMIES];
    int enemy_dir[MAZE_ENEMIES];
    int enemy_state[MAZE_ENEMIES];
    bool enemy_muted[MAZE_ENEMIES];
    bool bonus_shown;
} MazeView;

void maze_view(MazeView *view);

/* Test hooks: they change the state directly. */
void maze_test_start(int level);
void maze_test_place_hero(int col, int row, int dir);
void maze_test_place_enemy(int index, int col, int row, int dir, int state);
int maze_test_tile(int col, int row);
void maze_test_set_tile(int col, int row, int tile);
int maze_test_decide(int index);
void maze_test_trail(int col, int row, int age);

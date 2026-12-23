#include <stddef.h>

#include "golf_internal.h"

#define DEG(d) ((int16_t)(((d) * 65536 / 360 + 32768) % 65536 - 32768))
#define BUMPER(x, y, r) {OBJ_BUMPER, (x), (y), (r), 0, 0, 0}
#define TONEARM(x, y, len, angle, swing, speed)                                                    \
    {OBJ_TONEARM, (x), (y), (len), DEG(angle), DEG(swing), (speed)}
#define PLATTER(x, y, r, speed) {OBJ_PLATTER, (x), (y), (r), 0, 0, (speed)}
#define FADER(x, y, vertical, travel, phase, speed)                                                \
    {OBJ_FADER, (x), (y), (vertical), (travel), DEG(phase), (speed)}

static const char TURNTABLE_GRID[] = "               "
                                     "   .........   "
                                     "  .....H.....  "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ............. "
                                     " ......T...... "
                                     "  ...........  "
                                     "               ";
static const GolfObject TURNTABLE_OBJECTS[] = {
    PLATTER(120, 152, 40, 150),
    TONEARM(204, 236, 46, 315, 14, 60),
};

static const char MIXER_GRID[] = "               "
                                 "    .......    "
                                 "    ...H...    "
                                 "    .......    "
                                 "   .........   "
                                 "   .........   "
                                 "   .........   "
                                 "   ..#...#..   "
                                 "   .........   "
                                 "   .........   "
                                 "   .........   "
                                 "   .........   "
                                 "   ss.....ss   "
                                 "   .........   "
                                 "   .........   "
                                 "   ..#...#..   "
                                 "   .........   "
                                 "   .........   "
                                 "   .........   "
                                 "   ....#....   "
                                 "   .........   "
                                 "   .........   "
                                 "   .........   "
                                 "   .........   "
                                 "   ....T....   "
                                 "   .........   "
                                 "               ";
static const GolfObject MIXER_OBJECTS[] = {
    FADER(120, 88, 0, 52, 0, 170),
    FADER(120, 168, 0, 52, 120, 210),
    FADER(120, 264, 0, 52, 240, 150),
    BUMPER(96, 216, 6),
    BUMPER(144, 216, 6),
};

static const char CASSETTE_GRID[] = "                          "
                                    " ........................ "
                                    " ........................ "
                                    " ...##..............##... "
                                    " ........................ "
                                    " ........wwwwwww......... "
                                    " .T.......wwwww........H. "
                                    " ........wwwwwww......... "
                                    " ........................ "
                                    " ...##..............##... "
                                    " ........................ "
                                    " ........................ "
                                    " ......ssss....ssss...... "
                                    " ........................ "
                                    "                          ";
static const GolfObject CASSETTE_OBJECTS[] = {
    PLATTER(104, 104, 22, 260),
    PLATTER(312, 104, 22, 260),
    BUMPER(208, 40, 7),
    BUMPER(208, 168, 7),
};

static const char SPEAKER_GRID[] = "               "
                                   "  ...........  "
                                   "  ...sssss...  "
                                   "  ...........  "
                                   "  ...........  "
                                   "  ...........  "
                                   "  ....^^^....  "
                                   "  ....<H>....  "
                                   "  ....vvv....  "
                                   "  ...........  "
                                   "  ...........  "
                                   "  ...........  "
                                   "  ...........  "
                                   "  ##.......##  "
                                   "  ...........  "
                                   "  .ww.....ww.  "
                                   "  .ww.....ww.  "
                                   "  ...........  "
                                   "  ...........  "
                                   "  ...........  "
                                   "  .....T.....  "
                                   "  ...........  "
                                   "               ";
static const GolfObject SPEAKER_OBJECTS[] = {
    BUMPER(72, 120, 7),
    BUMPER(168, 120, 7),
    BUMPER(120, 232, 9),
};

static const char CRATE_GRID[] = "                    "
                                 " ...............H.. "
                                 " .................. "
                                 " .................. "
                                 " #########.####.... "
                                 " .................. "
                                 " ....ss............ "
                                 " .................. "
                                 " ....#########.#### "
                                 " .................. "
                                 " .................. "
                                 " .........ss....... "
                                 " #####.########.... "
                                 " .................. "
                                 " .................. "
                                 " .................. "
                                 " ....######.####### "
                                 " .................. "
                                 " .................. "
                                 " ..T............... "
                                 " .................. "
                                 "                    ";
static const GolfObject CRATE_OBJECTS[] = {
    BUMPER(72, 168, 7),
    BUMPER(232, 104, 7),
    BUMPER(152, 232, 7),
};

static const char HEADPHONES_GRID[] = "                 "
                                      "  .............  "
                                      " ............... "
                                      " ...s.......s... "
                                      " ...         ... "
                                      " ...         ... "
                                      " ...         ... "
                                      " ...         ... "
                                      " ....       .... "
                                      " .....wwwww..... "
                                      " .....wwwww..... "
                                      " .T...........H. "
                                      " .....wwwww..... "
                                      " .....wwwww..... "
                                      " .....     ..... "
                                      "  ...       ...  "
                                      "                 ";
static const GolfObject HEADPHONES_OBJECTS[] = {
    FADER(136, 184, 1, 14, 0, 230),
    BUMPER(136, 56, 7),
};

static const char CLUB_GRID[] = "                      "
                                " ......#............. "
                                " ..H...#............. "
                                " ......#............. "
                                " ......#.......wwwww. "
                                " ......#.......wwwww. "
                                " ##vvv##............. "
                                " .................... "
                                " .................... "
                                " .................... "
                                " .................... "
                                " .................... "
                                " .................... "
                                " .................... "
                                " sss................. "
                                " sss.........wwww.... "
                                " ............wwww.... "
                                " .................... "
                                " .................T.. "
                                " .................... "
                                "                      ";
static const GolfObject CLUB_OBJECTS[] = {
    BUMPER(120, 136, 7), BUMPER(184, 136, 7), BUMPER(152, 184, 7),
    BUMPER(120, 232, 7), BUMPER(184, 232, 7), PLATTER(280, 168, 28, -200),
};

static const char PRESS_GRID[] = "               "
                                 "   .........   "
                                 "   ....H....   "
                                 "   .........   "
                                 "   .........   "
                                 "   ######...   "
                                 "   .........   "
                                 "   .........   "
                                 "   .........   "
                                 "  ww<<<<<<<..  "
                                 "  ww<<<<<<<..  "
                                 "   .........   "
                                 "   ....#....   "
                                 "   .........   "
                                 "   .........   "
                                 "   ..#...#..   "
                                 "   .........   "
                                 "   .........   "
                                 "   .........   "
                                 "   ....T....   "
                                 "   .........   "
                                 "               ";
static const GolfObject PRESS_OBJECTS[] = {
    FADER(120, 216, 0, 56, 0, 190),
    FADER(120, 120, 0, 56, 90, 240),
    TONEARM(112, 60, 44, 120, 24, 90),
};

static const char STAGE_GRID[] = "                    "
                                 " .................. "
                                 " .H................ "
                                 " .................. "
                                 " ..sss............. "
                                 " .................. "
                                 " ###########vvvvvvv "
                                 " .................. "
                                 " .................. "
                                 " ......wwww........ "
                                 " ......wwww........ "
                                 " .................. "
                                 " .................. "
                                 " .......########### "
                                 " .................. "
                                 " .................. "
                                 " .................. "
                                 " .................. "
                                 " .................. "
                                 " .................. "
                                 " ###########....... "
                                 " .................. "
                                 " .................. "
                                 " .................. "
                                 " ......ss.......... "
                                 " .................. "
                                 " ...............T.. "
                                 " .................. "
                                 "                    ";
static const GolfObject STAGE_OBJECTS[] = {
    FADER(248, 344, 0, 40, 0, 200),
    PLATTER(160, 272, 34, 220),
    TONEARM(288, 196, 60, 315, 28, 110),
    BUMPER(120, 56, 7),
};

#define COUNT(array) ((uint8_t)(sizeof(array) / sizeof((array)[0])))
#define HOLE(name, par, w, h, grid, objects) {name, par, w, h, COUNT(objects), grid, objects}

const GolfHole golf_holes[GOLF_HOLES] = {
    HOLE("Turntable", 2, 15, 19, TURNTABLE_GRID, TURNTABLE_OBJECTS),
    HOLE("Mixer", 3, 15, 27, MIXER_GRID, MIXER_OBJECTS),
    HOLE("Cassette", 3, 26, 15, CASSETTE_GRID, CASSETTE_OBJECTS),
    HOLE("Speaker", 3, 15, 23, SPEAKER_GRID, SPEAKER_OBJECTS),
    HOLE("Crate", 4, 20, 22, CRATE_GRID, CRATE_OBJECTS),
    HOLE("Headphones", 3, 17, 17, HEADPHONES_GRID, HEADPHONES_OBJECTS),
    HOLE("Club", 4, 22, 21, CLUB_GRID, CLUB_OBJECTS),
    HOLE("Vinyl Press", 3, 15, 22, PRESS_GRID, PRESS_OBJECTS),
    HOLE("Main Stage", 5, 20, 29, STAGE_GRID, STAGE_OBJECTS),
};

static const char *const HOLE_NAMES_IT[GOLF_HOLES] = {
    "Giradischi", "Mixer",         "Cassetta",         "Cassa", "Cassa di dischi", "Cuffie",
    "Discoteca",  "Stampa vinili", "Palco principale",
};

const char *golf_hole_name(int hole)
{
    return gs_italian() ? HOLE_NAMES_IT[hole] : golf_holes[hole].name;
}

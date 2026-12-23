#include "brick.h"

const char *const BRICK_LEVEL_NAMES[LEVEL_COUNT] = {
    "Warm Up",     "EQ Bars",       "Tape Deck",    "Vinyl",        "Headphones",
    "Eighth Note", "Speaker Stack", "Crossfader",   "Beat Grid",    "Turntable",
    "Mixer",       "Boombox",       "Sound Wave",   "Disco Ball",   "Microphone",
    "Hanging EQ",  "Record Crates", "Beamed Notes", "Main Stage",   "Final Drop",
};

const char *const BRICK_LEVEL_NAMES_IT[LEVEL_COUNT] = {
    "Riscaldamento", "Barre EQ",       "Piastra",     "Vinile",         "Cuffie",
    "Croma",         "Muro di casse",  "Crossfader",  "Griglia beat",   "Giradischi",
    "Mixer",         "Stereo",         "Onda sonora", "Sfera da disco", "Microfono",
    "EQ appeso",     "Pile di dischi", "Note unite",  "Palco centrale", "Gran finale",
};

const char *const BRICK_LEVELS[LEVEL_COUNT] = {
    "........"
    "........"
    "rrrrrrrr"
    "oooooooo"
    "yyyyyyyy"
    "gggggggg"
    "cccccccc"
    "vvvvvvvv",

    "........"
    "........"
    "........"
    "...r...."
    "...r.r.."
    ".y.y.y.."
    ".y.yyy.."
    ".yyyyy.y"
    "gggggg.g"
    "gggggggg"
    "gggggggg"
    "gggggggg"
    "CCCCCCCC",

    "........"
    "........"
    "RRRRRRRR"
    "Y......Y"
    "Y.2222.Y"
    "Y.2..2.Y"
    "Y.2222.Y"
    "Y......Y"
    "CCCCCCCC"
    "OOOOOOOO",

    "........"
    "..VVVV.."
    ".VVvvVV."
    "VVvvvvVV"
    "Vvv11vvV"
    "Vv1HH1vV"
    "Vv1HH1vV"
    "Vvv11vvV"
    "VVvvvvVV"
    ".VVvvVV."
    "..VVVV..",

    "........"
    "..cccc.."
    ".cCCCCc."
    "cC....Cc"
    "c......c"
    "c......c"
    "44....44"
    "4H....H4"
    "4H....H4"
    "44....44"
    ".4....4.",

    "........"
    "....yyy."
    "....yYyy"
    "....y.Yy"
    "....y..y"
    "....y..."
    "....y..."
    "..222..."
    ".22222.."
    ".22222.."
    "..222..."
    "........"
    "OOOOOOOO",

    "........"
    "MM....MM"
    "rr.oo.rr"
    "rr.oo.rr"
    "11.66.11"
    "11.66.11"
    "yy.gg.yy"
    "yy.gg.yy"
    "GGGGGGGG"
    "........"
    "..M..M..",

    "........"
    "33333333"
    "3cccccc3"
    "3.MMMM.3"
    "3..55..3"
    "3..55..3"
    "3cccccc3"
    "33333333"
    "........"
    "vvVVVVvv",

    "........"
    "r.y.g.c."
    ".v.o.r.y"
    "g.c.v.o."
    ".r.y.g.c"
    "v.o.r.y."
    ".g.c.v.o"
    "1.2.3.4."
    ".5.6.1.2"
    "H.H.H.H.",

    "......MM"
    ".oooo..M"
    "oo11oo.M"
    "o1HH1o.M"
    "o1HH1o.."
    "oo11oo.."
    ".oooo..."
    "........"
    "GGGGGGGG"
    "gggggggg",

    "y.y.y.y."
    "c.c.c.c."
    "c.c.c.c."
    "c.4.c.c."
    "c.c.c.4."
    "4.c.c.c."
    "c.c.4.c."
    "c.c.c.c."
    "VVVVVVVV"
    "........"
    "M..MM..M",

    "........"
    "..MMMM.."
    ".M....M."
    "RRRRRRRR"
    "R66RR66R"
    "6HH66HH6"
    "6HH66HH6"
    "R66RR66R"
    "RRRRRRRR",

    "........"
    "rr....rr"
    "..rrrr.."
    "oo....oo"
    "..oooo.."
    "yy....yy"
    "..yyyy.."
    "gg....gg"
    "..gggg.."
    "cc....cc"
    "..cccc.."
    "vv....vv"
    "..vvvv..",

    "...MM..."
    "...MM..."
    "..vvvv.."
    ".v5v5v5."
    "v5v5v5v5"
    "5v5v5v5v"
    "v5v5v5v5"
    ".5v5v5v."
    "..vvvv.."
    "........"
    "H......H"
    "CCC..CCC",

    "........"
    "..HHHH.."
    ".H3333H."
    ".H3333H."
    ".H3333H."
    "..HHHH.."
    "...MM..."
    "...yy..."
    "...yy..."
    "...yy..."
    "..oooo.."
    "........"
    "RRRRRRRR",

    "M......M"
    "RRRRRRRR"
    "RRRRRRRR"
    "OOOOOOOO"
    ".OOOOOO."
    ".YYYYYY."
    "..YYYY.."
    "..GGGG.."
    "...GG..."
    "...33...",

    "........"
    "11M22M33"
    "11M22M33"
    "44M55M66"
    "44M55M66"
    "........"
    "HH.HH.HH"
    "........"
    "rrooyygg"
    "ccvvrroo",

    "..HHHHHH"
    "..HHHHHH"
    "..v....v"
    "..v....v"
    "..v....v"
    "..v....v"
    ".55...55"
    "555..555"
    "555..555"
    ".55...55"
    "........"
    "YYYYYYYY",

    "M.M..M.M"
    "HHHHHHHH"
    "v6v6v6v6"
    "6v6v6v6v"
    "HHHHHHHH"
    "c4c4c4c4"
    "4c4c4c4c"
    "HHHHHHHH"
    "........"
    "M..MM..M",

    ".MHHHHM."
    "MH1234HM"
    "H122334H"
    "H15HH62H"
    "H16HH51H"
    "H143321H"
    "MH6655HM"
    ".MHHHHM."
    "........"
    "o.y.g.c."
    ".R.O.Y.G",
};

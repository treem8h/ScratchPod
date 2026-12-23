#include <stdio.h>

#include "gs_host.h"

extern const GsGame GS_HOST_GAME;

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: %s <script> <output folder> <card folder>\n", argv[0]);
        return 2;
    }
    gs_host_open(&GS_HOST_GAME, GS_HOST_ID, argv[3]);
    int result = gs_host_run_script(argv[1], argv[2]);
    char path[1024];
    snprintf(path, sizeof path, "%s/last.png", argv[2]);
    gs_host_png(path);
    gs_host_close();
    GsHostStats stats = gs_host_stats();
    printf("%s: %u display writes, %u pixels written, frames in %s\n", GS_HOST_ID, stats.writes,
           stats.pixels, argv[2]);
    return result;
}

/* What has run, for tools/coverage (cover.h). Never shipped. */
#include "cover.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define CODE_END 0x60000u /* main's ROM; the sound program's is smaller */

static bool Ran[3][CODE_END / 2];

static void save(void)
{
    static const char *const Names[3] = {"main", "sound", "original"};
    const char *path = getenv("RODLAND_COVERAGE");
    FILE *f = fopen(path, "w");
    if (!f) {
        fprintf(stderr, "cover: can't write %s\n", path);
        return;
    }
    for (int w = 0; w < 3; w++)
        for (uint32_t a = 0; a < CODE_END; a += 2)
            if (Ran[w][a / 2])
                fprintf(f, "%s %06X\n", Names[w], a);
    fclose(f);
}

void cover(enum cover_what what, uint32_t addr)
{
    static bool started;
    if (!started && getenv("RODLAND_COVERAGE"))
        atexit(save);
    started = true;
    if (addr < CODE_END)
        Ran[what][addr / 2] = true;
}

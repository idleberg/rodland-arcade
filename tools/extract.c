/* extract ROMSET OUT: writes the loaded romset's images to OUT, for the RE tools. */
#include <stdio.h>
#include <stdlib.h>

#include <SDL3/SDL.h>

#include "romset.h"

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: extract ROMSET OUT\n");
        return 2;
    }
    static char err[2048];
    romset *rs = malloc(sizeof *rs);
    if (!rs || !romset_load(argv[1], rs, err, sizeof err)) {
        fprintf(stderr, "extract: %s\n", rs ? err : "out of memory");
        return 1;
    }
    const struct {
        const char *name;
        const void *data;
        size_t size;
    } out[] = {
        {"main.bin", rs->main, sizeof rs->main},
        {"sound.bin", rs->sound, sizeof rs->sound},
        {"scroll1.bin", rs->scroll1, sizeof rs->scroll1},
        {"scroll2.bin", rs->scroll2, sizeof rs->scroll2},
        {"scroll3.bin", rs->scroll3, sizeof rs->scroll3},
        {"sprites.bin", rs->sprites, sizeof rs->sprites},
        {"oki1.bin", rs->oki1, sizeof rs->oki1},
        {"oki2.bin", rs->oki2, sizeof rs->oki2},
        {"prom.bin", rs->prom, sizeof rs->prom},
    };
    if (!SDL_CreateDirectory(argv[2])) {
        fprintf(stderr, "extract: %s: %s\n", argv[2], SDL_GetError());
        return 1;
    }
    for (size_t i = 0; i < sizeof out / sizeof out[0]; i++) {
        char *path;
        SDL_asprintf(&path, "%s/%s", argv[2], out[i].name);
        if (!SDL_SaveFile(path, out[i].data, out[i].size)) {
            fprintf(stderr, "extract: %s: %s\n", path, SDL_GetError());
            return 1;
        }
        SDL_free(path);
    }
    printf("extract: %s -> %s\n", rs->set, argv[2]);
    return 0;
}

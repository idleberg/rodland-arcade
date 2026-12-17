#undef NDEBUG /* the checks must run in every build type (ADR 0006) */
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "romset.h"

static romset Rs;
static char Err[1024];

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | p[2] << 8 | p[3];
}

static void test_sha1(void)
{
    char hex[41];
    sha1("abc", 3, hex); /* FIPS 180-1, appendix A */
    assert(strcmp(hex, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);
}

static void test_refuses_a_directory_without_rod_land(void)
{
    assert(SDL_CreateDirectory("not_rodland"));
    assert(SDL_SaveFile("not_rodland/readme.txt", "hello", 5));
    assert(!romset_load("not_rodland", &Rs, Err, sizeof Err));
    assert(strstr(Err, "Rod-Land"));
}

static void test_loads_the_romset(const char *dir)
{
    assert(romset_load(dir, &Rs, Err, sizeof Err));
    uint32_t pc = be32(Rs.main + 4); /* the 68000's reset vector */
    assert(pc % 2 == 0 && pc >= 8 && pc < sizeof Rs.main);
}

/* Copies the set's top-level files (one whole set in MAME's split and
   non-merged layouts), then flips a byte in each in turn. */
static void test_refuses_a_flipped_byte_and_names_the_file(const char *dir)
{
    int count, refused = 0;
    char **names = SDL_GlobDirectory(dir, "*", 0, &count);
    assert(names);
    assert(SDL_CreateDirectory("flipped"));
    for (int i = 0; i < count; i++) {
        char *from, *to;
        SDL_PathInfo info;
        SDL_asprintf(&from, "%s/%s", dir, names[i]);
        SDL_asprintf(&to, "flipped/%s", names[i]);
        if (SDL_GetPathInfo(from, &info) && info.type == SDL_PATHTYPE_FILE)
            assert(SDL_CopyFile(from, to));
        SDL_free(from);
        SDL_free(to);
    }
    assert(romset_load("flipped", &Rs, Err, sizeof Err));
    for (int i = 0; i < count; i++) {
        char *path;
        size_t size;
        SDL_asprintf(&path, "flipped/%s", names[i]);
        uint8_t *data = SDL_LoadFile(path, &size);
        if (data && size) {
            data[size / 2] ^= 0x01;
            assert(SDL_SaveFile(path, data, size));
            if (!romset_load("flipped", &Rs, Err, sizeof Err)) {
                assert(strstr(Err, path));
                refused++;
            }
            data[size / 2] ^= 0x01;
            assert(SDL_SaveFile(path, data, size));
        }
        SDL_free(data);
        SDL_free(path);
    }
    SDL_free(names);
    assert(refused == 13); /* every ROM of the set */
}

int main(int argc, char **argv)
{
    (void)argv;
    if (argc < 2) {
        test_sha1();
        test_refuses_a_directory_without_rod_land();
        return 0;
    }
    /* "data": the tests that need the user's romset */
    const char *dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir)
        return 77;
    test_loads_the_romset(dir);
    test_refuses_a_flipped_byte_and_names_the_file(dir);
    return 0;
}

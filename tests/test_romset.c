#undef NDEBUG /* the checks must run in every build type (ADR 0006) */
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "miniz.h"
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

/* One zip cut short, and one whose file doesn't match its CRC. */
static void test_names_what_it_cannot_read_in_a_damaged_zip(void)
{
    static uint8_t rom[0x200];
    mz_zip_archive z;
    size_t size;
    assert(SDL_CreateDirectory("damaged"));
    mz_zip_zero_struct(&z);
    assert(mz_zip_writer_init_file(&z, "damaged/file.zip", 0));
    assert(mz_zip_writer_add_mem(&z, "some.rom", rom, sizeof rom, MZ_NO_COMPRESSION));
    assert(mz_zip_writer_finalize_archive(&z) && mz_zip_writer_end(&z));
    uint8_t *data = SDL_LoadFile("damaged/file.zip", &size);
    assert(data && SDL_SaveFile("damaged/short.zip", data, size / 2));
    data[0x100] ^= 0x01; /* in the stored file: the header before it is under 0x100 bytes */
    assert(SDL_SaveFile("damaged/file.zip", data, size));
    SDL_free(data);
    assert(!romset_load("damaged", &Rs, Err, sizeof Err));
    assert(strstr(Err, "damaged/short.zip: can't be read"));
    assert(strstr(Err, "damaged/file.zip/some.rom: can't be read"));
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

/* The set's top-level files, in two zips and nothing else: one at the top,
   its files in a subfolder as in MAME's merged layout, and one a folder down.
   Flips a byte in the file named flip, if there's one. */
static void zip_the_set(const char *dir, const char *flip)
{
    int count;
    char **names = SDL_GlobDirectory(dir, "*", 0, &count);
    mz_zip_archive zips[2];
    assert(names && SDL_CreateDirectory("zipped/more"));
    mz_zip_zero_struct(&zips[0]);
    mz_zip_zero_struct(&zips[1]);
    assert(mz_zip_writer_init_file(&zips[0], "zipped/a.zip", 0));
    assert(mz_zip_writer_init_file(&zips[1], "zipped/more/b.ZIP", 0));
    for (int i = 0; i < count; i++) {
        char *path, *entry;
        size_t size;
        SDL_asprintf(&path, "%s/%s", dir, names[i]);
        SDL_asprintf(&entry, "%s%s", i % 2 ? "" : "set/", names[i]);
        uint8_t *data = SDL_LoadFile(path, &size);
        if (data && size) { /* not a subfolder */
            if (flip && strcmp(names[i], flip) == 0)
                data[size / 2] ^= 0x01;
            assert(mz_zip_writer_add_mem(&zips[i % 2], entry, data, size, MZ_BEST_SPEED));
        }
        SDL_free(data);
        SDL_free(entry);
        SDL_free(path);
    }
    for (int i = 0; i < 2; i++)
        assert(mz_zip_writer_finalize_archive(&zips[i]) && mz_zip_writer_end(&zips[i]));
    SDL_free(names);
}

static void test_loads_the_romset_from_zips(const char *dir)
{
    static romset plain;
    assert(romset_load(dir, &plain, Err, sizeof Err));
    zip_the_set(dir, NULL);
    memset(&Rs, 0, sizeof Rs);
    assert(romset_load("zipped", &Rs, Err, sizeof Err));
    /* the sets differ only in their encryption, so the images are the same */
    plain.set = Rs.set;
    assert(memcmp(&plain, &Rs, sizeof Rs) == 0);
}

static void test_refuses_a_wrong_file_in_a_zip_and_names_it(const char *dir)
{
    zip_the_set(dir, "lh534h31.rom14");
    assert(!romset_load("zipped", &Rs, Err, sizeof Err));
    assert(strstr(Err, "lh534h31.rom14: wrong SHA-1"));
}

int main(int argc, char **argv)
{
    (void)argv;
    if (argc < 2) {
        test_sha1();
        test_refuses_a_directory_without_rod_land();
        test_names_what_it_cannot_read_in_a_damaged_zip();
        return 0;
    }
    /* "data": the tests that need the user's romset */
    const char *dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir)
        return 77;
    test_loads_the_romset(dir);
    test_refuses_a_flipped_byte_and_names_the_file(dir);
    test_loads_the_romset_from_zips(dir);
    test_refuses_a_wrong_file_in_a_zip_and_names_it(dir);
    return 0;
}

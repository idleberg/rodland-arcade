#include "romset.h"

#include <stddef.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "miniz.h"

static uint32_t rol(uint32_t x, int n) { return x << n | x >> (32 - n); }

/* FIPS 180-4 */
void sha1(const void *data, size_t size, char hex[41])
{
    const uint8_t *p = data;
    uint32_t h[5] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    uint64_t bits = (uint64_t)size * 8;
    /* the message, then 0x80, zeros and the bit length fill whole 64-byte blocks */
    size_t blocks = (size + 8) / 64 + 1;
    for (size_t b = 0; b < blocks; b++) {
        uint8_t blk[64];
        for (size_t i = 0; i < 64; i++) {
            size_t at = b * 64 + i;
            if (at < size)
                blk[i] = p[at];
            else if (at == size)
                blk[i] = 0x80;
            else if (b == blocks - 1 && i >= 56)
                blk[i] = (uint8_t)(bits >> (8 * (63 - i)));
            else
                blk[i] = 0;
        }
        uint32_t w[80];
        for (int i = 0; i < 16; i++)
            w[i] = (uint32_t)blk[4 * i] << 24 | (uint32_t)blk[4 * i + 1] << 16 |
                   (uint32_t)blk[4 * i + 2] << 8 | blk[4 * i + 3];
        for (int i = 16; i < 80; i++)
            w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], bb = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20)
                f = (bb & c) | (~bb & d), k = 0x5a827999;
            else if (i < 40)
                f = bb ^ c ^ d, k = 0x6ed9eba1;
            else if (i < 60)
                f = (bb & c) | (bb & d) | (c & d), k = 0x8f1bbcdc;
            else
                f = bb ^ c ^ d, k = 0xca62c1d6;
            uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d, d = c, c = rol(bb, 30), bb = a, a = t;
        }
        h[0] += a, h[1] += bb, h[2] += c, h[3] += d, h[4] += e;
    }
    for (int i = 0; i < 40; i++)
        hex[i] = "0123456789abcdef"[h[i / 8] >> (28 - 4 * (i % 8)) & 0xf];
    hex[40] = 0;
}

/* --- Program decryption and graphics unmangling ---
   SPDX-License-Identifier: BSD-3-Clause (this section; see THIRD-PARTY-NOTICES.txt)
   Ported from MAME:
   src/mame/jaleco/ms1_gatearray.cpp, rom_decode() of the GS-88000 and
   "unkarray" gate arrays (copyright-holders: Angelo Salese, David Haywood);
   src/mame/jaleco/megasys1.cpp, rodland_gfx_unmangle() (copyright-holders:
   Luca Elia, David Haywood). */

/* bitswap<16>(x, b[0], ..., b[15]): bit 15 of the result is bit b[0] of x. */
static const uint8_t G0[16] = {0xd, 0xe, 0xf, 0x0, 0xa, 0x9, 0x8, 0x1,
                               0x6, 0x5, 0xc, 0xb, 0x7, 0x2, 0x3, 0x4};
static const uint8_t G1[16] = {0xf, 0xd, 0xb, 0x9, 0x7, 0x5, 0x3, 0x1,
                               0x8, 0xa, 0xc, 0xe, 0x0, 0x2, 0x4, 0x6};
static const uint8_t G2[16] = {0x4, 0x5, 0x6, 0x7, 0x0, 0x1, 0x2, 0x3,
                               0xb, 0xa, 0x9, 0x8, 0xf, 0xe, 0xd, 0xc};
static const uint8_t U0[16] = {0xd, 0x0, 0xa, 0x9, 0x6, 0xe, 0xb, 0xf,
                               0x5, 0xc, 0x7, 0x2, 0x3, 0x8, 0x1, 0x4};
static const uint8_t U2[16] = {0xf, 0xd, 0xb, 0x9, 0xc, 0xe, 0x0, 0x7,
                               0x5, 0x3, 0x1, 0x8, 0xa, 0x2, 0x4, 0x6};
static const uint8_t U3[16] = {0x4, 0x5, 0x1, 0x2, 0xe, 0xd, 0x3, 0xb,
                               0xa, 0x9, 0x6, 0x7, 0x0, 0x8, 0xf, 0xc};
#define U1 G2

/* Per 0x8000-byte range (the last covers 0x20000-0x3ffff): the swap for words
   whose address lacks one of bits 0x248, then the swap for the rest. */
static const uint8_t *const Gs88000[5][2] = {{G0, G1}, {G2, G2}, {G0, G1}, {G1, G1}, {G2, G2}};
static const uint8_t *const Unkarray[5][2] = {{U0, U1}, {U2, U3}, {U0, U1}, {U1, U1}, {U3, U3}};

/* Only the first 0x40000 bytes are encrypted. */
static void decrypt(uint8_t *prog, const uint8_t *const key[5][2])
{
    for (size_t i = 0; i < 0x40000 / 2; i++) {
        unsigned x = prog[2 * i] << 8 | prog[2 * i + 1], y = 0;
        const uint8_t *b =
            key[i < 0x20000 / 2 ? i / (0x8000 / 2) : 4][(i | 0x248 / 2) != i ? 0 : 1];
        for (int j = 0; j < 16; j++)
            y |= (x >> b[j] & 1) << (15 - j);
        prog[2 * i] = (uint8_t)(y >> 8);
        prog[2 * i + 1] = (uint8_t)y;
    }
}

static bool unmangle(uint8_t *rom, size_t size)
{
    uint8_t *buf = SDL_malloc(size);
    if (!buf)
        return false;
    /* data lines: 76543210 -> 64537210 */
    for (size_t i = 0; i < size; i++)
        buf[i] = (uint8_t)((rom[i] & 0x27) | ((rom[i] & 0x80) >> 4) | ((rom[i] & 0x48) << 1) |
                           ((rom[i] & 0x10) << 2));
    /* address lines: ..dcba9876543210 -> ..acb8937654d210 */
    for (size_t i = 0; i < size; i++)
        rom[i] = buf[(i & ~(size_t)0x2508) | ((i & 0x2000) >> 10) | ((i & 0x0400) << 3) |
                     ((i & 0x0100) << 2) | ((i & 0x0008) << 5)];
    SDL_free(buf);
    return true;
}

/* --- ROM table: megasys1.cpp, ROM_START( rodland ) and ROM_START( rodlanda ) --- */

enum { MAIN, SOUND, SCROLL1, SCROLL2, SCROLL3, SPRITES, OKI1, OKI2, PROM };

static const size_t Region[] = {
    offsetof(romset, main),    offsetof(romset, sound),   offsetof(romset, scroll1),
    offsetof(romset, scroll2), offsetof(romset, scroll3), offsetof(romset, sprites),
    offsetof(romset, oki1),    offsetof(romset, oki2),    offsetof(romset, prom),
};

typedef struct {
    const char *name, *sha1;
    size_t size;
    int region;
    size_t offset;
    size_t step; /* 2: the even or odd bytes of a 16-bit region */
} rom_def;

static const rom_def Common[] = {
    {"jaleco_rod_land_3.rom3", "ffde7e7f5b3b548bc980b9dee767f693046ecab2", 0x10000, MAIN, 0x40000,
     2},
    {"jaleco_rod_land_4.rom4", "1c56d79531af0312e7cd3dc66cf61b55dd1a6e51", 0x10000, MAIN, 0x40001,
     2},
    {"jaleco_rod_land_5.rom5", "1b3440055c083b74270fe06b5f42e7d1337efeca", 0x10000, SOUND, 0, 2},
    {"jaleco_rod_land_6.rom6", "99052639e934d1ca18888c9c7fa061c1d3508fd4", 0x10000, SOUND, 1, 2},
    {"lh534h31.rom14", "3304100dcab7b67cee021869a50f4295c8635814", 0x80000, SCROLL1, 0, 1},
    {"lh534h32.rom18", "f2f88c24a009b6695f7548aebd37b25d1fd19892", 0x80000, SCROLL2, 0, 1},
    {"lh2311j0.rom19", "d7885a10085cc3389bd0e26e9d54adb8929218c0", 0x20000, SCROLL3, 0, 1},
    {"lh534h33.rom23", "4dfb2c31bc4bbf659184fe18e320d19f326b3ec5", 0x80000, SPRITES, 0, 1},
    {"lh5321t5.rom10", "6604111d37455c1bd59c1469d9ee7841e7dec913", 0x40000, OKI1, 0, 1},
    {"s202000dr.rom8", "68cb8cf2753b39c253d0edaa8ef2c54fd1f6ebe5", 0x40000, OKI2, 0, 1},
    {"ps89013a.14m", "80a664471f14c8ed8544a5e226fdca425ab3c657", 0x200, PROM, 0, 1},
};
#define NCOMMON (sizeof Common / sizeof Common[0])
#define NROMS (NCOMMON + 2)

typedef struct {
    const char *name;
    rom_def prog[2]; /* the encrypted half of the main program */
    const uint8_t *const (*key)[2];
} set_def;

/* Both World sets decrypt to the same program (ticket 02). rodlanda comes
   first, so a split set that holds both loads as rodlanda. */
static const set_def Sets[] = {
    {"rodlanda",
     {{"jaleco_rod_land_2.rom2", "66076f0a1c18cb4fdf239b387f903d81df863740", 0x20000, MAIN, 0, 2},
      {"jaleco_rod_land_1.rom1", "7928daf2296a292a951f393fb48977972a3487c7", 0x20000, MAIN, 1, 2}},
     Gs88000},
    {"rodland",
     {{"jaleco_rod_land_2.rom2", "055b7bcabf90ed6d5edc2797d0f85a5d49b8693b", 0x20000, MAIN, 0, 2},
      {"jaleco_rod_land_1.rom1", "285414af11aad36f3bd7020365ff90eb696d2de3", 0x20000, MAIN, 1, 2}},
     Unkarray},
};
#define NSETS (sizeof Sets / sizeof Sets[0])

static const rom_def *set_rom(const set_def *s, size_t i)
{
    return i < 2 ? &s->prog[i] : &Common[i - 2];
}

/* --- Loading --- */

typedef struct {
    char *path;
    char sha1[41]; /* empty if it can't be read */
    uint8_t *data; /* kept only if it's a known ROM */
} file;

typedef struct {
    file *f;
    size_t n;
} files;

static bool known_sha1(const char *hex)
{
    for (size_t s = 0; s < NSETS; s++)
        for (size_t i = 0; i < NROMS; i++)
            if (strcmp(set_rom(&Sets[s], i)->sha1, hex) == 0)
                return true;
    return false;
}

static bool rom_size(Uint64 size)
{
    return size == 0x200 || size == 0x10000 || size == 0x20000 || size == 0x40000 ||
           size == 0x80000;
}

/* Adds a file the size of a ROM, or with NULL data one that can't be read.
   Takes path and data, both for SDL_free. */
static void add(files *fs, char *path, uint8_t *data, size_t size)
{
    fs->f = SDL_realloc(fs->f, (fs->n + 1) * sizeof *fs->f);
    file *f = &fs->f[fs->n++];
    *f = (file){.path = path};
    if (!data)
        return;
    sha1(data, size, f->sha1);
    if (known_sha1(f->sha1))
        f->data = data;
    else
        SDL_free(data);
}

/* Adds the files in a zip, as <the zip's path>/<the name in it>. */
static void scan_zip(const char *zip, files *fs)
{
    mz_zip_archive z;
    mz_zip_zero_struct(&z);
    if (!mz_zip_reader_init_file(&z, zip, 0)) {
        add(fs, SDL_strdup(zip), NULL, 0);
        return;
    }
    for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&z); i++) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&z, i, &st) || !rom_size(st.m_uncomp_size))
            continue;
        size_t size = (size_t)st.m_uncomp_size;
        uint8_t *data = SDL_calloc(1, size); /* miniz leaves it as is for an entry with no data */
        char *path;
        if (data && !mz_zip_reader_extract_to_mem(&z, i, data, size, 0)) {
            SDL_free(data);
            data = NULL;
        }
        SDL_asprintf(&path, "%s/%s", zip, st.m_filename);
        add(fs, path, data, size);
    }
    mz_zip_reader_end(&z);
}

static bool is_zip(const char *path)
{
    size_t n = strlen(path);
    return n >= 4 && SDL_strcasecmp(path + n - 4, ".zip") == 0;
}

/* Hashes every file under dir, in subfolders and zips too, that's the size of a ROM. */
static bool scan(const char *dir, files *fs, char *err, size_t errlen)
{
    int count;
    char **names = SDL_GlobDirectory(dir, NULL, 0, &count);
    if (!names) {
        SDL_snprintf(err, errlen, "can't read %s: %s", dir, SDL_GetError());
        return false;
    }
    for (int i = 0; i < count; i++) {
        char *path;
        SDL_PathInfo info;
        size_t size;
        uint8_t *data;
        SDL_asprintf(&path, "%s/%s", dir, names[i]);
        bool is_file = SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
        if (is_file && is_zip(path)) {
            scan_zip(path, fs);
            SDL_free(path);
        } else if (is_file && rom_size(info.size) && (data = SDL_LoadFile(path, &size))) {
            add(fs, path, data, size);
        } else {
            SDL_free(path);
        }
    }
    SDL_free(names);
    return true;
}

static void free_files(files *fs)
{
    for (size_t i = 0; i < fs->n; i++) {
        SDL_free(fs->f[i].path);
        SDL_free(fs->f[i].data);
    }
    SDL_free(fs->f);
}

static const uint8_t *find(const files *fs, const char *hex)
{
    for (size_t i = 0; i < fs->n; i++)
        if (fs->f[i].data && strcmp(fs->f[i].sha1, hex) == 0)
            return fs->f[i].data;
    return NULL;
}

static size_t found_count(const files *fs, const set_def *s)
{
    size_t n = 0;
    for (size_t i = 0; i < NROMS; i++)
        n += find(fs, set_rom(s, i)->sha1) != NULL;
    return n;
}

static const char *base_name(const char *path)
{
    const char *b = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\')
            b = p + 1;
    return b;
}

/* Appends what can't be read, a zip or a file in one, to err, which holds len
   characters. Returns its new length. */
static size_t report_unread(const files *fs, char *err, size_t errlen, size_t len)
{
    for (size_t i = 0; i < fs->n && len < errlen; i++)
        if (!fs->f[i].sha1[0])
            len += (size_t)SDL_snprintf(err + len, errlen - len, "\n  %s: can't be read",
                                        fs->f[i].path);
    return len;
}

/* Lists s's missing ROMs, naming any file that has a ROM's name but not its contents. */
static void report_missing(const files *fs, const set_def *s, char *err, size_t errlen)
{
    size_t len = (size_t)SDL_snprintf(err, errlen, "not a complete %s romset:", s->name);
    len = report_unread(fs, err, errlen, len);
    for (size_t i = 0; i < NROMS && len < errlen; i++) {
        const rom_def *r = set_rom(s, i);
        if (find(fs, r->sha1))
            continue;
        const char *bad = NULL;
        for (size_t j = 0; j < fs->n && !bad; j++)
            if (fs->f[j].sha1[0] && SDL_strcasecmp(base_name(fs->f[j].path), r->name) == 0)
                bad = fs->f[j].path;
        if (bad)
            len += (size_t)SDL_snprintf(
                err + len, errlen - len,
                "\n  %s: wrong SHA-1 (a bad dump, or another set's), want %s", bad, r->sha1);
        else
            len += (size_t)SDL_snprintf(err + len, errlen - len, "\n  %s: missing (SHA-1 %s)",
                                        r->name, r->sha1);
    }
}

bool romset_load(const char *dir, romset *rs, char *err, size_t errlen)
{
    files fs = {0};
    if (!scan(dir, &fs, err, errlen))
        return false;

    const set_def *s = NULL, *best = &Sets[0];
    for (size_t i = 0; i < NSETS && !s; i++) {
        size_t n = found_count(&fs, &Sets[i]);
        if (n == NROMS)
            s = &Sets[i];
        else if (n > found_count(&fs, best))
            best = &Sets[i];
    }
    if (!s) {
        if (found_count(&fs, best) == 0) {
            size_t len = (size_t)SDL_snprintf(
                err, errlen, "no Rod-Land ROMs under %s (want MAME's rodland or rodlanda set)",
                dir);
            report_unread(&fs, err, errlen, len);
        } else {
            report_missing(&fs, best, err, errlen);
        }
        free_files(&fs);
        return false;
    }

    rs->set = s->name;
    for (size_t i = 0; i < NROMS; i++) {
        const rom_def *r = set_rom(s, i);
        const uint8_t *src = find(&fs, r->sha1);
        uint8_t *dst = (uint8_t *)rs + Region[r->region] + r->offset;
        for (size_t j = 0; j < r->size; j++)
            dst[j * r->step] = src[j];
    }
    free_files(&fs);

    decrypt(rs->main, s->key);
    if (!unmangle(rs->scroll1, sizeof rs->scroll1) || !unmangle(rs->sprites, sizeof rs->sprites)) {
        SDL_snprintf(err, errlen, "out of memory");
        return false;
    }
    return true;
}

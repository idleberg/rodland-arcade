/* The display: a small model of the Mega System 1-A video hardware (ADR 0004,
   docs/research/video-features.md), with what the game uses and no more.
   There's no screen flip, mosaic, sprite splitting or priority code but 0.

   SPDX-License-Identifier: BSD-3-Clause (see THIRD-PARTY-NOTICES.txt)
   Ported from MAME:
   src/mame/jaleco/ms1_tmap.cpp (copyright-holders: Luca Elia);
   src/mame/jaleco/megasys1_v.cpp (copyright-holders: Luca Elia, David
   Haywood). */
#include "video.h"

#include <string.h>

#include "mem.h"

#define OBJ_RAM_LEN 0x2000u
#define NO_PIXEL 0xFFu /* colour 15, pen 15: pen 15 is transparent */

/* What's shown at frame n is from line 240 of n - 2: [0], then [1], hold the
   last two. */
static uint8_t Obj[2][OBJ_RAM_LEN], Table[2][SPRITE_TABLE_LEN];
/* The sprites as drawn, colour << 4 | pen. It lasts from frame to frame, for
   the trails. */
static uint8_t Sprites[SCREEN_H][SCREEN_W];

static unsigned word(const uint8_t *p) { return (unsigned)p[0] << 8 | p[1]; }

/* The pen in packed 4-bit graphics: 8x8 tiles of 32 bytes. In a 16x16 tile,
   four of those go down, then across. */
static unsigned pen(const uint8_t *gfx, size_t size, unsigned tile, unsigned x, unsigned y)
{
    uint8_t two = gfx[(tile * 32 + (y & 7) * 4 + (x & 7) / 2) & (size - 1)];
    return x & 1 ? two & 15 : two >> 4;
}

static unsigned pen16(const uint8_t *gfx, size_t size, unsigned tile, unsigned x, unsigned y)
{
    return pen(gfx, size, tile * 4 + (x >> 3) * 2 + (y >> 3), x, y);
}

typedef struct {
    const uint8_t *gfx;
    size_t size;
    uint32_t ram, x, y; /* its tiles, and its scroll position */
    bool small;         /* 8x8 tiles, else 16x16 */
    unsigned across;    /* its size in pages of 256x256 */
    unsigned down;
} layer;

/* regs: scroll x, scroll y and the flags. */
static layer layer_at(const uint8_t *gfx, size_t size, uint32_t ram, uint32_t regs)
{
    static const uint8_t Pages[2][4][2] = {{{16, 2}, {8, 4}, {4, 8}, {2, 16}},
                                           {{8, 1}, {4, 2}, {4, 2}, {2, 4}}};
    unsigned flags = rd16(regs + 4);
    const uint8_t *pages = Pages[flags >> 4 & 1][flags & 3];
    return (layer){gfx, size, ram, rd16(regs), rd16(regs + 2), flags & 0x10, pages[0], pages[1]};
}

/* The layer's colour << 4 | pen on the screen at x, y. A page's tiles go down
   its columns, and the pages go across. */
static unsigned layer_pixel(const layer *l, unsigned x, unsigned y)
{
    x = (x + l->x) & (l->across * 256 - 1);
    y = (y + 16 + l->y) & (l->down * 256 - 1);            /* line 16 is the first visible */
    unsigned size = l->small ? 8 : 16, page = 256 / size; /* tiles to a page's side */
    unsigned col = x / size, row = y / size;
    unsigned tile =
        rd16(l->ram + 2 * (col * page + row / page * page * page * l->across + row % page));
    unsigned p = l->small ? pen(l->gfx, l->size, tile & 0xFFF, x, y)
                          : pen16(l->gfx, l->size, tile & 0xFFF, x & 15, y & 15);
    return tile >> 12 << 4 | p;
}

/* A 9-bit signed position. */
static int position(unsigned v) { return (int)((v & 0x1FF) ^ 0x100) - 0x100; }

/* One object: a 16x16 tile of the sprite it names, if that has its
   flips: bit 0 is X, bit 1 Y. */
static void draw_object(const romset *rs, const uint8_t *obj, unsigned flips)
{
    const uint8_t *s = Table[0] + (word(obj) & 0x7F) * 16;
    unsigned attr = word(s + 8);
    if ((attr >> 6 & 3) != flips)
        return;
    int sx = position(word(s + 10) + word(obj + 2));
    int sy = position(word(s + 12) + word(obj + 4)) - 16;
    unsigned tile = (word(s + 14) + word(obj + 6)) & 0xFFF;
    int fx = flips & 1 ? 15 : 0, fy = flips & 2 ? 15 : 0;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            if (sx + x < 0 || sx + x >= SCREEN_W || sy + y < 0 || sy + y >= SCREEN_H)
                continue;
            unsigned p = pen16(rs->sprites, sizeof rs->sprites, tile, (unsigned)(x ^ fx),
                               (unsigned)(y ^ fy));
            if (p != 15)
                Sprites[sy + y][sx + x] = (uint8_t)((attr & 15) << 4 | p);
        }
}

static void draw_sprites(const romset *rs)
{
    /* the EXTRA bonus's trails, as MAME guesses them: with bit 4 set, colours
       from the low 4 bits up stay from the frame before */
    int flag = rd16(VREG_SPRITE_FLAG), kept = flag & 0x10 ? flag & 15 : 16;
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++)
            if (Sprites[y][x] >> 4 < kept)
                Sprites[y][x] = NO_PIXEL;
    /* the last object is frontmost; OBJ RAM has a quarter for each pair of flips */
    for (unsigned i = 0; i < 256; i++)
        for (unsigned flips = 4; flips--;)
            draw_object(rs, Obj[0] + flips * 0x800 + i * 8, flips);
}

/* RRRRGGGGBBBBRGBx: each channel's lowest bit is in the last 4. */
static uint32_t rgb(unsigned c)
{
    unsigned r = (c >> 11 & 0x1E) | (c >> 3 & 1);
    unsigned g = (c >> 7 & 0x1E) | (c >> 2 & 1);
    unsigned b = (c >> 3 & 0x1E) | (c >> 1 & 1);
    return (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

void video_frame(const romset *rs, uint32_t out[SCREEN_H][SCREEN_W])
{
    unsigned on = rd16(VREG_ACTIVE_LAYERS); /* bits 0-2 the layers, 3 the sprites */
    if (on & 8)
        draw_sprites(rs);
    if (out) {
        const layer l1 = layer_at(rs->scroll1, sizeof rs->scroll1, SCROLL1_RAM, VREG_SCROLL1);
        const layer l2 = layer_at(rs->scroll2, sizeof rs->scroll2, SCROLL2_RAM, VREG_SCROLL2);
        const layer l3 = layer_at(rs->scroll3, sizeof rs->scroll3, SCROLL3_RAM, VREG_SCROLL3);
        uint32_t pal[0x400];
        for (unsigned i = 0; i < 0x400; i++)
            pal[i] = rgb(rd16(PALETTE_RAM + 2 * i));
        for (unsigned y = 0; y < SCREEN_H; y++)
            for (unsigned x = 0; x < SCREEN_W; x++) {
                /* the topmost: layer 3, the sprites, layer 2, then layer 1,
                   which is always on and has no transparent pen */
                unsigned c;
                if (on & 4 && ((c = layer_pixel(&l3, x, y)) & 15) != 15)
                    c |= 0x200;
                else if (on & 8 && ((c = Sprites[y][x]) & 15) != 15)
                    c |= 0x300;
                else if (on & 2 && ((c = layer_pixel(&l2, x, y)) & 15) != 15)
                    c |= 0x100;
                else
                    c = layer_pixel(&l1, x, y);
                out[y][x] = pal[c];
            }
    }
    memcpy(Obj[0], Obj[1], OBJ_RAM_LEN);
    memcpy(Obj[1], mem + OBJ_RAM, OBJ_RAM_LEN);
    memcpy(Table[0], Table[1], SPRITE_TABLE_LEN);
    memcpy(Table[1], mem + SPRITE_TABLE, SPRITE_TABLE_LEN);
}

void video_glyph(const romset *rs, unsigned c, unsigned colour, uint32_t out[8][8])
{
    const uint8_t *pal = rs->main + 0x0475BA + 32 * colour; /* as palette_load_banks has it */
    for (unsigned y = 0; y < 8; y++)
        for (unsigned x = 0; x < 8; x++) {
            unsigned p = pen(rs->scroll3, sizeof rs->scroll3, c, x, y);
            out[y][x] = p == 15 ? 0 : 0xFF000000 | rgb(word(pal + 2 * p));
        }
}

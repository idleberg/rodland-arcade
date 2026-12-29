/* The clock, and the video and palette routines. Each block's charge is from
   tools/charges. A conditional branch is charged as taken; where it falls
   through, the block after it charges the difference (written first in its
   sum). */
#include "game.h"
#include "host.h"
#include "mem.h"

uint8_t mem[MEM_SIZE];

int64_t Clock;
bool NoSlowdown;
bool InTick;
bool FastTransition;
unsigned Unplayed;
bool SteadyEnemies;
bool FreePlayContinue;
bool EpisodeBySwitch;

#define OBJ_LAYOUT 0x04B7DAu

void charge(uint32_t block, unsigned cycles)
{
    int64_t line240 = (Clock / FRAME_CYCLES + 1) * FRAME_CYCLES;
    Clock += cycles;
    if (NoSlowdown && InTick && Clock >= line240)
        Clock = line240 - 1;
    at_block(block);
}

/* $85A: fills words from start with value, (end - start) / 2 of them: one
   short of end. dbra counts 16 bits, so equal ends fill 65,536. */
void fill_words(uint32_t start, uint32_t end, uint16_t value)
{
    charge(0x00085A, 62);
    uint32_t n = ((((end - start) >> 1) - 1) & 0xFFFF) + 1;
    for (; n--; start += 2) {
        charge(0x000866, 18);
        wr16(start, value);
    }
    charge(0x00086C, 4 + 52);
}

/* $16B20, $16B40, $16B60: each layer's tile RAM to 0, but its last word. */
void clear_scroll1(void)
{
    charge(0x016B20, 84);
    fill_words(0x090000, 0x093FFE, 0);
    charge(0x016B3A, 52);
}

void clear_scroll2(void)
{
    charge(0x016B40, 84);
    fill_words(0x094000, 0x097FFE, 0);
    charge(0x016B5A, 52);
}

void clear_scroll3(void)
{
    charge(0x016B60, 84);
    fill_words(0x098000, 0x09BFFE, 0);
    charge(0x016B7A, 52);
}

/* $16E74: OBJ RAM cleared and rebuilt from OBJ_LAYOUT with layer bit 3 off,
   then the sprite table. */
void sprites_init(void)
{
    charge(0x016E74, 128);
    fill_words(OBJ_RAM, OBJ_RAM + (0x800 << 2) - 2, 0);
    charge(0x016E98, 84);
    wr16(VREG_ACTIVE_LAYERS, rd16(VREG_ACTIVE_LAYERS) & ~8u);
    obj_ram_build(OBJ_LAYOUT);
    charge(0x016EB8, 60);
    wr16(VREG_ACTIVE_LAYERS, rd16(VREG_ACTIVE_LAYERS) | 8u);
    clear_sprites();
    charge(0x016ECC, 60);
}

/* obj_ram_build's four passes, one per $800 of OBJ RAM: the same layout, the
   second and fourth mirrored in x, the third and fourth in y. */
static const struct {
    uint32_t entry, body, row, col, rowend, bra, next;
    unsigned body_c, row_c, rowend_c, next_c;
} Pass[4] = {
    {0x000D66, 0x000D6E, 0x000D7E, 0x000D80, 0x000D92, 0x000D9C, 0x000D9E, 36, 4, 22, 36},
    {0x000DA8, 0x000DB0, 0x000DC4, 0x000DC6, 0x000DD8, 0x000DE6, 0x000DE8, 54, 4, 40, 36},
    {0x000DF2, 0x000DFA, 0x000E0C, 0x000E10, 0x000E22, 0x000E2A, 0x000E2C, 50, 8, 18, 24},
    {0x000E34, 0x000E3C, 0x000E4E, 0x000E56, 0x000E68, 0x000E70, 0x000E72, 50, 26, 18, 108},
};

/* $D5A: OBJ RAM from a layout of blocks, each a word of columns (high byte)
   and rows (low byte), signed, then the word each entry starts with. A
   block's entries count up from 0 in their fourth word; x and y step 16. A
   zero word ends the layout. */
void obj_ram_build(uint32_t layout)
{
    charge(0x000D5A, 112);
    for (unsigned p = 0; p < 4; p++) {
        uint32_t a = layout, dst = OBJ_RAM + 0x800u * p;
        uint16_t dx = p & 1 ? 16 : (uint16_t)-16, dy = p & 2 ? 16 : (uint16_t)-16;
        for (;;) {
            charge(Pass[p].entry, 26);
            uint16_t size = rd16(a);
            a += 2;
            if (!size)
                break;
            charge(Pass[p].body, 2 + Pass[p].body_c);
            uint16_t cols = (uint16_t)((int8_t)(size >> 8) - 1); /* as dbra counts */
            uint16_t rows = (uint16_t)((int8_t)size - 1);
            uint16_t word = rd16(a), n = 0;
            a += 2;
            uint16_t y = p & 2 ? (uint16_t)(0u - ((unsigned)rows << 4)) : 0;
            for (uint32_t r = rows + 1u; r--; y += dy) {
                charge(Pass[p].row, Pass[p].row_c);
                uint16_t x = p & 1 ? (uint16_t)(0u - ((unsigned)cols << 4)) : 0;
                for (uint32_t c = cols + 1u; c--; x += dx, dst += 8) {
                    charge(Pass[p].col, 54);
                    wr16(dst, word);
                    wr16(dst + 2, x);
                    wr16(dst + 4, y);
                    wr16(dst + 6, n++);
                }
                charge(Pass[p].rowend, 4 + Pass[p].rowend_c);
            }
            charge(Pass[p].bra, 4 + 10);
        }
        charge(Pass[p].next, Pass[p].next_c);
    }
}

/* $16ED2. Its loops are the original's, so each block charges where it runs:
   128 sprites of 8 words. A dbra falling through costs 4 more than looping,
   charged by the block after it. */
void clear_sprites(void)
{
    charge(0x016ED2, 60);
    uint32_t a = SPRITE_TABLE;
    for (uint32_t sprite = 0; sprite < SPRITE_TABLE_LEN / 16; sprite++) {
        charge(0x016EE0, 20);
        for (uint32_t w = 0; w < 16; w += 2, a += 2) {
            charge(0x016EEA, 22);
            wr16(a, rd16(SPRITE_TEMPLATE + w));
        }
        charge(0x016EF0, 4 + 10);
    }
    charge(0x016EF4, 4 + 60);
}

/* Queues 256 colours from src for palette bank n at the next vblank. */
void queue_palette(uint32_t n, uint32_t src)
{
    wr32(PALETTE_BANKS + 6 * n + 2, src);
    wr16(PALETTE_BANKS + 6 * n, 1);
}

/* $16F0A: queues the four palette banks. The last one depends on the episode
   and on $F3012. */
void palette_load_banks(void)
{
    charge(0x016F0A, 198);
    wr32(PALETTE_BANKS + 2, 0x046FBA);
    wr16(PALETTE_BANKS, 1);
    wr32(PALETTE_BANKS + 8, 0x0473BA);
    wr16(PALETTE_BANKS + 6, 1);
    wr32(PALETTE_BANKS + 14, 0x0475BA);
    wr16(PALETTE_BANKS + 12, 1);
    wr32(PALETTE_BANKS + 20, 0x047DBA);
    if (rd16(0x0F3012)) {
        charge(0x016F52, -2 + 28);
        wr32(PALETTE_BANKS + 20, 0x047FBA);
    }
    charge(0x016F5C, 30);
    if (rd16(EPISODE) != 1) {
        charge(0x016F66, -2 + 54);
        wr32(PALETTE_BANKS + 20, 0x0481BA);
        if (rd16(0x0F3012)) {
            charge(0x016F78, -2 + 28);
            wr32(PALETTE_BANKS + 20, 0x0483BA);
        }
    }
    charge(0x016F82, 36);
    wr16(PALETTE_BANKS + 18, 1);
}

/* $16F8C, in vblank: copies each queued bank into palette RAM and unqueues it. */
void palette_upload(void)
{
    for (uint32_t bank = 0; bank < 4; bank++) {
        uint32_t blk = 0x016F8C + 0x32 * bank, flag = PALETTE_BANKS + 6 * bank;
        charge(blk, 26);
        if (!rd16(flag))
            continue;
        charge(blk + 0x08, -2 + 72);
        uint32_t src = rd32(flag + 2), dst = PALETTE_RAM + 0x200 * bank;
        for (uint32_t i = 0; i < 0x200; i += 2) {
            charge(blk + 0x1C, 22);
            wr16(dst + i, rd16(src + i));
        }
        charge(blk + 0x22, 4 + 84);
        wr16(flag, 0);
        wr32(flag + 2, 0);
    }
    charge(0x017054, 16);
}

/* A fade goes over all 512 colours in passes, 16 blocks of 32 or 4 of 128, one block a
   frame. A pass moves each of a colour's three high nibbles by 1. */

/* The end of a frame's part of a fade, blocks from blk: true once it's the last. */
static bool fade_next(uint32_t blk, uint16_t blocks)
{
    charge(blk, 50);
    wr16(FADE_BLOCK, (uint16_t)(rd16(FADE_BLOCK) + 1));
    if ((int16_t)rd16(FADE_BLOCK) < blocks)
        return false;
    charge(blk + 0x10, -2 + 46);
    wr16(FADE_BLOCK, 0);
    if (rd16(FADE_FROM)) {
        charge(blk + 0x1E, -2 + 28);
        wr16(FADE_BLOCK, rd16(FADE_FROM));
    }
    charge(blk + 0x28, 30);
    wr16(FADE_PASSES, (uint16_t)(rd16(FADE_PASSES) - 1));
    return (int16_t)rd16(FADE_PASSES) <= 0;
}

/* $17158, $171AC: a block of 32 colours nearer to those at src. */
static void fade_block(uint32_t blk, uint32_t dst, uint32_t src, int step)
{
    charge(blk, 8);
    for (uint32_t i = 0; i < 64; i += 2) {
        uint16_t was = rd16(dst + i), to = rd16(src + i), now = to & 0xF;
        for (unsigned n = 0; n < 3; n++) {
            uint16_t mask = (uint16_t)(0xF000 >> 4 * n), part = was & mask;
            charge(blk + (n == 0 ? 0x04 : 0x10 + 0x10 * n), n == 0 ? 62 : 30);
            if (part != (to & mask)) {
                charge(blk + 0x0C + 0x10 * (n + 1), -2 + 8);
                part = (uint16_t)(part + step * (0x1000 >> 4 * n));
            }
            now |= part;
        }
        charge(blk + 0x40, 46);
        wr16(dst + i, now);
    }
    charge(blk + 0x52, 4 + 16);
}

/* $17056 */
void palette_fade_step(void)
{
    charge(0x017056, 106);
    if (rd16(FADE_ON)) {
        charge(0x017064, 2 + 112);
        unsigned block = rd16(FADE_BLOCK);
        uint32_t src = rd32(FADE_TO);
        if (block & 8) {
            charge(0x017088, -2 + 20);
            src = rd32(FADE_TO + 4);
        }
        for (unsigned bit = 0; bit < 3; bit++) {
            charge(0x01708E + 12 * bit, 20);
            if (block & 4 >> bit) {
                charge(0x017094 + 12 * bit, -2 + 16);
                src += 0x100u >> bit;
            }
        }
        charge(0x0170B2, 26);
        uint32_t dst = rd32(0x017118 + 4 * block);
        if (rd16(FADE_ON) & 0x8000) {
            charge(0x0170C0, 18);
            fade_block(0x0171AC, dst, src, -1);
        } else {
            charge(0x0170BA, -2 + 18);
            fade_block(0x017158, dst, src, 1);
            charge(0x0170BE, 10);
        }
        if (fade_next(0x0170C4, 16)) {
            charge(0x0170F4, -2 + 124);
            wr16(FADE_ON, 0);
            wr32(FADE_TO, 0);
            wr32(FADE_TO + 4, 0);
            wr32(FADE_BLOCK, 0); /* and FADE_FROM */
            wr16(FADE_PASSES, 0);
        }
    }
    charge(0x017112, 100);
}

/* $17200: all 512 colours towards black, a pass over 4 blocks of 128. */
void palette_fade_out_step(void)
{
    charge(0x017200, 90);
    if (rd16(FADE_OUT)) {
        charge(0x01720E, 2 + 74);
        uint32_t dst = rd32(0x01726A + 4u * rd16(FADE_BLOCK));
        charge(0x01727A, 8);
        for (uint32_t i = 0; i < 0x100; i += 2) {
            uint16_t was = rd16(dst + i), now = was & 0xF;
            for (unsigned n = 0; n < 3; n++) {
                uint16_t part = was & 0xF000 >> 4 * n;
                charge(n == 0 ? 0x01727E : 0x017284 + 10 * n, n == 0 ? 34 : 18);
                if (part) {
                    charge(0x01728A + 10 * n, -2 + 8);
                    part = (uint16_t)(part - (0x1000 >> 4 * n));
                }
                now |= part;
            }
            charge(0x0172A2, 46);
            wr16(dst + i, now);
        }
        charge(0x0172B4, 4 + 16);
        if (fade_next(0x017222, 4)) {
            charge(0x017252, -2 + 68);
            wr16(FADE_OUT, 0);
            wr32(FADE_BLOCK, 0);
            wr16(FADE_PASSES, 0);
        }
    }
    charge(0x017264, 84);
}

/* $172B6: a flash. Two blocks of the palette go white, a frame each, then come back
   from their copies in the same order. The original also leaves A2 at the copies' end,
   for the interrupted code (docs/research/frame-scheduling.md). What starts a blink only
   waits for it, but a special round's objects still go by that A2 (strike_boss, in
   objects.c). */
void palette_blink_step(void)
{
    static const struct {
        uint32_t colours, copy;
    } Block[3] = {{0, 0}, {0x088000, 0x0F499A}, {0x088400, 0x0F4D9A}};
    charge(0x0172B6, 58);
    if (rd16(BLINK_ON)) {
        charge(0x0172C4, 2 + 26);
        if (!rd16(BLINK_WAIT)) {
            charge(0x0172CC, -2 + 40);
            wr16(BLINK_WAIT, 3);
            wr16(BLINK_BLOCK, 1);
        }
        charge(0x0172DC, 26);
        int16_t block = (int16_t)rd16(BLINK_BLOCK);
        if (block >= 0) {
            charge(0x0172E4, -2 + 100);
            for (uint32_t i = 0; i < 0x400; i += 2) {
                charge(0x017302, 34);
                wr16(Block[block].copy + i, rd16(Block[block].colours + i));
                wr16(Block[block].colours + i, 0xFFFF);
            }
            charge(0x01730C, 4 + 50);
            if (++block > 2) {
                charge(0x01731C, -2 + 20);
                block = -1;
            }
            wr16(BLINK_BLOCK, (uint16_t)block);
        }
        charge(0x017324, 30);
        add16(BLINK_WAIT, 0xFFFF);
        if (!rd16(BLINK_WAIT)) {
            charge(0x01732C, -2 + 124);
            wr16(BLINK_WAIT, 1);
            for (uint32_t i = 0; i < 0x400; i += 2) {
                charge(0x017354, 22);
                wr16(Block[-block].colours + i, rd16(Block[-block].copy + i));
            }
            charge(0x01735A, 4 + 50);
            wr16(BLINK_BLOCK, (uint16_t)--block);
            if (block < -2) {
                charge(0x01736A, -2 + 60);
                wr16(BLINK_BLOCK, 0);
                wr16(BLINK_ON, 0);
                wr16(BLINK_WAIT, 0);
            }
        }
    }
    charge(0x01737C, 52);
}

/* $173A2: the title's 8 cycling colours, the next of 7 sets every 8 frames.
   The flag is 1 to start and -1 once it's running. */
void palette_cycle_step(void)
{
    static const uint32_t Flag = 0x0F519C, Wait = 0x0F519E, Set = 0x0F51A0;
    charge(0x0173A2, 58);
    if (rd16(Flag)) {
        charge(0x0173B0, 2 + 10);
        if (!(rd16(Flag) & 0x8000)) {
            charge(0x0173B2, -2 + 60);
            wr16(Flag, 0xFFFF);
            wr16(Wait, 0);
            wr16(Set, 0);
        }
        charge(0x0173C6, 26);
        if ((int16_t)rd16(Wait) <= 0) {
            charge(0x0173CE, -2 + 90);
            wr16(Wait, 8);
            charge(0x0173F2, -2 + 26); /* $F0D7A and $F3016: attract.c */
            charge(0x01740C, 50);
            uint32_t src = 0x017444 + 16u * rd16(Set);
            for (uint32_t i = 0; i < 16; i += 2) {
                charge(0x01741C, 22);
                wr16(PALETTE_RAM + 0x480 + i, rd16(src + i));
            }
            charge(0x017422, 4 + 50);
            wr16(Set, (uint16_t)(rd16(Set) + 1));
            if ((int16_t)rd16(Set) >= 7) {
                charge(0x017432, -2 + 20);
                wr16(Set, 0);
            }
        }
        charge(0x017438, 20);
        wr16(Wait, (uint16_t)(rd16(Wait) - 1));
    }
    charge(0x01743E, 52);
}

/* cols columns of 16 tiles, down each in turn, into the layer at dst, its rows $20
   apart, in the code at entry. After each column dst wraps to what's in wrap from its high
   word: 16 KB, so that only layer 1 works, or 32. base is added to each tile's number but
   0, and its colour kept. */
static void draw_columns(uint32_t entry, unsigned cols, uint32_t map, uint32_t dst, uint16_t base,
                         uint16_t wrap)
{
    charge(entry, 136);
    for (unsigned c = 0; c < cols; c++) {
        charge(entry + 0x18, 24);
        for (uint32_t r = 0; r < 16; r++, map += 2) {
            charge(entry + 0x20, 30);
            uint16_t w = rd16(map), tile = w & 0xFFF;
            if (tile) {
                charge(entry + 0x2A, -2 + 12);
                tile = (tile + base) & 0xFFF;
            }
            charge(entry + 0x30, 46);
            wr16(dst + 0x20 * r, (w & 0xF000) | tile);
        }
        charge(entry + 0x42, 4 + 62);
        dst = (dst & 0xFFFF0000) | ((dst + 2) & wrap);
    }
    charge(entry + 0x58, 4 + 96);
}

/* $16B80, $16BE0, $16CFC: a map of 16 by 16 tiles on layer 1, on layer 2, and one of 8
   by 16 on layer 1. The original takes the three on the stack. */
void draw_map16(uint32_t map, uint32_t dst, uint16_t base)
{
    draw_columns(0x016B80, 16, map, dst, base, 0x3FFF);
}

void draw_map16_2(uint32_t map, uint32_t dst, uint16_t base)
{
    draw_columns(0x016BE0, 16, map, dst, base, 0x7FFF);
}

void draw_map8(uint32_t map, uint32_t dst, uint16_t base)
{
    draw_columns(0x016CFC, 8, map, dst, base, 0x3FFF);
}

/* $16D5C: the 8 by 16 tiles at src in layer 1, as draw_map8 takes them. The original
   has a base to add here too, always 0. */
void save_map8(uint32_t src, uint32_t map)
{
    charge(0x016D5C, 136);
    for (unsigned c = 0; c < 8; c++) {
        charge(0x016D74, 24);
        for (uint32_t r = 0; r < 16; r++, map += 2) {
            uint16_t w = rd16(src + 0x20 * r);
            charge(0x016D7C, 30);
            if (w & 0xFFF)
                charge(0x016D86, -2 + 12);
            charge(0x016D8C, 46);
            wr16(map, w);
        }
        charge(0x016D9E, 4 + 60);
        src += 2;
        if (src == 0x093C20) {
            charge(0x016DB0, -2 + 12);
            src = SCROLL1_RAM;
        }
        charge(0x016DB6, 10);
    }
    charge(0x016DBA, 4 + 96);
}

/* $16C98: a map of 32 by 32 tiles into the layer at dst, its rows $40 apart.
   The map has the left half's column and the right half's interleaved. base
   is added to each word but 0. Arguments as for $16B80. */
void draw_map32(uint32_t map, uint32_t dst, uint16_t base)
{
    charge(0x016C98, 164);
    for (uint32_t c = 0; c < 16; c++) {
        charge(0x016CB8, 32);
        for (uint32_t r = 0; r < 32; r++, map += 4) {
            uint32_t a = dst + 2 * c + 0x40 * r;
            charge(0x016CC0, 18);
            uint16_t left = rd16(map), right = rd16(map + 2);
            if (left) {
                charge(0x016CC4, -2 + 4);
                left = (uint16_t)(left + base);
            }
            charge(0x016CC6, 26);
            wr16(a, left);
            if (right) {
                charge(0x016CCC, -2 + 4);
                right = (uint16_t)(right + base);
            }
            charge(0x016CCE, 50);
            wr16(a + 0x20, right);
        }
        charge(0x016CE0, 4 + 70);
    }
    charge(0x016CF4, 4 + 104);
}

/* $E78, $EB2: text, bytes or words to a 0, on layer 3 from column x, row y, in one
   of 16 colours. Returns the address past its 0; the original does in D7.
   $F0D5E, which main clears and nothing else writes, would stop it after one
   character, and draw_number after one digit. */
static uint32_t draw_chars(uint32_t blk, uint32_t text, uint16_t x, uint16_t y, uint16_t colour,
                           bool wide)
{
    charge(blk, 120);
    uint32_t dst = SCROLL3_RAM + (uint32_t)(int16_t)(x << 6) + (uint32_t)(int16_t)(y * 2);
    uint16_t top = (uint16_t)(colour >> 4 | colour << 12);
    for (;; dst += 0x40) {
        charge(blk + 0x14, 18);
        uint16_t c = wide ? rd16(text) : mem[text];
        text += wide ? 2 : 1;
        if (!c)
            break;
        charge(blk + 0x1A, 2 + 46);
        wr16(dst, (c & 0xFFF) | top);
        charge(blk + 0x2C, 2 + 22);
    }
    charge(blk + 0x32, 80);
    return text;
}

uint32_t draw_text(uint32_t text, uint16_t x, uint16_t y, uint16_t colour)
{
    return draw_chars(0x000E78, text, x, y, colour, false);
}

uint32_t draw_text_wide(uint32_t text, uint16_t x, uint16_t y, uint16_t colour)
{
    return draw_chars(0x000EB2, text, x, y, colour, true);
}

/* draw_number's blocks for each digit of a word: which half it's in, the digits
   above it in the long or in the word, a space or the digit, and the next. */
static const struct {
    uint32_t half, in_long, some, in_word, none, space, digit, dec, hex, put, next;
    unsigned in_word_c, digit_c;
} Digit[4] = {
    {0x000FEA, 0x000FEE, 0x000FFC, 0x000FFE, 0x001006, 0x00100A, 0x001010, 0x001018, 0x00101E,
     0x001022, 0x00102E, 26, 32},
    {0x001032, 0x001036, 0x001044, 0x001046, 0x00104E, 0x001052, 0x001058, 0x001064, 0x00106A,
     0x00106E, 0x00107A, 26, 48},
    {0x00107E, 0x001082, 0x001090, 0x001092, 0x00109A, 0x00109E, 0x0010A4, 0x0010B0, 0x0010B6,
     0x0010BA, 0x0010C6, 26, 40},
    {0x0010CA, 0x0010CE, 0x0010DC, 0x0010DE, 0x0010E2, 0x0010EA, 0x0010F0, 0x0010FA, 0x001100,
     0x001104, 0x001110, 18, 26},
};

/* $FEA: the word at src from its digit first (0-3) on, with leading zeros as
   spaces. As the upper word of a long, that goes for all of it; as the lower,
   the word before it counts too. Returns where the next digit goes. */
static uint32_t draw_digits(uint32_t src, uint32_t dst, uint16_t top, unsigned first, bool upper,
                            bool lower)
{
    for (unsigned k = first; k < 4; k++, dst += 0x40) {
        unsigned shift = 12 - 4 * k;
        int extra = 0;
        uint32_t mask = 0xFFFFFFFFu << shift;
        bool shown;
        charge(Digit[k].half, 14);
        if (lower) {
            charge(Digit[k].in_long, -2 + 50);
            shown = rd32(src - 2) & mask;
            if (shown)
                charge(Digit[k].some, -2 + 10);
        } else {
            charge(Digit[k].in_word, Digit[k].in_word_c);
            shown = rd16(src) & mask;
            extra = -2;
        }
        if (!shown) {
            charge(Digit[k].none, (unsigned)(extra + 14));
            if (k == 3) { /* a number's last digit always shows */
                charge(0x0010E6, -2 + 14);
                shown = !upper;
            }
        }
        uint16_t c = 0x20;
        if (shown) {
            unsigned d = rd16(src) >> shift & 15;
            charge(Digit[k].digit, Digit[k].digit_c);
            charge(d < 10 ? Digit[k].dec : Digit[k].hex, d < 10 ? -2 + 18 : 8);
            c = (uint16_t)(d < 10 ? '0' + d : 'A' - 10 + d);
        } else
            charge(Digit[k].space, -2 + 18);
        charge(Digit[k].put, 38);
        wr16(dst, c | top);
        charge(Digit[k].next, -2 + 12);
    }
    charge(0x001114, 16);
    return dst;
}

/* $EEC: the BCD number at src, 2 or 8 digits, placed as draw_text's. The
   original also has the other lengths up to 8, one that shows leading zeros and
   an error text, but only its crash screen at $478 asks for any of them, and
   nothing gets there: the exceptions stop in a loop at $476. */
void draw_number(uint32_t src, uint16_t x, uint16_t y, uint16_t colour, unsigned digits)
{
    charge(0x000EEC, 174);
    uint32_t dst = SCROLL3_RAM + (uint32_t)(int16_t)(x << 6) + (uint32_t)(int16_t)(y * 2);
    uint16_t top = (uint16_t)(colour >> 4 | colour << 12);
    charge(0x000F14, 18);
    charge(0x000F26, 22);
    charge(0x000F32, 64);
    if (digits == 8) {
        charge(0x000F6A, 30);
        dst = draw_digits(src, dst, top, 0, true, false);
        charge(0x000F74, 50);
        draw_digits(src + 2, dst, top, 0, false, true);
        charge(0x000F86, 20);
    } else
        draw_digits(src, dst, top, 2, false, false);
    charge(0x000F44, 108);
}

/* The three from a record in ROM: x, y and colour as longs, then the text; or
   then the digits and the number's address. The caller charges the loads. The texts'
   return what comes after them. */
uint32_t draw_text_at(uint32_t rec)
{
    return draw_text(rec + 12, (uint16_t)rd32(rec), (uint16_t)rd32(rec + 4),
                     (uint16_t)rd32(rec + 8));
}

uint32_t draw_text_wide_at(uint32_t rec)
{
    return draw_text_wide(rec + 12, (uint16_t)rd32(rec), (uint16_t)rd32(rec + 4),
                          (uint16_t)rd32(rec + 8));
}

void draw_number_at(uint32_t rec)
{
    draw_number(rd32(rec + 16), (uint16_t)rd32(rec), (uint16_t)rd32(rec + 4),
                (uint16_t)rd32(rec + 8), rd32(rec + 12));
}

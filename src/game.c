/* The clock, and the video and palette routines. Each block's charge is from
   tools/charges. A conditional branch is charged as taken; where it falls
   through, the block after it charges the difference (written first in its
   sum). */
#include "game.h"
#include "mem.h"

uint8_t mem[MEM_SIZE];

int64_t Clock;
bool NoSlowdown;

#define OBJ_LAYOUT 0x04B7DAu

void charge(uint32_t block, unsigned cycles)
{
    if (!NoSlowdown)
        Clock += cycles;
    at_block(block);
}

/* $85A: fills words from start with value, (end - start) / 2 of them: one
   short of end. dbra counts 16 bits, so equal ends fill 65,536. */
void fill_words(uint32_t start, uint32_t end, uint16_t value)
{
    charge(0x00085A, 60);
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

/* Palette uploads waiting for the next vblank: four banks of 256 colours,
   each a flag word and a source pointer, 6 bytes apart. */
#define PALETTE_BANKS 0x0F496Cu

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

/* The other palette jobs in vblank are translated only while they're off,
   which is all boot reaches: on, each runs on the original from its entry.
   Each saves registers, tests its flag, and restores them. */
static void palette_job_off(uint32_t entry, uint32_t flag, unsigned test, uint32_t exit,
                            unsigned restore)
{
    if (rd16(flag)) {
        call_original(entry);
        return;
    }
    charge(entry, test);
    charge(exit, restore);
}

/* $17056 */
void palette_fade_step(void) { palette_job_off(0x017056, 0x0F4984, 106, 0x017112, 100); }

/* $17200 */
void palette_fade_out_step(void) { palette_job_off(0x017200, 0x0F498E, 90, 0x017264, 84); }

/* $172B6. On, it clobbers the interrupted code's A2 (docs/research/frame-scheduling.md);
   the original still does that, on the registers as they stand. */
void palette_blink_step(void) { palette_job_off(0x0172B6, 0x0F4996, 58, 0x01737C, 52); }

/* $173A2 */
void palette_cycle_step(void) { palette_job_off(0x0173A2, 0x0F519C, 58, 0x01743E, 52); }

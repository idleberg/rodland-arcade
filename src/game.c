#include "game.h"
#include "mem.h"

uint8_t mem[MEM_SIZE];

int64_t Clock;
bool NoSlowdown;

void charge(uint32_t block, unsigned cycles)
{
    if (!NoSlowdown)
        Clock += cycles;
    at_block(block);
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

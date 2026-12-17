#include "game.h"
#include "mem.h"

uint8_t mem[MEM_SIZE];

/* $16ED2 */
void clear_sprites(void)
{
    for (uint32_t a = SPRITE_TABLE; a < SPRITE_TABLE + SPRITE_TABLE_LEN; a += 2)
        wr16(a, rd16(SPRITE_TEMPLATE + (a & 0xF)));
}

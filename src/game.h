#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>

/* The one clock (ADR 0008): main-CPU cycles since power-on, 6 MHz. */
extern int64_t Clock;

/* The next milestone's switch that removes the slowdown. Off, and read only
   in charge() and, once it's translated, wait_vblank. */
extern bool NoSlowdown;

/* Translated code calls this at the top of each basic block, with the
   block's original address and the cycles tools/charges gives it. */
void charge(uint32_t block, unsigned cycles);

/* Defined by the host, the hybrid for now: called by charge() once the clock
   has moved on. Ends the frame there when line 240 is due, and takes the
   interrupts that are. */
void at_block(uint32_t block);

/* Translated routines, each named as in re/symbols.txt. */
void clear_sprites(void);

#endif

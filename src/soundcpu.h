#ifndef SOUNDCPU_H
#define SOUNDCPU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "soundprog.h"

/* The sound side, for either host (ADR 0011): the sound program over its own flat memory, on
   its own clock in 7 MHz sound-CPU cycles since power-on. It runs only when it's caught up, and
   stays behind main. Times passed in are main-CPU cycles since power-on. */

#define SND_STACK_DEAD 0x0EFE00u /* to the end: dead while the program polls the timer */

extern uint32_t SndPc;   /* the instruction or C block it was in when last caught up; 0 in reset */
extern int64_t SndClock; /* where it's caught up to, or while it runs, where it is */
/* What runs from a reset on, never to return: snd_reset, but for the hybrid's Musashi. */
extern void (*SndProgram)(void);

/* The program at 0, and the OKIs' samples, which aren't copied. soundcpu_power_on comes next. */
void soundcpu_init(const uint8_t *program, size_t size, const uint8_t *oki1, const uint8_t *oki2);
/* Power-on, but the RAM stays as it is. */
void soundcpu_power_on(void);

/* Runs it to the first instruction boundary, or block in C, at or after main's cycle. Safe
   inside one of main's instructions on Musashi. */
void soundcpu_run_to(int64_t cycle);
/* At line 240, once it's run up to there: the frame's audio is whole (chips.h). */
void soundcpu_line240(int64_t cycle);
/* The reset line, from main's cycle on. Released, the program starts over. */
void soundcpu_hold(bool held, int64_t cycle);

/* The host's: $40000 as the sound program reads it, at the cycle it's caught up to. */
uint16_t soundcpu_command(void);
/* $60000: its last echo, as of the cycle it's caught up to. */
uint16_t soundcpu_echo(void);

/* For what runs the program, between two of its instructions or blocks: whether it's caught up,
   and the wait until there's more to run. That doesn't come back from a reset: SndProgram starts
   over. */
bool soundcpu_caught_up(void);
void soundcpu_wait(void);
/* The host's snd_charge is this at least. */
void soundcpu_charge(uint32_t block, unsigned cycles);

/* Its bus, n bytes at a, at SndClock. */
unsigned soundcpu_read(unsigned a, int n);
void soundcpu_write(unsigned a, unsigned v, int n);

#endif

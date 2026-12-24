#ifndef SOUNDCPU_H
#define SOUNDCPU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "soundprog.h"

/* The hybrid's sound side (ADR 0011): the sound program, in C (soundprog.h) or
   on a second Musashi, over its own flat memory, on its own clock in 7 MHz
   sound-CPU cycles since power-on. It runs only when it's caught up, and stays
   behind main. Times passed in are main-CPU cycles since power-on. Never
   shipped. */

#define SND_STACK_DEAD 0x0EFE00u /* to the end: dead while the program polls the timer */
#define SND_POLL 0x0004AAu       /* main_loop's timer poll: line 240 in it makes a settled */
#define SND_POLL_END 0x0004B4u   /* sound frame */

static inline bool snd_polling(uint32_t pc) { return pc >= SND_POLL && pc <= SND_POLL_END; }

extern uint32_t SndPc; /* the instruction or C block it was in when last caught up; 0 in reset */
extern bool SndRan;    /* Musashi has run some of the sound program */
extern bool SndActive; /* Musashi's memory callbacks are the sound side's */

/* The program at 0, and the OKIs' samples, which aren't copied. Musashi must be
   initialised, and soundcpu_power_on comes next. */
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

/* $40000 as the sound program reads it, at the cycle it's caught up to. The
   host's, which may feed it from the trace. */
uint16_t soundcpu_command(void);
/* $60000: its last echo, as of the cycle it's caught up to. */
uint16_t soundcpu_echo(void);

/* Its bus, for Musashi's callbacks while SndActive. */
unsigned soundcpu_read(unsigned a, int n);
void soundcpu_write(unsigned a, unsigned v, int n);

#endif

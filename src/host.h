#ifndef HOST_H
#define HOST_H

#include <stdint.h>

#include "romset.h"

/* What runs the game: the clock's frames and interrupts, and the sound side. There are two, and
   a program links one of them: the hybrid (hybrid.h), and the release build's, all in C
   (release.c). What the game's code calls in its host is in game.h and soundprog.h. */

/* The board's timing, in main-CPU cycles. */
#define FRAME_CYCLES (406 * 263)
#define IRQ_ENTRY (44 + 9)  /* MAME's is 44 + 6..15 (docs/research/cpu-timing.md) */
#define IRQ3_AT (39 * 406)  /* line 16, from line 240 */
#define IRQ1_AT (119 * 406) /* line 96 */
/* The sound CPU's register access comes 7 sound cycles into its instruction, so one that starts
   later than that before main's access comes after it. */
#define SOUND_ACCESS 6

extern long Frame;             /* line-240 passes since power-on */
extern void (*Frontend)(void); /* called at each line 240, before IRQ 2 is taken, with
                                  the frame's audio in ChipsAudio */

/* Powers on at line 240 with both programs and the DIP word. The OKIs go on reading
   their samples from rs. */
void host_init(const romset *rs, uint16_t dsw);

/* The board's reset: both programs start over, as frame 0. RAM and the DIP
   word stay as they are. */
void host_reset(void);

/* Runs until the frontend has been called for frame last, above 0. Once per
   host_init or host_reset: it leaves the C where it was. */
void host_run(long last);

#endif

#ifndef HYBRID_H
#define HYBRID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The hybrid dev build (ADR 0009): the original boots from reset on Musashi
   over the port's mem, and each translated routine is trapped to its C by
   address. It takes IRQs 1, 2 and 3 itself, times everything on the one
   Clock (ADR 0008), and calls the frontend at each line 240. Never shipped. */

#define FRAME_CYCLES (406 * 263)
#define SYNC_WINDOW 256     /* how far sync may move line 240 from the model's */
#define WAIT_SPIN 0x000724u /* wait_vblank's spin: IRQ 2 in it makes a settled frame */
#define WAIT_END 0x000736u

/* Where the reference says the frame now running ends (ADR 0008), set by
   the frontend for parity. Zeroed, the model alone decides. */
typedef struct {
    enum { SYNC_NONE, SYNC_SETTLED, SYNC_OVERRUN } kind;
    uint32_t pc, usp;     /* SYNC_OVERRUN: where IRQ 2 interrupted the original */
    uint32_t block;       /* ...or, in C, the block holding pc */
    const uint16_t *echo; /* the reference's $80008 reads from this line 240 on */
    size_t echo_len;      /* past them, the stub echoes the last command */
    uint32_t irq_cycle;   /* the reference's IRQ 2 flag write, in cycles from this line
                             240: the clock snaps to it there; 0 leaves it */
    uint32_t wait_cycle;  /* the reference's wait_vblank entry, likewise: more than
                             SYNC_WINDOW off it, the tick's length is a model miss */
} hybrid_sync;

extern hybrid_sync Sync;
extern long Frame;             /* line-240 passes since power-on */
extern long Misses;            /* frames where sync overrode the model (model misses) */
extern long Frontier;          /* the C frontier: the last frame Musashi ran none of the main
                                  program through, frame n being from line 240 n to the next;
                                  0 if it ran from the start */
extern bool Traps;             /* run the translations; else Musashi runs everything */
extern void (*Frontend)(void); /* called at each line 240, before IRQ 2 is taken */

/* Powers on at line 240 with the main program at 0 and the DIP word. */
void hybrid_init(const uint8_t *program, size_t size, uint16_t dsw);

/* The board's reset: the main program starts over, as frame 0. RAM and the DIP
   word stay as they are. */
void hybrid_reset(void);

/* Runs until the frontend has been called for frame last, above 0. Once per
   hybrid_init or hybrid_reset: it leaves the C where it was. */
void hybrid_run(long last);

#endif

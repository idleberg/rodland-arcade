#ifndef HYBRID_H
#define HYBRID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "romset.h"

/* The hybrid dev build (ADR 0009): the original boots from reset on Musashi
   over the port's mem, and each translated routine is trapped to its C by
   address. It takes IRQs 1, 2 and 3 itself, times everything on the one
   Clock (ADR 0008), and calls the frontend at each line 240. The sound program
   runs beside it (soundcpu.h), caught up at each command, echo read and reset
   and at each line 240 (ADR 0011). Never shipped. */

#define FRAME_CYCLES (406 * 263)
#define SYNC_WINDOW 256     /* how far sync may move line 240 from the model's */
#define WAIT_SPIN 0x000724u /* wait_vblank's spin: IRQ 2 in it makes a settled frame */
#define WAIT_END 0x000736u

/* A change of $84300 bit 4, which holds the sound CPU in reset. */
typedef struct {
    bool held;
    uint32_t cycle; /* from line 240 */
} hybrid_hold;

/* Where the reference says the frame now running ends (ADR 0008), set by
   the frontend for parity. Zeroed, the model alone decides. */
typedef struct {
    enum { SYNC_NONE, SYNC_SETTLED, SYNC_OVERRUN } kind;
    uint32_t pc, usp;        /* SYNC_OVERRUN: where IRQ 2 interrupted the original */
    uint32_t block;          /* ...or, in C, the block holding pc */
    const uint16_t *echo;    /* the reference's $80008 reads from this line 240 on */
    size_t echo_len;         /* past them, main reads the sound side's own echo */
    size_t echo_left;        /* through the trace's end */
    const uint16_t *command; /* its sound CPU's $40000 reads, likewise */
    size_t command_len;
    size_t command_left;      /* through the trace's end; past them, it reads main's own command */
    const hybrid_hold *reset; /* its sound resets, likewise */
    size_t reset_len;
    bool traced;         /* this is from a trace: main's own resets don't count */
    uint32_t snd_pc;     /* its sound PC at the line 240 that ends the frame */
    uint32_t irq_cycle;  /* the reference's IRQ 2 flag write, in cycles from this line
                            240: the clock snaps to it there; 0 leaves it */
    uint32_t wait_cycle; /* the reference's wait_vblank entry, likewise: more than
                            SYNC_WINDOW off it, the tick's length is a model miss */
} hybrid_sync;

extern hybrid_sync Sync;
extern long Frame;    /* line-240 passes since power-on */
extern long Misses;   /* frames where sync overrode the model (model misses) */
extern long Frontier; /* the C frontier: the last frame Musashi ran none of the main
                         program through, frame n being from line 240 n to the next;
                         0 if it ran from the start */

/* The sound side. The last three need a trace. */
extern bool SndPolling;      /* at the last line 240 it was in its timer poll: settled */
extern long SndFrontier;     /* its C frontier */
extern long Handshakes;      /* the commands main has sent, a repeated send counted once */
extern long SndMisses;       /* frames where only one of the two sound programs was polling */
extern long SndSettled;      /* frames where the reference's was */
extern long HandshakeMisses; /* where sync overrode a command, an echo or a reset's frame */

extern bool Traps;             /* run the translations; else Musashi runs everything */
extern void (*Frontend)(void); /* called at each line 240, before IRQ 2 is taken, with
                                  the frame's audio in ChipsAudio */

/* Powers on at line 240 with both programs and the DIP word. The OKIs go on reading
   their samples from rs. */
void hybrid_init(const romset *rs, uint16_t dsw);

/* The board's reset: both programs start over, as frame 0. RAM and the DIP
   word stay as they are. */
void hybrid_reset(void);

/* Runs until the frontend has been called for frame last, above 0. Once per
   hybrid_init or hybrid_reset: it leaves the C where it was. */
void hybrid_run(long last);

#endif

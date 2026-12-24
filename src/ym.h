#ifndef YM_H
#define YM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The board's YM2151 (ymfm), timed on the sound clock (ADR 0011). Its timers
   and busy flag are deadlines in 7 MHz sound-CPU cycles since power-on, so a
   read sees them as they are at its own cycle, now. Calls come in order. */
void ym_reset(void);
/* port 0: the register to write; port 1: its value. */
void ym_write(unsigned port, uint8_t value, int64_t now);
/* Bit 0 timer A's flag, bit 1 timer B's, bit 7 busy. */
uint8_t ym_status(int64_t now);
/* The next n samples, one per 128 cycles, left and right, each from -1 to 1. It leaves
   the timers and the busy flag alone, so nothing has to be rendered for them. */
void ym_render(float (*out)[2], int n);

#ifdef __cplusplus
}
#endif

#endif

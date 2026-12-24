#ifndef CHIPS_H
#define CHIPS_H

#include <stdbool.h>
#include <stdint.h>

/* The board's sound chips, the YM2151 and the two OKIs, as they sound (ADR 0011):
   each is rendered up to every write it gets, at its native rate, into its buffer of
   the frame. Times are in 7 MHz sound-CPU cycles since power-on, and come in order. */

#define CHIPS_YM_CYCLES 128  /* a sample: 54,687.5 Hz */
#define CHIPS_OKI_CYCLES 231 /* 30,303 Hz */
/* A frame is 124,575 cycles, so up to 974 samples and 540, and a few more where the sound
   program is caught up to past line 240. */
#define CHIPS_YM_MAX 1024
#define CHIPS_OKI_MAX 576

typedef struct {
    float ym[CHIPS_YM_MAX][2];   /* left and right, 1 is full scale */
    float oki[2][CHIPS_OKI_MAX]; /* mono; 1 is one voice's full scale, and there are four */
    int ym_len, oki_len[2];
} chips_audio;

/* The frame's audio, whole from chips_line240 until the next call here. */
extern chips_audio ChipsAudio;
/* Set before power-on. Off, as in parity, the chips take their writes but render nothing. */
extern bool ChipsRender;

/* The chips at power-on, at cycle 0, with each OKI's 256 KB of samples, which aren't copied. */
void chips_power_on(const uint8_t *oki1, const uint8_t *oki2);
/* The board's reset line, pulled or let go: every chip falls silent. */
void chips_reset(int64_t now);
/* As ym_write. The status is read with ym_status. */
void chips_ym_write(unsigned port, uint8_t value, int64_t now);
/* A byte to OKI 0 or 1's command register. */
void chips_oki_write(unsigned chip, uint8_t value, int64_t now);
/* Ends the frame, rendered up to now. */
void chips_line240(int64_t now);

#endif

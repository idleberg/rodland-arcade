/* The OKI M6295 (docs/research/sound-chip-cores.md), with what this board uses: no
   banks, and no status, which MAME's driver hides from the program.

   SPDX-License-Identifier: BSD-3-Clause (see THIRD-PARTY-NOTICES.txt)
   Ported from MAME:
   src/devices/sound/okim6295.cpp (copyright-holders: Mirko Buffoni, Aaron Giles);
   src/devices/sound/okiadpcm.cpp (copyright-holders: Andrew Gardner, Aaron Giles). */
#include "oki.h"

#include <string.h>

#define STEPS 49

/* 16 * 1.1^n, rounded down. */
static const int Steps[STEPS] = {
    16,  17,  19,  21,  23,  25,  28,  31,  34,  37,  41,   45,   50,   55,   60,  66,  73,
    80,  88,  97,  107, 118, 130, 143, 157, 173, 190, 209,  230,  253,  279,  307, 337, 371,
    408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552};
static const int StepMoves[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
/* By attenuation, about 3 dB each; the rest are silent. */
static const uint8_t Volumes[16] = {32, 22, 16, 11, 8, 6, 4, 3, 2};

void oki_reset(oki *o, const uint8_t *rom)
{
    memset(o, 0, sizeof *o);
    o->rom = rom;
    o->phrase = -1;
}

static uint32_t address(const uint8_t *p)
{
    return ((uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]) & (OKI_ROM_SIZE - 1);
}

void oki_write(oki *o, uint8_t value)
{
    if (o->phrase >= 0) { /* a voice's bit in the high half, the attenuation in the low */
        const uint8_t *entry = o->rom + 8 * o->phrase;
        uint32_t start = address(entry), stop = address(entry + 3);
        for (int v = 0; v < 4; v++) {
            if (!(value >> (4 + v) & 1) || o->voice[v].next < o->voice[v].end || start >= stop)
                continue; /* one that's playing goes on */
            o->voice[v].next = 2 * start, o->voice[v].end = 2 * (stop + 1);
            o->voice[v].signal = o->voice[v].step = 0;
            o->voice[v].volume = Volumes[value & 15];
        }
        o->phrase = -1;
    } else if (value & 0x80)
        o->phrase = value & 0x7F;
    else
        for (int v = 0; v < 4; v++) /* a stop, with the voices' bits from bit 3 */
            if (value >> (3 + v) & 1)
                o->voice[v].next = o->voice[v].end;
}

static int clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

void oki_render(oki *o, float *out, int n)
{
    memset(out, 0, (size_t)n * sizeof *out);
    for (int v = 0; v < 4; v++)
        for (int i = 0; i < n && o->voice[v].next < o->voice[v].end; i++) {
            uint32_t at = o->voice[v].next++;
            int nibble = o->rom[at / 2] >> (at & 1 ? 0 : 4) & 15, s = Steps[o->voice[v].step];
            int move =
                s / 8 + (nibble & 4 ? s : 0) + (nibble & 2 ? s / 2 : 0) + (nibble & 1 ? s / 4 : 0);
            o->voice[v].signal =
                clamp(o->voice[v].signal + (nibble & 8 ? -move : move), -2048, 2047);
            o->voice[v].step = clamp(o->voice[v].step + StepMoves[nibble & 7], 0, STEPS - 1);
            out[i] += (float)(o->voice[v].signal * o->voice[v].volume) / (2048 * 32);
        }
}

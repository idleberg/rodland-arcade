#ifndef OKI_H
#define OKI_H

#include <stdbool.h>
#include <stdint.h>

/* An OKI M6295: four voices that play ADPCM phrases from its sample ROM. */

#define OKI_ROM_SIZE 0x40000u

typedef struct {
    const uint8_t *rom;
    int phrase; /* chosen by the last write, which the next starts; or -1 */
    struct {
        uint32_t next, end; /* in nibbles; it's silent once they meet */
        int signal, step;
        int volume; /* of 32 */
    } voice[4];
} oki;

/* Every voice silent. */
void oki_reset(oki *o, const uint8_t *rom);
/* The command register. */
void oki_write(oki *o, uint8_t value);
/* The next n samples: the sum of the voices, each from -1 to 1. */
void oki_render(oki *o, float *out, int n);

#endif

#ifndef ROMSET_H
#define ROMSET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* One Rod-Land romset, as the boards see it. Every 16-bit image is big-endian. */
typedef struct {
    const char *set;          /* MAME set name the files matched */
    uint8_t main[0x60000];    /* 68000 program, decrypted */
    uint8_t sound[0x20000];   /* sound 68000 program */
    uint8_t scroll1[0x80000]; /* scroll layer graphics, unmangled */
    uint8_t scroll2[0x80000];
    uint8_t scroll3[0x20000];
    uint8_t sprites[0x80000]; /* unmangled */
    uint8_t oki1[0x40000];    /* samples */
    uint8_t oki2[0x40000];
    uint8_t prom[0x200]; /* priority */
} romset;

/* SHA-1 of data as 40 lowercase hex digits and a NUL. */
void sha1(const void *data, size_t size, char hex[41]);

/* Loads the romset from the files anywhere under dir, matched by SHA-1 whatever
   their names, and in zips too. On failure returns false and puts the reason in err. */
bool romset_load(const char *dir, romset *rs, char *err, size_t errlen);

#endif

#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>

#include "romset.h"

#define SCREEN_W 256
#define SCREEN_H 224

/* The display (ADR 0004). Call it at every line 240, in order, before IRQ 2:
   it draws the frame that ends there from mem into out, as 0xRRGGBB, then
   takes the sprites that the next frames show. A NULL out skips the drawing
   but keeps the sprites going. */
void video_frame(const romset *rs, uint32_t out[SCREEN_H][SCREEN_W]);

/* A character of the game's font, layer 3's tiles by ASCII code, in one of that layer's
   colours, as 0xAARRGGBB: opaque, or 0. All from the ROM: the game fades palette RAM. */
void video_glyph(const romset *rs, unsigned c, unsigned colour, uint32_t out[8][8]);

#endif

#ifndef COVER_H
#define COVER_H

#include <stdint.h>

/* For tools/coverage: the blocks the C has charged in this process, main's and the sound
   program's, and the instructions of main's that Musashi ran in their place. They go to the
   file $RODLAND_COVERAGE names when it exits, if it's set. Called by the hosts that check
   the C against the original: the hybrid and the differential tests. Never shipped. */
enum cover_what { COVER_MAIN, COVER_SOUND, COVER_ORIGINAL };
void cover(enum cover_what what, uint32_t addr);

#endif

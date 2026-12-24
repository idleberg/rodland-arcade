/* The hybrid as dev play runs it: no trace, so the two programs only have each
   other. Needs the romset: 77 (skip) without it. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

#include <SDL3/SDL.h>

#include "hybrid.h"
#include "mem.h"

#define SOUND_ECHO 0x0F301Eu /* what main last read from $80008 */
#define LAST 1740

static uint16_t Echo[LAST + 1]; /* by line 240 of each frame */

static void line240(void)
{
    wr16(IO_SYSTEM, 0xFFFF);
    wr16(IO_P1, 0x00FF);
    wr16(IO_P2, 0xFFFF);
    Echo[Frame] = rd16(SOUND_ECHO);
}

/* The first demo resets the sound CPU in frame 1726. MAME's main program goes on
   reading the echo from before that, $001A, giving up three times, while the
   sound program clears its RAM. The demo's own $0014 comes back in frame 1733. */
static void test_after_a_sound_reset_the_echo_takes_as_long_as_in_mame(void)
{
    assert(Echo[1727] == 0x001A);
    assert(Echo[1733] == 0x001A);
    assert(Echo[1734] == 0x0014);
}

int main(void)
{
    static romset rs;
    char err[1024];
    const char *dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir) {
        puts("hybrid: skipped, no romset (RODLAND_ROMSET)");
        return 77;
    }
    if (!romset_load(dir, &rs, err, sizeof err)) {
        fprintf(stderr, "hybrid: %s\n", err);
        return 1;
    }
    Frontend = line240;
    hybrid_init(&rs, 0xBFFF);
    hybrid_run(LAST);
    test_after_a_sound_reset_the_echo_takes_as_long_as_in_mame();
    return 0;
}

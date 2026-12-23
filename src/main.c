/* Dev play: the game in the shell, on the hybrid (ADR 0009). Never shipped.
   usage: rodland_dev [the ROM's folder] */
#include <limits.h>

#include <SDL3/SDL_main.h>

#include "hybrid.h"
#include "shell.h"

#define DSW 0xB8FF /* MAME's defaults, but free play */

int main(int argc, char **argv)
{
    static romset rs;
    shell_config(NULL);
    if (!shell_rom(argc > 1 ? argv[1] : NULL, &rs) || !shell_open(&rs)) {
        shell_close();
        return 1;
    }
    hybrid_init(rs.main, sizeof rs.main, DSW);
    Frontend = shell_line240;
    if (setjmp(ShellExit) != SHELL_QUIT) {
        hybrid_reset(); /* after F3; at first it's done already */
        hybrid_run(LONG_MAX);
    }
    shell_close();
    return 0;
}

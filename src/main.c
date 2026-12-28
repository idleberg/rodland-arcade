/* The game in the shell, on the host it's linked with (src/host.h): rodland ships, and
   rodland_dev, on the hybrid, never does.
   usage: rodland [the ROM's folder] */
#include <limits.h>

#include <SDL3/SDL_main.h>

#include "game.h"
#include "host.h"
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
    host_init(&rs, DSW);
    Frontend = shell_line240;
    FreePlayContinue = true;
    if (setjmp(ShellExit) != SHELL_QUIT) {
        host_reset(); /* after F3; at first it's done already */
        host_run(LONG_MAX);
    }
    shell_close();
    return 0;
}

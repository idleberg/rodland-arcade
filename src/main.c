/* The game in the shell, on the host it's linked with (src/host.h): rodland ships, and
   rodland_dev, on the hybrid, never does.
   usage: rodland [the ROM's folder] [--host [port] [--delay <frames>] | --join <address>[:port]] */
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "game.h"
#include "host.h"
#include "net.h"
#include "shell.h"

#define DSW 0xB8FF /* MAME's defaults, but free play */

typedef struct {
    const char *rom;
    const char *join; /* the netplay host's address */
    bool host;
    uint16_t port;
    int delay;
} options;

/* False if they make no sense. */
static bool read_options(int argc, char **argv, options *o)
{
    for (int i = 1; i < argc; i++) {
        const char *next = i + 1 < argc ? argv[i + 1] : "";
        if (!strcmp(argv[i], "--host")) {
            o->host = true;
            if (*next && !next[strspn(next, "0123456789")]) { /* or it's the ROM's folder */
                if (!(o->port = net_port(next)))
                    return false;
                i++;
            }
        } else if (!strcmp(argv[i], "--delay")) {
            char *end;
            long delay = strtol(next, &end, 10);
            if (*end || delay < 1 || delay > NET_MAX_DELAY)
                return false;
            o->delay = (int)delay;
            i++;
        } else if (!strcmp(argv[i], "--join") && *next) {
            o->join = next;
            i++;
        } else if (argv[i][0] == '-' || o->rom)
            return false;
        else
            o->rom = argv[i];
    }
    return !(o->host && o->join) && (o->host || o->delay == NET_AUTO_DELAY);
}

int main(int argc, char **argv)
{
    static romset rs;
    options o = {.port = NET_PORT, .delay = NET_AUTO_DELAY};
    if (!read_options(argc, argv, &o)) {
        SDL_Log("usage: rodland [the ROM's folder] [--host [port] [--delay <frames>] | --join "
                "<address>[:port]]\nThe port is 1 to 65535, and the delay 1 to %d.",
                NET_MAX_DELAY);
        return 2;
    }
    shell_config(NULL);
    if (!shell_rom(o.rom, &rs) || !shell_open(&rs)) {
        shell_close();
        return 1;
    }
    if (o.host)
        shell_net_host(o.port, o.delay);
    if (o.join)
        shell_net_join(o.join);
    switch (setjmp(ShellExit)) {
    case 0:
    case SHELL_LAUNCH: /* a network game is over */
        shell_launch();
        host_init(&rs, DSW);
        Frontend = shell_line240;
        NoSlowdown = RODLAND_NO_SLOWDOWN;
        FastTransition = RODLAND_FAST_TRANSITION;
        SteadyEnemies = RODLAND_STEADY_ENEMIES;
        FreePlayContinue = true; /* fall through */
    case SHELL_RESET:
        host_reset(); /* at first it's done already */
        host_run(LONG_MAX);
    }
    shell_close();
    return 0;
}

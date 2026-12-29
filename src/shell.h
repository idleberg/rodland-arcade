#ifndef SHELL_H
#define SHELL_H

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>

#include "romset.h"

/* The shell (ADR 0012): the window, the sound, the inputs and the pace
   around the game. */

/* Reads the config at file, or if that's NULL, at its place in SDL's preferences
   folder. The shell saves its changes there. The high scores are in hiscores.dat beside it: from
   here on, each boot has them in place of the ROM's, and a new one is saved when its name entry
   ends or the game is left during it. Not so in a network game. Comes first. */
void shell_config(const char *file);

/* Loads the ROM from dir if it's not NULL, else from RODLAND_ROMSET, else from the
   config's path, whichever is there first. With none, or if it doesn't load,
   asks for a folder until one does, and saves that in the config. False if the
   player cancels. Comes before shell_open. */
bool shell_rom(const char *dir, romset *rs);

/* Opens the window on a game that draws from rs. False, with the reason
   logged, if it can't. */
bool shell_open(const romset *rs);
void shell_close(void);

/* Opens a network game (ADR 0014), for the next shell_launch to wait in: as the netplay host, on
   a port and with a delay as net_host takes them, or as the joiner of the one at an address, as
   net_join takes it. If it can't be opened, that launch screen says why. Comes after
   shell_open. */
void shell_net_host(uint16_t port, int delay);
void shell_net_join(const char *address);

/* Shows the launch screen until PLAY, or until a network game has its other player, whether it was
   opened with these or on the launch screen itself. Returns the DIP word, with the episode from
   the options: in a network game, from the netplay host's. host_init comes next, which both
   machines need: a reset would keep the RAM. Quitting doesn't come back: it longjmps to ShellExit
   with SHELL_QUIT. */
uint16_t shell_launch(void);

/* The host's line-240 call: shows the frame, queues its audio, waits for the
   next one's time and reads the inputs into mem. In a network game it also waits for the other
   player's, and leaves an input log of both beside the config. F3, quitting and a
   network game's end don't come back to the game, which can't otherwise leave a scene loop: they
   longjmp to ShellExit, which main sets, with one of these. */
enum { SHELL_RESET = 1, SHELL_QUIT, SHELL_LAUNCH };
extern jmp_buf ShellExit;
void shell_line240(void);

#endif

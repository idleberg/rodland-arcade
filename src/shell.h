#ifndef SHELL_H
#define SHELL_H

#include <setjmp.h>
#include <stdbool.h>

#include "romset.h"

/* The shell (ADR 0012): the window, the sound, the inputs and the pace
   around the game. */

/* Reads the config at file, or if that's NULL, at its place in SDL's preferences
   folder. The shell saves its changes there. Comes first. */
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

/* Shows the launch screen until PLAY. Comes before the host is initialised. Quitting
   doesn't come back: it longjmps to ShellExit with SHELL_QUIT. */
void shell_launch(void);

/* The host's line-240 call: shows the frame, queues its audio, waits for the
   next one's time and reads the inputs into mem. F3 and quitting don't come
   back to the game, which can't otherwise leave a scene loop: they longjmp to
   ShellExit, which main sets, with one of the two. */
enum { SHELL_RESET = 1, SHELL_QUIT };
extern jmp_buf ShellExit;
void shell_line240(void);

#endif

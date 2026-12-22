# 13: Dev play and the shell core

Status: needs-triage

**What to build:** Milestone 1's ticket 11, piece 1: the game plays in a window on the hybrid dev build. The details are in ticket 11's resolution and ADRs 0012 and 0013.

- The plain `main`, and the one line-240 call in `src/shell.c`: present, poll input, pace.
- The display: square pixels, integer scale, nearest-neighbour, black bars, 3× window, desktop fullscreen on F11 and Alt+Enter.
- The keyboard and gamepad defaults, and the cabinet keys: 1 and 2 for START, F3 for reset. There are no coin, service coin or service switch keys, and a gamepad's Back does nothing.
- The game always runs on free play: `DSW` is `$B8FF`, MAME's defaults with coin A at 0.
- Pacing by SDL's timer at 56.19 Hz, with VSync on. The audio device takes over in ticket 20.
- The ROM lookup: the command line, `RODLAND_ROMSET`, the config's path, then the box and the folder dialog, with ticket 11's wording.
- Reset and quit back to `main` through `longjmp`.
- A dev-play executable that links the hybrid. Musashi stays out of release (ADR 0009).

**Blocked by:** 12 (Display model).

- [ ] Dev play runs the game from power-on in a window, from the keyboard and from a gamepad.
- [ ] Each of the four ROM lookups finds the ROM, and a folder without it gets ticket 11's message.
- [ ] Reset and quit work from the cabinet keys and the window.
- [ ] `mise run test` passes.

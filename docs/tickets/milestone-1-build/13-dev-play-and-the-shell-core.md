# 13: Dev play and the shell core

Status: ready-for-human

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

- [x] Dev play runs the game from power-on in a window, from the keyboard and from a gamepad.
- [ ] Each of the four ROM lookups finds the ROM, and a folder without it gets ticket 11's message.
- [x] Reset and quit work from the cabinet keys and the window.
- [x] `mise run test` passes.

## Comments

**2026-12-23, implementation:** the shell is `src/shell.c`, and dev play is `rodland_dev`, which `mise run play` starts. It replaces the `rodland` target, which only opened a black window: ticket 28 brings that name back without Musashi.

- **Present, pace, poll.** Ticket 11 lists polling before pacing. Polling last gives the next frame the latest inputs.
- **A display under 56 Hz** would slow the game through VSync, so the shell drops a picture whenever it's a whole frame behind.
- **The first ROM lookup that's set is the one used.** If it doesn't load, its message comes up and then the dialog; the later lookups aren't tried.
- **The config** is `config.txt` in SDL's preferences folder, with one key, `rom`, for now. Ticket 15 takes over reading and writing it, since a save rewrites the whole file.
- **Reset** keeps RAM. From the middle of the demo it comes to the same memory as a power-on, byte for byte (`shell_data`).
- **Checked here:** attract in the real window on macOS, at 6× on a Retina display. Headless, a scripted keyboard and a virtual gamepad each started a game and reached round 1, at 56.2 Hz. The four lookups and both messages, with the box and the dialog faked.
- **Still to check by hand:** playing with a real keyboard and gamepad; the real message box and folder dialog; F3, the close button and Cmd+Q; F11, Alt+Enter and the green button. Not run here: CI on Linux and Windows.

# 15: Config and menu

Status: needs-triage

**What to build:** Milestone 1's ticket 11, piece 3, as its resolution describes:

- the config, `key = value` lines in SDL's preferences folder for `rodland-arcade`, with bad lines skipped and logged;
- the menu drawn in the game window, opened by Esc, the Guide button or losing focus, which pauses the game;
- remapping;
- the DIP switches with MAME's names and defaults, difficulty labelled as the program reads it, and SW2 1–2 shown as unused (ticket 09);
- the service switch, reset and quit as menu items.

**Blocked by:** 13 (Dev play and the shell core).

- [ ] The config round-trips: parsed, defaults on bad lines, written back. This test runs in CI.
- [ ] Every menu entry works from the keyboard and from a gamepad alone, in fullscreen.
- [ ] A DIP change in the menu changes the live `DSW` word at once.
- [ ] `mise run test` passes.

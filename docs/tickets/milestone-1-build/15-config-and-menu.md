# 15: Config and menu

Status: needs-triage

**What to build:** Milestone 1's ticket 11, piece 3, as its resolution and its 2026-12-22 comment describe:

- the config, `key = value` lines in SDL's preferences folder for `rodland-arcade`, with bad lines skipped and logged;
- the menu drawn in the game window, opened by Esc, the Guide button or losing focus, which pauses the game;
- remapping;
- reset and quit as menu items. Reset boots the game again.

There are no DIP switches in the menu. `DSW` is fixed at `$B8FF`: free play, 3 lives, episode 1 (Down ×3 on the start screen still picks episode 2), Normal difficulty, demo sounds on, flip off. None of them can be changed for now (upcoming features: [milestone 1's map](../milestone-1/map.md)).

**Blocked by:** 13 (Dev play and the shell core).

- [ ] The config round-trips: parsed, defaults on bad lines, written back. This test runs in CI.
- [ ] Every menu entry works from the keyboard and from a gamepad alone, in fullscreen.
- [ ] `mise run test` passes.

# 15: Config and menu

Status: ready-for-human

**What to build:** Milestone 1's ticket 11, piece 3, as its resolution and its 2026-12-22 comment describe:

- the config, `key = value` lines in SDL's preferences folder for `rodland-arcade`, with bad lines skipped and logged;
- the menu drawn in the game window, opened by Esc, the Guide button or losing focus, which pauses the game;
- remapping;
- reset and quit as menu items. Reset boots the game again.

There are no DIP switches in the menu. `DSW` is fixed at `$B8FF`: free play, 3 lives, episode 1 (Down ×3 on the start screen still picks episode 2), Normal difficulty, demo sounds on, flip off. None of them can be changed for now (upcoming features: [milestone 1's map](../milestone-1/map.md)).

**Blocked by:** 13 (Dev play and the shell core).

- [x] The config round-trips: parsed, defaults on bad lines, written back. This test runs in CI.
- [ ] Every menu entry works from the keyboard and from a gamepad alone, in fullscreen.
- [x] `mise run test` passes.

## Comments

**2026-12-24, implementation:** the config is `src/config.c`, and the menu is in `src/shell.c`.

- **Entries:** Resume, Controls, Fullscreen, Reset, Quit. Fullscreen is the only video setting, so it's in the main menu rather than on a Video page. Volume comes with ticket 20.
- **Fullscreen is saved** however it's toggled (the menu, F11, Alt+Enter, the window's own button), and holds at the next launch.
- **Controls** has one row for each control. Its next press binds either a key or a button, so neither device can get stuck; Esc or Guide leaves it as it was. Esc, F3, F11 and Guide can't be bound, and the D-pad only to its own directions.
- **Nothing is bound twice.** If another control had the key or button, the two swap. Keys swap across both players, buttons within one. If the other control can't have the old one, it's left unbound (`-`): binding Up to South does that to button 1, because button 1 can't be on the D-pad.
- **Beyond the ticket:** Defaults, on the Controls page, puts back every key and button. A button still held when the menu closes doesn't reach the game until it's pressed again.
- **Labels** follow the keyboard's layout and the gamepad's own print. The config has SDL's names, which are by position.
- **Checked here:** headless, every entry from pushed key events and from pushed gamepad events. In the real window on macOS, the menu worked in fullscreen from both, and toggling fullscreen didn't lose focus, which would have opened it.
- **Still to check by hand:** every entry in fullscreen with a real keyboard, then with a real gamepad alone, its Guide button included. Not run here: CI on Linux and Windows.

**2026-12-27, the entries have changed:** the list of entries above is out of date. The main list is now Resume, Options, Reset, Quit. Options has Fullscreen, Volume and Controls, and Controls shows one player at a time. See [menu-look 02](../menu-look/02-the-menu-laid-out-like-the-amiga-ports.md). The open box, every entry by hand in fullscreen, is for these entries.

# 02: A launch screen before the game

Status: ready-for-agent

**What to build:** The game opens on a launch screen, like the Amiga port's (`../rodland-amiga`), instead of booting right away. PLAY boots the game as today. Netplay needs a place to start from and to come back to, and this is it.

    PLAY
    OPTIONS
    QUIT

- **It's the menu with another main list**, on black instead of over the paused game: the same font, colours, spacing and keys, from the keyboard or a gamepad. The code is the menu's too, not a second copy.
- **OPTIONS** opens the pages the menu already has: Fullscreen, Volume and Controls. They're saved as now.
- **QUIT, and Back on the first list**, end the program.
- **It comes after the ROM is loaded**, since the font is read from it, and before the host is initialised. The game's own clock starts at PLAY.
- **PLAY's button isn't a press in the game.** One that's still held waits for its release, as when the menu closes.
- **F3 and losing focus do nothing here.** F11 and Alt+Enter still toggle fullscreen.
- **A ROM folder on the command line** doesn't skip it.
- **The menu in a local game stays as it is:** it pauses the game, and has RESUME, OPTIONS, RESET and QUIT.
- **The shell gets a third way out of the game**, back to the launch screen, beside reset and quit. Nothing uses it until ticket 03, so add it there if that's simpler.

Left out:

- Going back to the launch screen from a local game.
- The mouse, which the menu doesn't have either.
- Difficulty and service mode, which stay on [milestone 1's map](../milestone-1/map.md).

**Blocked by:** None (can start immediately).

- [ ] The game opens on PLAY, OPTIONS and QUIT, and boots only at PLAY.
- [ ] Every entry works from the keyboard alone and from a gamepad alone, headless in `test_shell`.
- [ ] A button held on PLAY doesn't reach the game until it's pressed again.
- [ ] A setting changed here holds in the game and at the next launch.
- [ ] The menu in a local game works as before, and still pauses.
- [ ] The dev build has the launch screen too.
- [ ] The README describes the launch screen, and `GLOSSARY.md` has it, apart from Menu.
- [ ] `mise run test` passes.

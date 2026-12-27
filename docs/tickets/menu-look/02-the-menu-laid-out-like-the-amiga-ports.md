# 02: The menu laid out like the Amiga port's

Status: done

**What to build:** The menu gets the pages, spacing and keys of the Amiga port's launch screen (`../rodland-port`): a short main list, an OPTIONS page with the `<VALUE>` lines, and a Controls page that shows one player at a time.

    main             OPTIONS               CONTROLS

    RESUME           FULLSCREEN <OFF>      PLAYER <1>
    OPTIONS          VOLUME     <100>      UP    UP           DPUP
     RESET           CONTROLS              DOWN  DOWN         DPDOWN
     QUIT                                  ... LEFT, RIGHT, BTN 1, BTN 2, START
                                           DEFAULTS

- **Layout:** the lines are 16 px apart, and the stack is centred on the picture's middle, y = 112. The main list is centred line by line. The other pages' lines start at one column.
- **Values:** left and right change the line's value, and so does picking it. Volume still stops at 0 and 100. On other lines, left and right do nothing.
- **`PLAYER <1>`** switches the page to the other player's controls.
- **Pick** is Return, Space and the gamepad's Start too, besides Z and South.
- **Back** is Esc, East or Guide, as now. It goes to the page before, on the line you left, and closes the menu from the main list. The Back line goes, and so do the two help lines: the Amiga port has neither.
- **Binding a control** works as now. The line says PRESS A KEY OR BUTTON, and the hint that Esc or Guide leaves it as it was stands below the stack.

Left out: pointing and clicking with the mouse, which the Amiga port's launch screen has.

**Blocked by:** 01 (The menu in the game's own font).

- [x] Every entry on the three pages works from the keyboard alone and from a gamepad alone, headless in `test_shell`.
- [x] Return, Space and Start pick. One that's still held when the menu closes isn't also a press in the game.
- [x] Both players' controls can be changed, and DEFAULTS puts back both players'.
- [x] Nothing overlaps or runs off the picture, seen with the longest labels (KEYPAD ENTER, RIGHTSHOULDER) and while binding.
- [x] The README has the pick keys, and says Controls is under Options.
- [x] Ticket 15 of milestone 1's build has a dated comment pointing here, as its list of entries is out of date.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** the pages are in `src/shell.c`, and `test_shell` reads each one back whole from the window.

- **Picking a value** is the same as right: volume goes up by 10 and stays at 100.
- **Each page keeps its line** while the menu is open, going in as well as back, as on the Amiga port's launch screen. So does `PLAYER`. Opening the menu starts again at RESUME.
- **Reset holds the button back too.** Before, Start still held after picking RESET was a press in the game as it booted.
- **The Controls page starts at the picture's left edge**, because `START KEYPAD ENTER RIGHTSHOULDER` takes all 32 columns.
- **Checked with the ROM:** pictures of all three pages over the paused game, with both players' controls, the longest labels, and while binding.
- **Not checked:** a real gamepad by hand, and CI on Linux and Windows.

**2026-12-27, the main list has changed:** its lines start at one column too, instead of each being centred, which looked uneven. The list as a whole is still in the middle.

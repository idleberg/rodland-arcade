# 01: The menu in the game's own font

Status: done

**What to build:** The menu keeps its pages, entries and keys, but it's drawn in the font of the start screen's PUSH 1P OR 2P BUTTON instead of SDL's debug font. The selected line is in that text's green and the others are in its pink, over the paused game, dimmed as now. The white bar goes.

- **The font** is layer 3's 8×8 tiles, by ASCII code. The start screen's text ($7962 and $7984) blinks between layer 3's colours 0 (green) and 1 (pink). Colour 2, white to blue-grey, is for the lines that can't be selected: the help lines, the binding hint and the PLAYER headings.
- **It's read from the loaded ROM** at run time (ADR 0002). The colours come from the program ROM's palette at $475BA, 32 bytes a colour, not from palette RAM, which the game fades.
- **Everything is in capitals:** the font has no lowercase. It has A–Z, 0–9 and `< > [ ] - . , : ; ! ? / =`. The other ASCII places are blank or hold other pictures.
- **What the font lacks**, such as `'`, `#` or `Ö` in a key's name, is drawn in SDL's debug font, in white, so every key keeps its label.
- **Options with several values** read `<VALUE>`, as on the Amiga port's launch screen (`../rodland-port`). The value is padded inside the brackets so they don't move, words to the left and numbers to the right: `<ON >`, `<OFF>`, `<100>`, `< 90>`. There's no `%` in the font, so volume goes without.

**Blocked by:** None (can start immediately).

- [x] The selected line is green and the others are pink, on both pages. A test checks it in CI, without the ROM.
- [x] With the ROM, the menu's font and both colours match the start screen's own text, seen in pictures of the two.
- [x] Fullscreen and volume read `<VALUE>`, and the brackets stay put as the value changes.
- [x] A key whose name has a character the font lacks still shows its whole label.
- [x] ADR 0012 says the menu is in the game's font, and what SDL's is still for.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** `video_glyph` in `src/video.c` reads a character from the ROM, and `text` in `src/shell.c` draws the menu's lines with it.

- **The test's ROM is made up:** each tile's pixels are its ASCII code's bits, so `test_shell` reads the menu's text and colours back from the window.
- **Checked against the ROM:** pictures of the start screen in both colours, and of both menu pages. The letters they share (R, S, U and T) are the same pixel for pixel.
- **`<`, `>` and `-` are white on every line:** the font draws them only in its first pen, which is white in all three colours.
- **The digits differ from the start screen's:** its 1P and 2P use two others, at `d` and `e`. The menu has the ones at `0` to `9`.
- **Labels longer than 12 characters are still cut**, as before.
- **Not run here:** CI on Linux and Windows.

# 35: Episode 1, the EXTRA bonus and the rounds up to 11

Status: done

**What to build:** `episode1` runs in C up to its second special round: the EXTRA bonuses (`$5818`, `$6694`), whose sprite trails need the display model, the enemies' kinds that rounds 4 to 11 bring in (`$155xx`–`$158xx`), and what a player who's out shows (`$EA2A`). It's about 1,320 instructions, most of them the bonus.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 34 (Special rounds, the collisions and the balls).

- [x] `episode1`'s C frontier is at or past 23865.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** the bonus is in `src/session.c`, the enemies' new routines in `src/enemies.c`, and the start of the second boss in `src/bosses.c`.

- **`episode1` runs in C to frame 24120**, from 12046. The second special round's boss stops it there, the first time it's due to spawn (`$540C8`) and is drawn doing so (`$539D8`).
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **The second boss's way in is here already** (`boss2_step`, `$532B8`), as frame 23865 is its first. Its blows (`$53F70`), its other fourteen ways (`$533F0`), what it draws besides its face (`$5392A`), its spawns and its end stay on the original, for ticket 23.
- **`$EA2A` isn't what a player who's out shows.** It draws all five letters of EXTRA at once, and only the bonus calls it. What those players show was in C already.
- **A quirk kept:** the enemies that fly at a player (`$15820`) are meant to go on to a wall or the screen's edge. The original looks for that in the wrong register, so their flight is over at once.
- **Tests:** `diff_session` plays the bonus from start to end for both players in both episodes, with endless lives and with 1, 2, 5, 6 and 7, which covers player 2's, as no master run reaches it. `diff_bosses` runs the second boss in 2,000 states, with what's still on the original as bare `rts`s. `diff_enemies` no longer stubs the four routines that moved. A throwaway build showed that the tests run every line added, and that every block address the new code charges starts a block of the original.
- The new names went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

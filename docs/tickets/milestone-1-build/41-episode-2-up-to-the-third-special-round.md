# 41: Episode 2, up to the third special round

Status: done

**What to build:** `episode2` runs in C through its second special round, `$11`, and rounds 16 to 27. `episode2` runs about 1,240 instructions of this that aren't in C yet:

- **Special round `$11`:** its step (`$5E108`, from the table at `$4B9EE`) and what it calls, up to `$5F250`; the collisions only it has (`$12CA0` and `$12D22`, up to `$12DAE`); and its branch at `$4EFDE`.
- **Rounds 16 to 27:** the enemies' animation routines from `$15AEA` on and at `$1671E`, and two more kinds of shot, `$10` (`$158B4`) and `$14` (`$15FC4`).

N is 51989, the last frame before the third special round's code runs.

Episode 2 stays off in the release build, behind `HasEpisode2`. Ticket 25 has the details, and the table that this slice comes from.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 25 (Episode 2, up to the second special round).

- [x] `episode2`'s C frontier is at or past 51989.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run coverage` passes, and what's in C now is no longer marked `left out:` in the source or in `re/dead.txt`.
- [x] `mise run test` passes, with `HasEpisode2` still `false` in the release build.

## Comments

**2026-12-28, implementation:** the second special round has eight alarms, four on each wall. They go off one after another, and each calls in a plane while fewer than two are out. The planes cross in waves, or come straight up or down at a player. Rods wear the alarms down, and a plane that's brought down takes 3 off the alarm that called it. The round is over once all eight are wrecked, or when the time is up, which wrecks them. It's in `src/bosses2.c`, after the first one. The shots are in `src/enemies.c`: `$10` goes up a little and over like kind 1's, and `$14` is a column of three that goes straight down.

- **`episode2` runs in C to frame 51989**, from 31865.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Shared, not copied:** the original has the two shots, their throws and the row of parts at `$1671E` as near copies of routines that were in C already. Those routines now take which one it is.
- **A slip of the original's**, kept: the collisions look at a plane's sprite by its slot, but the planes are drawn at the first sprites free. So the second slot's plane can't be hit while it's the only one.
- **Left out of the C, as it can't be reached:** the original looks for a player to send a plane at until it finds one, and would never stop if neither were there. The round stops before that can happen. The blocks that can't run are in `re/dead.txt` with their reasons.
- **Still on the original in the enemies' code:** kind `$16`'s shot (`$16220`) and its animation routines, `$16486` and `$165D2`. They're ticket 42's, but the range it gives stops at `$165D0`, and `$165D2` goes on to `$1671C`.
- **Tests:** `diff_alarms` runs the round from any state, over three ticks in each of 4,000 layouts. `diff_collisions` covers the players and rods against the planes, and `diff_enemies` the shots, the throws and the parts. A throwaway build showed that they run every new line and both ways of every new branch, but for the fallback for an object that isn't this round's.
- **`diff_enemies` hardly tested throws before:** the slots for shots were nearly always full. It now frees one more often, aims more enemies at a throw, and runs 4,000 layouts instead of 3,000.
- **Names:** the new ones went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

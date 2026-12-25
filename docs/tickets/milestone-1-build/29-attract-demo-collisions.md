# 29: Attract demo, the collisions

Status: done

**What to build:** `collisions_step` (`$1129C`) runs in C, down to `sprites_collide` (`$1ECE6`). Each tick it checks the players against the ladders and one of six groups of sprite pairs. The demos reach about 570 instructions of it. Special rounds (`$F3050` not 0, `ROUND` negative) take branches no demo reaches. A routine only they call can stay on the original.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 11 (Attract demo, its round and setup).

- [x] In a demo, Musashi runs nothing below `$1129C`.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-25, implementation:** the collisions are in the new `src/collisions.c`, with a test group of their own, `diff_collisions`.

- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`). In all five runs, Musashi runs none of this code any more but what only special rounds have.
- **Special rounds** go through `collisions_step` in C, and `episode1` and `episode2` reach them. Still on the original are the ten routines only they call: `$11634`, `$1200A`, `$120CA`, `$12326`, `$12670`, `$12ADA`, `$12B58`, `$12BE6`, `$12CA0` and `$12D22`.
- **The original's quirks, kept:**
  - With a player nothing can touch, the shots' and the parts' passes jump into the enemies' loop.
  - The 200 points for a throw come out 100 higher if the score's last two digits are 80 or above, and 1,000,000 higher if its third pair of digits is.
  - A caught enemy's sprite goes with player 1's rod, but its state with player 2's.
- **Left out as dead:** what a drifter does to who's on it (no round has drifters), a carry out of the score's last two digits, which 200 points can't cause, and the branch at `$11F96`, which nothing reaches.
- **Block coverage** was checked with a throwaway `at_block()`: every other block is charged by a differential test.
- The new names went straight into `re/symbols.txt`. `mise run import` brings them into Ghidra. It drops any name not yet exported.
- Not run here: CI on Linux and Windows.

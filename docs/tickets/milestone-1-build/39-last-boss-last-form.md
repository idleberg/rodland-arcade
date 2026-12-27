# 39: Episode 1, the last boss's last form

Status: done

**What to build:** `episode1` runs in C through its seventh special round, up to the ending: the boss's step (`$56AB8`, from the table at `$4B9D2`) and what it calls (`$56D4A` to `$58D84`), and what only this round has in the collisions (`$12ADA`). `episode1` reaches about 1,650 instructions of it.

N is 74611, the last frame before the ending runs.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 38 (Episode 1, the last boss's third form).

- [x] `episode1`'s C frontier is at or past 74611.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** the last form is drawn in parts: a head, arms, two shoulders and two legs. Eight times over it rises, hovers, goes along, hovers again and comes down, which shakes the ground. In between it stamps, which brings rocks down, or it opens its arms and fires three flames at each player. A rock breaks into four pieces once a rod touches it, and those hurt the boss. The flames run along the ground till they're below their player, and then go up. Beaten, it shrinks back through the other forms' pictures, falls to the ground as the first form's face and blinks, and the round is over. Its step is in `src/bosses.c`, after the third form's.

- **`episode1` runs in C to frame 74611**, from 69012.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Shared code:** `$5061A` (spawns), `$4F09A` (off the screen), the shaking ground, and the third form's flashing and colours now serve this round too. In the collisions, `$12ADA` and `$12B58` are also what special round `$14` runs, so that round's collisions are in C as well. The ones only rounds `$11` and `$12` have (`$12CA0`, `$12D22`) are still the original's.
- **Left out**, as nothing brings it about: a stage that wants rocks but has none, `BOSS_DOING` at 7, the check that a rock or a piece is still there, a `PART_LIT` above 2 and a piece number outside 1 to 4.
- **Quirks kept:** a rock moves by whole pixels only, though the table of its speeds has halves. The first flame looks for the ground by its sprite as the last tick left it. The original checks who's playing when the boss is beaten, and does nothing with the answer.
- **Tests:** `diff_boss7` is new, with 4,000 layouts of up to three ticks each. `diff_boss6`'s layouts now go on into the last form, and `diff_collisions` covers `$12ADA` to `$12BE6`. They cover what no master run reaches: player 2's side, player 1 not there, and a player touching a rock (`$5811E`). A throwaway build showed that the tests run every new line of `src/bosses.c` and `src/collisions.c`, and that every block address `diff_boss7` charges is one the original runs, in the same order and at the same cycle.
- **Names:** the new ones went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

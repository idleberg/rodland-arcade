# 33: The first special round, its boss

Status: done

**What to build:** What episode 1's first special round has in place of the flowers runs in C: its step (`$524DC`, from the table at `$4B9D2`), with everything it calls from `$5031C` to `$53246`. `episode1` reaches about 1,370 instructions of it. What it shares with the later special rounds, such as `$5061A`, is worth keeping apart from what's its own.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 22 (Episode 1, early rounds).

- [x] In `episode1`'s first special round, frames 7044 to 9945, Musashi runs nothing from `$5031C` to `$53246`.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-26, implementation:** the boss is in `src/bosses.c`: first what several special rounds share, then the first boss's own. The split goes by what `episode1` runs in its later special rounds.

- **`episode1` runs in C to frame 7284**, from 7043. What stops it there is outside this ticket: the collisions' special-round branches (ticket 34), and objects no other round has had yet, such as the ball (`$4C5A4`) that one of the boss's spawns turns into.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **The shared routines have only the first special round's branches.** The other rounds' steps and objects stay on the original, so nothing runs the shared ones in C for them yet. A later boss adds its branches there.
- **Tests:** `diff_bosses` runs `objects_step` over 4,000 layouts, three ticks each, with the ball as a bare `rts`. A throwaway build showed that it runs every line of `src/bosses.c`, and that every block address charged is one the original runs, in the same order. `draw_map16_2` has a test of its own.
- **Quirks kept:** with all 20 slots taken, `$5061A` can still turn the last one's object into a ball. `$50FA6` doesn't note which sprite the ball is.
- The new names went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

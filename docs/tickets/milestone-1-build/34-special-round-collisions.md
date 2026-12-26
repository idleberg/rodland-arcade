# 34: Special rounds, the collisions and the balls

Status: done

**What to build:** The rest of what `episode1`'s first special round runs is in C: the collisions that only special rounds have (`$11634`, `$1200A`, `$120CA`, `$12326`, `$12670`) and the objects its blows bring (`$4C5A4` on, the ball). `episode1` reaches about 700 instructions of it.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 33 (The first special round, its boss).

- [x] `episode1`'s C frontier is at or past 9945.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-26, from ticket 22:** `strike_enemies`' branch for special rounds (`$4F294`) stores `STRUCK_X` and `STRUCK_Y` from an A2 it never set. The blinks at the special round's start left it at `$F519A`, so in C they're the words at `$F51A4` and `$F51A6`. The dart and the star would then go there. `call_original_object` hands the original that A2 until then.

**2026-12-26, implementation:** the collisions are in `src/collisions.c`, the ball in `src/objects.c`, and what it does to the first boss in `src/bosses.c`.

- **`episode1` runs in C to frame 12046**, from 7284. The EXTRA bonus (`$5818`, ticket 35) stops it there.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **The five collisions have every special round's branches.** Those that only some rounds call (`$12ADA`, `$12B58`, `$12BE6`, `$12CA0`, `$12D22`) stay on the original.
- **The ball runs in C in the first special round only.** Its branches for the second (`$4C712`, `$4C76A`) aren't here yet, so the other special rounds' balls stay on the original.
- **The A2 the original never set** is in C now: `strike_boss` reads the words at `$F51A4` and `$F51A6`. `call_original_object` still hands A2 over, for the objects that stay on the original.
- **A quirk kept:** when an object strikes the first boss, the part's number gets into the blow's strength (`$12818`).
- **Tests:** `diff_collisions` runs 200 layouts in each special round, and `diff_bosses` has the ball among the boss's objects. A throwaway build showed that the tests run every line of the three files, and that every block address charged is one the original runs, in the same order.
- The new names went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra. `PART_MISSED` is `PART_STRUCK` now.
- Not run here: CI on Linux and Windows.

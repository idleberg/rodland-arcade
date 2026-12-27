# 38: Episode 1, the last boss's third form

Status: done

**What to build:** `episode1` runs in C through its sixth special round: the boss's step (`$55FFE`, from the table at `$4B9D2`) and what it calls, its branches in what the special rounds share (`$5061A` to `$51964`), and in the rocket its spawns turn into (`$51BEA`, `$51D52`). `episode1` reaches about 1,400 instructions of it, some of them translated for the earlier rounds.

N is 69012, the last frame before the seventh special round's collisions (`$12ADA`) run.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 24 (Episode 1, late rounds and the ending).

- [x] `episode1`'s C frontier is at or past 69012.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** the third form is the demon at its full height. It blinks from place to place, ten of them in turn, and at each throws small demons that spin through the air and walk once they land. It throws eight of them from both hands, or three from the raised one where it's by a side of the screen. Beaten, it rises out of sight, and the last form comes down and shakes the ground. Its step is in `src/bosses.c`, next to the first two forms'.

- **`episode1` runs in C to frame 69012**, from 64590.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Shared code:** its spawns are the third special round's, but go the way they're thrown, hop twice as high and look different. Some of them turn into that round's rocket. That code now has the sixth round's branches: `$5061A` to `$51964`, `$51D52`, and the test in the rocket's puff at `$4C226`.
- **Left out**, as nothing brings it about in this round: what the step has for a boss that's beaten for good (`$F6014`), its test for a blow when it's beaten but `$F5D48` isn't set (`$560F4`), and the face's colours in special round `$13` (`$5671E`), which is the other episode's. A comment in the code says so.
- **Quirks kept:** the blow that beats it gives no points unless it's a rocket's. A rocket flies on through while the boss can't be struck.
- **Tests:** `diff_boss6` is new, with 4,000 layouts of up to three ticks each, and `diff_boss5`'s layouts now go on into the third form. A throwaway build showed that the tests run every new line of `src/bosses.c` and `src/objects.c`, and that every block address charged is one the original runs, in the same order and at the same cycle.
- **Names:** the new ones went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

# 24: Episode 1, late rounds and the ending

Status: done

**What to build:** `episode1` runs in C through its fourth and fifth special rounds, the last boss's first two forms: their steps (`$545EE` and `$54F12`, from the table at `$4B9D2`) and what they call, and the fourth round's branches in the swing they share with the third boss (`$4FD66`, `$4FF70`). `episode1` reaches about 1,290 instructions of it.

N is 64590, the last frame before the sixth special round's code runs. The rest of the last boss and the ending are tickets 38 to 40.

**Blocked by:** 37 (Episode 1, the third special round).

- [x] `episode1`'s C frontier is at or past 64590.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-27, triage:** split. From frame 59830 on, these are the instructions that `episode1` still ran on the original, by where they first run:

| Frames | What | Instructions | Ticket |
|---|---|---|---|
| 59830–61380 | the fourth special round | 626 | 24 |
| 61381–64590 | the fifth | 661 | 24 |
| 64591–69012 | the sixth | 1,396 | 38 |
| 69013–74611 | the seventh | 1,653 | 39 |
| 74612–77552 | the ending, the entry of a name, and attract | 681 | 40 |

The four special rounds follow each other with no rounds in between. `episode1` doesn't run the staff roll, whose code this ticket named: nothing from `$28000` to `$28FFF` runs from frame 59830 on.

**2026-12-27, implementation:** the last boss is a horned demon with a form for each round, and turns into the next one when it's beaten. The first hops along the ground after a player and at times leaps at one. The second flies a round of 31 legs, and dives where it comes by above a player. Both are in `src/bosses.c`.

- **`episode1` runs in C to frame 64590**, from 59829.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Left out**, as nothing in these two rounds brings it about: what both steps have for a boss that's beaten for good (`$F6014`), what both have for a 4 in `$F5CD4` (tests at `$54B5C`, `$54BD4` and `$54FD6`, and a picture at `$54DF0`), and the first form's legs above 8 (in the table at `$546B0`, and the test at `$54CA6`). A comment in the code says so.
- **Quirks kept:** the points for the blow that beats the first form go to the first player, whoever struck it, and the one that beats the second gives none (`$55F42`). Where the first form comes down as the second (`$54818`), the original writes `$200` as a long, so the word it's meant for becomes 0.
- **Tests:** `diff_boss4` and `diff_boss5` are new, with 4,000 layouts of up to three ticks each. A throwaway build showed that the bosses' five groups run every line of `src/bosses.c`, and that every block address charged is one the original runs, in the same order and at the same cycle.
- **Names:** `boss3_swing_go` is `swing_go` now, as the later bosses' swings use it too. The new names went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

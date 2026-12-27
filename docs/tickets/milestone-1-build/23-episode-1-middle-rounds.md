# 23: Episode 1, middle rounds

Status: done

**What to build:** `episode1` runs in C through its second special round, from where ticket 35 leaves off: the boss's blows, ways, spawns, drawing and end (`$532B8`–`$545EA`), the second round's branches in what the special rounds share, and the ricochet's (`$4CB16` on).

N is 28035, the last frame of the second special round. The rest of the middle rounds is tickets 36 and 37.

**Blocked by:** 35 (Episode 1, the EXTRA bonus and the rounds up to 11).

- [x] `episode1`'s C frontier is at or past 28035.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-27, from ticket 35:** the second special round's boss is in C up to its first spawn, at frame 24121. What's left of it is listed there.

**2026-12-27, triage:** split. Up to frame 59830, where the middle rounds end (ticket 22's table), these are the instructions that `episode1` still ran on the original, by where they first run:

| Frames | What | Instructions | Ticket |
|---|---|---|---|
| 24121–28035 | the second special round | 1,811, some of them translated for the first one | 23 |
| 28036–50235 | the rounds up to the third special round | 407 | 36 |
| 50236–59830 | the third special round, and the rounds after it | 1,783 | 37 |

The last two are counted with this ticket's work in place. They come to more than in ticket 22's table, as the shared routines run on the original again in a round whose branches aren't in C yet.

**2026-12-27, implementation:** the boss, a whale, is in `src/bosses.c`, and the ricochet's branch for it in `src/objects.c`.

- **`episode1` runs in C to frame 29747**, from 24120. The next enemies' kinds (`$14FAC`, `$154F8` and what they call) stop it there.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **The shared routines have the first two special rounds' branches.** The other rounds' stay on the original.
- **The ball's branches for the second special round are left out** (`$4C712`, `$4C76A`): nothing there turns into a ball.
- **Quirks kept:** with every slot taken, `$5061A` can still turn the last one's object into a ricochet. In this round it draws a random number to choose which spawns do, and then doesn't use it (`$50900`).
- **Tests:** `diff_bosses` runs `objects_step` over 4,000 layouts of this round too, three ticks each, with nothing of it stubbed. A throwaway build showed that it runs every line of `src/bosses.c`, and that every block address charged is one the original runs, in the same order.
- **Names:** what ticket 35 called the boss's face (`$537F6`) is its spout, so it's `boss2_spout` now. The new names went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

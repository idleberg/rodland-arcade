# 37: Episode 1, the third special round

Status: ready-for-human

**What to build:** `episode1` runs in C through its third special round and the rounds after it, up to where the late rounds start: the boss's step (`$4F644`, from the table at `$4B9D2`) and what it calls, its objects (`$51B78` on), and this round's branches in what the special rounds share (`$5061A`, `$50FA6`, `$51F82`). `episode1` reaches about 1,780 instructions of it, some of them translated for the first two.

N is 59830, the last frame before the fourth special round's code runs.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 36 (Episode 1, the rounds up to the third special round).

- [ ] `episode1`'s C frontier is at or past 59830.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** the round's boss is an elephant on two chains. It comes down, swings round on circles, and stamps in between, which shakes the round. Its code is in `src/bosses.c`; the round's object, a rocket (`$51B78` waits, `$51BEA` flies), is in `src/objects.c`.

- **Box 1 is open: the frontier is 59829, not 59830.** That's the last frame before the fourth special round's own code, as this ticket defines N: that code first runs in frame 59830. So N is one too high, as ticket 36's comment says and as it was in 36 and 10. Reaching 59830 means translating the fourth boss's first tick.
- **The rounds after it needed nothing new.** All that `episode1` still ran of the original between frame 50234 and the fourth special round belongs to the third.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **An endless loop is kept.** A spawn of this round goes to a player, each in turn (`$50822`). With neither player there the original looks for them forever, and so does the C. By the code that can't come up in play: a player's tile outlasts their last life by a tick, and the round is over by then. The test always has one of them there.
- **Left out:** the boss's branches at `$50114`, which needs a word nothing in this round sets, and at `$500E0`, whose condition is never true. Comments in the code say so. The fourth boss's branches in what the two share (`$4FD66`) aren't here either.
- **Tests:** `diff_boss3` is new, with 4,000 layouts of three ticks each. The bosses' tests are now three groups (`diff_boss1` to `diff_boss3`), so they run side by side. A throwaway build showed that they run every line of `src/bosses.c` and of the rocket's step, take both sides of every branch in the third boss's section and in the rocket's step, and that every block address charged is one the original runs, in the same order and at the same cycle.
- Six names of the second boss's turned out to be shared and lost their `2` (`BOSS2_LEG` is `BOSS_LEG`, and so on). They and the new names went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

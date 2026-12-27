# 36: Episode 1, the rounds up to the third special round

Status: ready-for-human

**What to build:** `episode1` runs in C from its second special round to its third: the enemies' kinds that these rounds bring in (`$14EAE`–`$155DA`). `episode1` reaches 407 instructions of it.

N is 50235, the last frame before the third special round's own code runs.

**Blocked by:** 23 (Episode 1, middle rounds).

- [ ] `episode1`'s C frontier is at or past 50235.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** the range is two kinds of enemy's shots, in `src/enemies.c`: kind 6's (`$14EAE`, thrown by `$14FAC`), which goes straight up, and kind 7's (`$15056`, thrown by `$154F8`), a boomerang.

- **Box 1 is open: the frontier is 50234, not 50235.** That's the last frame before the third special round's own code, as this ticket defines N: its boss's first tick runs in frame 50235 (`src/hybrid.h` says which frame that is). So N is one too high here. Reaching 50235 means translating that tick, 195 instructions of ticket 37's. Ticket 10 had the same case, and 1723 was accepted there.
- **Ticket 37's N is one too high as well:** the fourth special round's code first runs in frame 59830, so the last frame before it is 59829.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **The kinds' throws and steps share their code with the first kind's.** The original has a copy for each, laid out alike.
- **The boomerang has two flights.** It goes ahead, waits 30 ticks and comes back, until its enemy has it. If its player is turned the way it's thrown, it loops up, down and back instead, and doesn't wait.
- **Tests:** `diff_enemies` no longer stubs the four routines, and has shots at every angle and wait they branch on. A throwaway build showed that it runs every line of `src/enemies.c`, and that every block address charged is one the original runs, in the same order and at the same cycle.
- The new names went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

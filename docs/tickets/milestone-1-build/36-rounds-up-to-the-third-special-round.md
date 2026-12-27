# 36: Episode 1, the rounds up to the third special round

Status: ready-for-agent

**What to build:** `episode1` runs in C from its second special round to its third: the enemies' kinds that these rounds bring in (`$14EAE`–`$155DA`). `episode1` reaches 407 instructions of it.

N is 50235, the last frame before the third special round's own code runs.

**Blocked by:** 23 (Episode 1, middle rounds).

- [ ] `episode1`'s C frontier is at or past 50235.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

# 37: Episode 1, the third special round

Status: ready-for-agent

**What to build:** `episode1` runs in C through its third special round and the rounds after it, up to where the late rounds start: the boss's step (`$4F644`, from the table at `$4B9D2`) and what it calls, its objects (`$51B78` on), and this round's branches in what the special rounds share (`$5061A`, `$50FA6`, `$51F82`). `episode1` reaches about 1,780 instructions of it, some of them translated for the first two.

N is 59830, the last frame before the fourth special round's code runs.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 36 (Episode 1, the rounds up to the third special round).

- [ ] `episode1`'s C frontier is at or past 59830.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

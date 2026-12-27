# 39: Episode 1, the last boss's last form

Status: needs-triage

**What to build:** `episode1` runs in C through its seventh special round, up to the ending: the boss's step (`$56AB8`, from the table at `$4B9D2`) and what it calls (`$56D4A` to `$58D84`), and what only this round has in the collisions (`$12ADA`). `episode1` reaches about 1,650 instructions of it.

N is 74611, the last frame before the ending runs.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 38 (Episode 1, the last boss's third form).

- [ ] `episode1`'s C frontier is at or past 74611.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

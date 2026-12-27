# 38: Episode 1, the last boss's third form

Status: needs-triage

**What to build:** `episode1` runs in C through its sixth special round: the boss's step (`$55FFE`, from the table at `$4B9D2`) and what it calls, its branches in what the special rounds share (`$5061A` to `$51964`), and in the rocket its spawns turn into (`$51BEA`, `$51D52`). `episode1` reaches about 1,400 instructions of it, some of them translated for the earlier rounds.

N is 69012, the last frame before the seventh special round's collisions (`$12ADA`) run.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 24 (Episode 1, late rounds and the ending).

- [ ] `episode1`'s C frontier is at or past 69012.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

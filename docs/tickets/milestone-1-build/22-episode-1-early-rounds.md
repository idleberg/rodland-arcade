# 22: Episode 1, early rounds

Status: needs-triage

**What to build:** `episode1` runs in C through its early rounds, from where `smoke`'s code leaves off.

N is set at triage, from how much code lies ahead. A slice too big for one session is split: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 05 (Record episode1), 21 (Smoke).

- [ ] `episode1`'s C frontier is at or past N.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

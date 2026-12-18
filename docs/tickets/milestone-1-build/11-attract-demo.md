# 11: Attract demo

Status: needs-triage

**What to build:** `attract` runs in C to its last frame, 8000, through both demos. The demo, attract state 2 (`$2C58`), calls the same per-tick routines as a round (`$E60C`, `$4B968`, `$1129C`), so this is where round play's code first gets translated. Expect a split at triage.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 10 (Attract up to the demo).

- [ ] `attract`'s C frontier is at or past frame 8000.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

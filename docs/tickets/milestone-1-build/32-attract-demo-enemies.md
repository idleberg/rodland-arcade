# 32: Attract demo, the enemies

Status: needs-triage

**What to build:** `enemies_step` (`$12FDC`) runs in C, with the enemy routines up to `$14EAC`, `$1690A` and `$16992`. The demos reach about 1,140 instructions of it. It's the last of the demo's parts, so it takes `attract` to its last frame, 8000. Special rounds (`$F3050` not 0, `ROUND` negative) take branches no demo reaches. A routine only they call can stay on the original.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 29 (Attract demo, the collisions), 30 (Attract demo, the players), 31 (Attract demo, the objects).

- [ ] `attract`'s C frontier is at or past frame 8000.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

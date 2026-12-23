# 29: Attract demo, the collisions

Status: needs-triage

**What to build:** `collisions_step` (`$1129C`) runs in C, down to `sprites_collide` (`$1ECE6`). Each tick it checks the players against the ladders and one of six groups of sprite pairs. The demos reach about 570 instructions of it. Special rounds (`$F3050` not 0, `ROUND` negative) take branches no demo reaches. A routine only they call can stay on the original.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 11 (Attract demo, its round and setup).

- [ ] In a demo, Musashi runs nothing below `$1129C`.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

# 31: Attract demo, the objects

Status: needs-triage

**What to build:** `objects_step` (`$4B968`) runs in C, with `$4C02C`, `$4DC46`, `$4E2A0` and what they call. The demos reach about 540 instructions of it. It leaves D0-D7 at 0, which `ladders_step` relies on in the original. Special rounds (`$F3050` not 0, `ROUND` negative) take branches no demo reaches. A routine only they call can stay on the original.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 11 (Attract demo, its round and setup).

- [ ] In a demo, Musashi runs nothing below `$4B968`.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

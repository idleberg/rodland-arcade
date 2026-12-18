# 10: Attract up to the demo

Status: needs-triage

**What to build:** `attract` runs in C up to the frame the first demo starts: `attract_loop` (`$23EC`) and the attract states it dispatches through the table at `$2566`, `$2576`, `$2630` and `$2B8A` (`docs/research/frame-scheduling.md`). The demo, state 2 (`$2C58`), is ticket 11's.

- From ticket 09: the demo-sounds switch in `sound_update`, if this slice translates it.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 02 (Boot).

- [ ] `attract`'s C frontier is at or past the frame the first demo starts.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

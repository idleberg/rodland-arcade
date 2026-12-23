# 30: Attract demo, the players

Status: needs-triage

**What to build:** `players_step` (`$E60C`) runs in C, with the player routines up to `$1129A` and `$1688C`. The demos reach about 1,260 instructions of it. It calls `$EB2` (`draw_text_wide`), which is `draw_text` for words. Special rounds (`$F3050` not 0, `ROUND` negative) take branches no demo reaches. A routine only they call can stay on the original.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 11 (Attract demo, its round and setup).

- [ ] In a demo, Musashi runs nothing below `$E60C`.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

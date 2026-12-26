# 34: Special rounds, the collisions and the balls

Status: ready-for-agent

**What to build:** The rest of what `episode1`'s first special round runs is in C: the collisions that only special rounds have (`$11634`, `$1200A`, `$120CA`, `$12326`, `$12670`) and the objects its blows bring (`$4C5A4` on, the ball). `episode1` reaches about 700 instructions of it.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 33 (The first special round, its boss).

- [ ] `episode1`'s C frontier is at or past 9945.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

## Comments

**2026-12-26, from ticket 22:** `strike_enemies`' branch for special rounds (`$4F294`) stores `STRUCK_X` and `STRUCK_Y` from an A2 it never set. The blinks at the special round's start left it at `$F519A`, so in C they're the words at `$F51A4` and `$F51A6`. The dart and the star would then go there. `call_original_object` hands the original that A2 until then.

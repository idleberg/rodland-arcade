# 35: Episode 1, the EXTRA bonus and the rounds up to 11

Status: ready-for-agent

**What to build:** `episode1` runs in C up to its second special round: the EXTRA bonuses (`$5818`, `$6694`), whose sprite trails need the display model, the enemies' kinds that rounds 4 to 11 bring in (`$155xx`–`$158xx`), and what a player who's out shows (`$EA2A`). It's about 1,320 instructions, most of them the bonus.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 34 (Special rounds, the collisions and the balls).

- [ ] `episode1`'s C frontier is at or past 23865.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

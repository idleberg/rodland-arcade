# 26: Free play, flipped, two players

Status: needs-triage

**What to build:** `freeplay` runs in C to its last frame: player 2's code (`player2_init`, `extra_bonus_p2` `$6694`, its trails), free play wherever the program tests it, and the program's side of flip.

- From ticket 09: the free-play test is live, so a mid-run change to Coin A gets a differential test.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 07 (Record freeplay), 21 (Smoke).

- [ ] `freeplay`'s C frontier is at or past its last frame.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

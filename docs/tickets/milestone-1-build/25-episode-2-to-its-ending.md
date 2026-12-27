# 25: Episode 2 to its ending

Status: deferred

**What to build:** `episode2` runs in C to its last frame. Episode 2 is a different path through the game, not a parameter (ticket 09). Its page layout changes at round index 23 (ticket 07), and `$F3044` is set when the episode code changes the episode.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 06 (Record episode2), 40 (Episode 1, the ending).

- [ ] `episode2`'s C frontier is at or past its last frame.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

## Comments

**2026-12-20:** Deferred: whether to port episode 2 at all is undecided. The `episode2` recording (ticket 06) stays, so the decision costs nothing either way.

**2026-12-27:** Left out of milestone 1, so it no longer blocks ticket 27. Whether to port it later is still open. `mise run coverage` lists where the C still goes to the original for it.

# 21: Smoke

Status: needs-triage

**What to build:** `smoke` runs in C to its last frame: from a coin through `game_session` (`$3D06`), the start screen (`$3F54`, `episode_select`), the story (`$40DC`, `$41B0`), `round_loop` (`$4382`) for round 1 and into round 2, and the game over (`$756A`, `$7778`, `$78B8`) back to attract (`docs/research/frame-scheduling.md`).

- From ticket 09: lives in `player1_init` and `player2_init`, with the SW2 1–2 carry and Infinite, and the default episode.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 04 (Record smoke), 32 (Attract demo, the enemies).

- [ ] `smoke`'s C frontier is at or past its last frame.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

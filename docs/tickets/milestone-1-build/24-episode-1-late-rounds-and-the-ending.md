# 24: Episode 1, late rounds and the ending

Status: needs-triage

**What to build:** `episode1` runs in C to its last frame: the late rounds, the ending, and back to attract. The staff roll's code is around `$28250`–`$283A8`, reached from a branch at `$281F8`, and isn't traced yet (`docs/research/video-features.md`, open questions).

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 37 (Episode 1, the third special round).

- [ ] `episode1`'s C frontier is at or past its last frame.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

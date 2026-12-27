# 40: Episode 1, the ending

Status: needs-triage

**What to build:** `episode1` runs in C to its last frame: the ending (`$4572`, `$46EC`, `$21916` to `$22190`), the entry of a name in the high scores (`$1F9D6` to `$20800`), and back to attract. `episode1` reaches about 680 instructions of it. The staff roll's code is around `$28250`–`$283A8`, reached from a branch at `$281F8`, and isn't traced yet (`docs/research/video-features.md`, open questions). `episode1` doesn't run it.

**Blocked by:** 39 (Episode 1, the last boss's last form).

- [ ] `episode1`'s C frontier is at or past its last frame.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

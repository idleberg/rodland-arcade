# 09: Test mode

Status: needs-triage

**What to build:** `testmode` runs in C to its last frame: `trap #15` from `main`, `test_mode` (`$20DBC`) with its RAM test, `test_loop` (`$20FD8`), and the four screens (`$21022`–`$2145C`). The findings are in `docs/research/dip-switches-and-test-mode.md`, section 2.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 02 (Boot), 08 (Record testmode).

- [ ] `testmode`'s C frontier is at or past its last frame.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

# 09: Test mode

Status: deferred

**What to build:** Test mode runs in C: `trap #15` from `main`, `test_mode` (`$20DBC`) with its RAM test, `test_loop` (`$20FD8`), and the four screens (`$21022`–`$2145C`). The findings are in `docs/research/dip-switches-and-test-mode.md`, section 2. No master run reaches it, so differential tests are its only check.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 02 (Boot).

- [ ] With the service switch on at power-on, Musashi runs none of the main program.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

## Comments

**2026-12-22:** Deferred: the port has no DIP switch features for now, so test mode can't be reached in it. Service mode is meant to come back with the launch menu, an upcoming feature (milestone 1's map).

**2026-12-23:** The `testmode` run was dropped (ticket 08), so this ticket no longer waits for it or measures a C frontier on it. It stays deferred.

**2026-12-27:** Left out of milestone 1, so it no longer blocks ticket 27. It stays deferred, for the launch menu's service mode.

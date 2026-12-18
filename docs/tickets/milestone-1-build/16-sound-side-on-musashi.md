# 16: Sound side on Musashi

Status: needs-triage

**What to build:** Milestone 1's ticket 10, piece 1: the sound program runs on a second Musashi in the hybrid, and parity checks sound RAM. The design is ADR 0011 and ticket 10's resolution.

- The second Musashi context and `snd_mem`, the sound charge and clock at 7 MHz, and catch-up at each `$84308` write, `$80008` read, `$84300` write and line 240.
- ymfm's timer A and busy flag as deadlines on the sound clock, so ymfm comes in here (FetchContent, pinned, its notice in `THIRD-PARTY-NOTICES.txt`). OKI status reads return 0.
- `capture`'s additions to `trace.txt`: the sound PC at the dump, the latch reads, and the reset changes with their cycles. Every captured run is captured again.
- `parity`'s sound sync, the settled-sound compare of `snd.bin`, the sound parity mask, and the sound model and handshake miss reports.
- The sound C frontier, as main's: the last frame through which Musashi ran none of the sound program.
- The echo stub goes: outside parity, main reads the echo from the sound side.

**Blocked by:** 03 (Compressed reference).

- [ ] Parity compares `snd.bin` on settled sound frames and passes on every captured run, with sound model misses and handshake misses each under 1 in 10,000.
- [ ] `parity` prints each run's sound C frontier.
- [ ] The hybrid has no echo stub.
- [ ] `mise run test` passes.

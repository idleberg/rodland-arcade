# 17: Sound program, the driver loop

Status: needs-triage

**What to build:** Milestone 1's ticket 10, piece 3, first half: the sound program runs in C from its reset vector through its RAM clear, the timer-A poll (`$4AA`–`$4B4`), the latch read, the echo and the command dispatch. Charges come from `tools/charges.c` over `sound.bin`, names from `re/symbols-sound.txt`, and the findings are in `docs/research/sound-program.md`. The sound program has 54 routines; the track engine is ticket 18's.

The run and its N are set at triage. A slice too big for one session is split: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 16 (Sound side on Musashi).

- [ ] The run's sound C frontier is at or past N.
- [ ] `mise run parity` passes on every captured run, with each kind of miss under 1 in 10,000.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

# 18: Sound program, the track engine

Status: needs-triage

**What to build:** Milestone 1's ticket 10, piece 3, second half: the rest of the sound program in C, the six groups of 16 tracks and everything they reach (`docs/research/sound-program.md`). After this, the sound program runs entirely in C in every run. `testmode`'s sound test plays codes the game may never send in play; codes no run plays need differential tests.

**Blocked by:** 17 (Sound program, the driver loop).

- [ ] Every run's sound C frontier is at its last frame.
- [ ] `mise run parity` passes on every captured run, with each kind of miss under 1 in 10,000.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.

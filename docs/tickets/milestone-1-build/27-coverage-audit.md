# 27: Coverage audit

Status: needs-triage

**What to build:** The check that milestone 1 is feature-complete (milestone 1's ticket 12). A `coverage` tool lists, for the main and the sound program:

1. **Untranslated:** calls from C into Musashi still in the source.
2. **Unverified:** original blocks that a `charge()` in C names but that no master run or differential test ran.
3. **Dead:** a committed allowlist of blocks no input can reach, each with its reason, such as ticket 09's ROM ERROR path.

Each gap in list 2 is closed by a differential test, by a new master run where plain play can reach it, or by a reasoned entry in list 3.

**Blocked by:** 09 (Test mode), 32 (Attract demo, the enemies), 18 (Sound program, the track engine), 21 (Smoke), 24 (Episode 1, late rounds and the ending), 25 (Episode 2 to its ending), 26 (Free play, two players), and any slice split from these.

- [ ] `coverage` prints the three lists for both programs.
- [ ] Lists 1 and 2 are empty, and every entry in list 3 has a reason.
- [ ] `mise run test` passes.

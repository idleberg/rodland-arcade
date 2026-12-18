# 28: Release build plays, then packaging

Status: needs-triage

**What to build:** The release build plays the game, and a tag ships it.

- The release build links the `game` library, the display model, the shell and audio, with no Musashi (ADR 0009). It can't link while any call from C into Musashi remains.
- Milestone 1's ticket 11, piece 5: on a `v*` tag, a workflow builds three unsigned archives (macOS universal `.app`, Windows `.exe` with the static C runtime, Linux tar.gz on the oldest Ubuntu runner), each with `THIRD-PARTY-NOTICES.txt` and `LICENSE.md`, and attaches them to a GitHub Release.

**Blocked by:** 14 (Zip reading), 15 (Config and menu), 20 (Audio output), 27 (Coverage audit).

- [ ] The release build links without Musashi.
- [ ] Played live, the release build reaches both episodes' endings with sound, with nothing that differs from MAME.
- [ ] A `v*` tag builds the three archives, with the notices and the licence, and attaches them to a release.
- [ ] `mise run test` passes, and CI passes on all three platforms.

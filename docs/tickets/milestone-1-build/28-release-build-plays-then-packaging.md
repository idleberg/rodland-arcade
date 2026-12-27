# 28: Release build plays, then packaging

Status: needs-triage

**What to build:** The release build plays the game, and a tag ships it.

- The release build links the `game` library, the display model, the shell and audio, with no Musashi (ADR 0009).
- Episode 2 and the test mode are left out of milestone 1 (decided 2026-12-27), but the calls to them are still in the C, marked `left out:` (`mise run coverage` lists them). So the release build needs its own `call_original`s and `jump_original` to link.
  - A player mustn't get to any of them. `DSW` is fixed, so the one way there is the code on the start screen, Down three times (`episode_select`). In the release build it has to do nothing.
  - One isn't only for what's left out: `attract_loop` starts a game with `call_original(0x003D06)`, and the hybrid traps that to `game_session`. The release build has to run `game_session` there.
- Milestone 1's ticket 11, piece 5: on a `v*` tag, a workflow builds three unsigned archives (macOS universal `.app`, Windows `.exe` with the static C runtime, Linux tar.gz on the oldest Ubuntu runner), each with `THIRD-PARTY-NOTICES.txt` and `LICENSE.md`, and attaches them to a GitHub Release.

**Blocked by:** 14 (Zip reading), 15 (Config and menu), 20 (Audio output), 27 (Coverage audit).

- [ ] The release build links without Musashi.
- [ ] Played live, the release build reaches episode 1's ending with sound, with nothing that differs from MAME.
- [ ] A `v*` tag builds the three archives, with the notices and the licence, and attaches them to a release.
- [ ] `mise run test` passes, and CI passes on all three platforms.

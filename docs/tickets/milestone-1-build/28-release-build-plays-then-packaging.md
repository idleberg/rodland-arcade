# 28: Release build plays, then packaging

Status: ready-for-human

**What to build:** The release build plays the game, and a tag ships it.

- The release build links the `game` library, the display model, the shell and audio, with no Musashi (ADR 0009).
- Episode 2 and the test mode are left out of milestone 1 (decided 2026-12-27), but the calls to them are still in the C, marked `left out:` (`mise run coverage` lists them). So the release build needs its own `call_original`s and `jump_original` to link.
  - A player mustn't get to any of them. `DSW` is fixed, so the one way there is the code on the start screen, Down three times (`episode_select`). In the release build it has to do nothing.
  - One isn't only for what's left out: `attract_loop` starts a game with `call_original(0x003D06)`, and the hybrid traps that to `game_session`. The release build has to run `game_session` there.
- Milestone 1's ticket 11, piece 5: on a `v*` tag, a workflow builds three unsigned archives (macOS universal `.app`, Windows `.exe` with the static C runtime, Linux tar.gz on the oldest Ubuntu runner), each with `THIRD-PARTY-NOTICES.txt` and `LICENSE.md`, and attaches them to a GitHub Release.

**Blocked by:** 14 (Zip reading), 15 (Config and menu), 20 (Audio output), 27 (Coverage audit).

- [x] The release build links without Musashi.
- [ ] Played live, the release build reaches episode 1's ending with sound, with nothing that differs from MAME but the password for Part 2, which is left out of the last picture.
- [ ] A `v*` tag builds the three archives, with the notices and the licence, and attaches them to a release.
- [ ] `mise run test` passes, and CI passes on all three platforms.

## Comments

**2026-12-27, implementation:** the release build is the `rodland` target: `build/Rod-Land.app` on macOS, `build/rodland` elsewhere. `mise run play` starts it now, and `mise run play-dev` starts the dev build. It's played from power-on to the end of episode 1 in tests, but not yet live.

- **Two hosts** share `src/host.h`, and a program links one: `src/hybrid.c`, or `src/release.c`, which is all C. `src/soundcpu.c` no longer needs Musashi, and both use it. The release binary has no symbol of Musashi's.
- **What's left out:** the start screen's code does nothing in the release build (`HasEpisode2`, in `episode_select`). `attract_loop`'s call to `$3D06` runs `game_session`. Any other call to the original logs its address and aborts, and no test got to one.
- **The ending doesn't show the password for Part 2** (coin, Down three times, Start), as the release build hasn't got it. "End" is still there, with black under it, and the timing is the same. The dev build shows the password, as the original does.
- **The release build is the same as the hybrid** in RAM, sound RAM, audio and clock at every frame, but for the password's tiles, which have to be blank (`tests/test_release.c`, in `mise run test`): `attract`, `smoke`, `freeplay` and `episode1`, and a scripted game of 50,000 frames through rounds 1 to 31, all of the last boss's forms and the ending. The script clears rounds by writing to RAM, so it isn't a played game. Five faults put into the release host on purpose were each caught.
- **Against MAME**, parity still passes on all five runs, through the hybrid. Without the trace, a run parts from MAME's where a tick ends within some 50 cycles of the end of its frame: `attract` at frame 2053, `episode1` at 15770. That's the limit of the cycle model (ADR 0008), and the dev build does the same, so live play can take a frame more or less than MAME there.
- **The archives** come from `.github/workflows/release.yml`. Run by hand, it builds them as `v0`, without a release. The macOS one was built here with the workflow's commands: both architectures start, the signature is valid (ad hoc), and the notices and the licence are in it, next to the app and inside it.
- **`THIRD-PARTY-NOTICES.txt` lacked code that SDL bundles** and whose licences ask for a notice: yuv2rgb in every build, and X.Org's, xdg-user-dirs' and Wayland's in the Linux one. They're in it now, and ADR 0010 says to check again when SDL is updated.
- **`ubuntu-22.04`** is the oldest runner, and GitHub retires it on 2027-04-17 (actions/runner-images#14254). Then it's `ubuntu-24.04`.
- `mise run test` passes, 33 tests, and so does `mise run coverage`.
- Not run here: live play, CI, the Windows and Linux archives, and a tag.

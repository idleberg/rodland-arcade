# 01: The release build plays episode 2

Status: ready-for-agent

**What to build:** Episode 2 is on in the release build too, and the build switch that kept it off, `HasEpisode2`, is gone. Both builds then play the same game. This reverses the decision of 2026-12-27 to leave episode 2 out of the release build ([ticket 25](../milestone-1-build/25-episode-2-to-its-ending.md)).

- **The way in is the original's, for now:** the code on the start screen, Down three times, works in the release build, and the last picture of episode 1's ending shows it. Ticket 02 replaces both.
- **The release build's own run of episode 2 is checked for the first time.** So far only parity on the hybrid has covered it, because the release build ignored the code. The recorded `episode2` run is replayed on both hosts and compared at every frame, as `episode1` is.
- **The release build's test compares everything.** It no longer has to leave out the tiles of the code in the ending's picture, since both hosts draw them.
- **The dev build and the release build can play each other over the network.** Episode 2 is the reason ADR 0014 gives for keeping them apart, and the release build's test holds the two to the same RAM and clock. So the dev build no longer calls itself another version. The build options for the pacing still do.

**Blocked by:** None (can start immediately).

- [ ] In the release build, the code on the start screen chooses episode 2, and its story and round 1 start.
- [ ] The last picture of episode 1's ending shows the code in both builds.
- [ ] `HasEpisode2` is nowhere in the source or the tests.
- [ ] The `episode2` input log runs the same on both hosts at every frame, and so do the logs and games that did before, with nothing left out of the compare.
- [ ] The dev build and the release build have the same version for netplay. A build with one of the pacing options off is still turned away.
- [ ] Parity is untouched: `mise run parity` reports what it did before.
- [ ] The README, ADR 0014, `docs/development.md`, the description of `mise run play-dev` and milestone 1's map no longer say that episode 2 is switched off or that the two builds can't play each other.
- [ ] `mise run test` passes.
- [ ] Played by hand: the release build, from the code into episode 2's first rounds.

# 01: The release build plays episode 2

Status: ready-for-human

**What to build:** Episode 2 is on in the release build too, and the build switch that kept it off, `HasEpisode2`, is gone. Both builds then play the same game. This reverses the decision of 2026-12-27 to leave episode 2 out of the release build ([ticket 25](../milestone-1-build/25-episode-2-to-its-ending.md)).

- **The way in is the original's, for now:** the code on the start screen, Down three times, works in the release build, and the last picture of episode 1's ending shows it. Ticket 02 replaces both.
- **The release build's own run of episode 2 is checked for the first time.** So far only parity on the hybrid has covered it, because the release build ignored the code. The recorded `episode2` run is replayed on both hosts and compared at every frame, as `episode1` is.
- **The release build's test compares everything.** It no longer has to leave out the tiles of the code in the ending's picture, since both hosts draw them.
- **The dev build and the release build can play each other over the network.** Episode 2 is the reason ADR 0014 gives for keeping them apart, and the release build's test holds the two to the same RAM and clock. So the dev build no longer calls itself another version. The build options for the pacing still do.

**Blocked by:** None (can start immediately).

- [x] In the release build, the code on the start screen chooses episode 2, and its story and round 1 start.
- [x] The last picture of episode 1's ending shows the code in both builds.
- [x] `HasEpisode2` is nowhere in the source or the tests.
- [x] The `episode2` input log runs the same on both hosts at every frame, and so do the logs and games that did before, with nothing left out of the compare.
- [x] The dev build and the release build have the same version for netplay. A build with one of the pacing options off is still turned away.
- [x] Parity is untouched: `mise run parity` reports what it did before.
- [x] The README, ADR 0014, `docs/development.md`, the description of `mise run play-dev` and milestone 1's map no longer say that episode 2 is switched off or that the two builds can't play each other.
- [x] `mise run test` passes.
- [ ] Played by hand: the release build, from the code into episode 2's first rounds.

## Comments

**2026-12-29, implementation:** `HasEpisode2` is gone from the game, both hosts and the tests, and the ` dev` at the end of the dev build's version with it. The hand test is still open.

- **The `episode2` log doesn't get far in episode 2.** The test has no trace, so the play leaves the recorded one, as the other logs' do. It gets to round 4 of episode 2, then the game is over, and the log's other inputs play attract and games of episode 1. The two hosts are the same through all 91,503 frames of it, but no special round of episode 2 is among them.
- **Checked further once, with a throwaway build:** the test's game that's made to go on, in episode 2 through the DIP switch. In 50,000 frames it got to round 27 like the original, and to round 31 with the port's changes, both times through special rounds `$10` to `$12`, and the hosts were the same at every frame. The last two special rounds and the ending still have no run on the release build. The whole game of episode 2 in ticket 02 is the test for them.
- **The dev build and the release build played each other** over loopback, each as the netplay host once, for 19,650 frames of attract with no desync and the same inputs in both logs. A dev build with `RODLAND_STEADY_ENEMIES=OFF` and the release build turned each other away, both ways, with the reason.
- **Parity's reports** on all five runs are the same as before the change, down to the model misses.
- **Found on the way, not changed:** in a network game the program doesn't end on SIGTERM. It was so before this ticket too. Seen with SDL's dummy video driver only.

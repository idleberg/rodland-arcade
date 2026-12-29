# 01: No slowdown, and shorter transitions

Status: ready-for-human

**What was seen** while recording `episode1` ([milestone 1 build, ticket 05](../milestone-1-build/05-record-episode1.md)) in MAME 0.289:

- At the start of a round (round 2, for one), the enemies fall in much slower than usual.
- With all enemies on screen, the fighting (catching enemies and throwing them around) is noticeably slower.
- Movement speeds don't feel consistent overall.
- The scroll transition between rounds (round 1 into round 2) is slow.

**What it is.** MAME runs the board at its real speed, so this is the original game. There are three causes:

- **The slow enemies at the start of a round are the round's clock.** It sets how fast they walk, climb and fall: slowest in the first 8 seconds, then faster and slower in turn. Round 2 has no late frames at all with an idle player, so slowdown can't be the reason. [Pacing ticket 01](../pacing/01-steady-enemies.md) changes that.
- **The slow fighting is slowdown.** In MAME's trace of `episode1`, 1,814 of 34,266 round ticks take two frames, over 20% in the busiest rounds, and most of them are in a round's first 7 seconds.
- **The uneven speeds are both.**
- **The transition is neither.** That's the pace the original scrolls at: 3,686 of its 3,715 ticks take one frame. Rounds that scroll in from above take 128 ticks, 2.3 seconds. Round 2 comes in sideways and takes 256, 4.6 seconds.

**What to build:** The slowdown and the slow transition go, in the release and dev builds, always and without a setting. Each has a flag in the game, off for parity and the tests against the original (ADR 0001), and an option in the build that leaves it out.

- **No slowdown** (`NoSlowdown`, `RODLAND_NO_SLOWDOWN`): a tick always ends in its frame, however much is on screen. Ticks that fit are the original's to the cycle ([ADR 0008](../../adr/0008-cpu-time-is-a-mame-matched-cycle-model-synced-to-the-trace-in-parity.md)).
- **What waits on purpose keeps its time:** the boot with its RAM test, and the EXTRA bonus's letters.
- **The next round scrolls in twice as fast** (`FastTransition`, `RODLAND_FAST_TRANSITION`), to the same place. [Pacing ticket 02](../pacing/02-faster-fades-and-scenes.md) has the flag cover the fades and the other scenes where nobody can play, too.
- **Network games:** two builds that differ in these can't play each other. The session's input log says which were on.

It also changes this:

- Busy moments are harder, since the enemies and the round's clock no longer slow down with the rest.
- The screens between attract's scenes, and before a game, come up to 5 frames sooner: clearing them took that long.
- The demos can play out differently from the original's. They replay recorded inputs, but the random number moves on every frame.

**Blocked by:** None.

- [x] The second demo, which slows down the most, takes a frame a tick, on both hosts.
- [x] Up to the first tick that's too long, RAM and clock are the same with and without.
- [x] The EXTRA bonus's letters take 102 frames with and without, as in MAME.
- [x] Round 2 scrolls in in 128 frames, not 256, to the same place, in both episodes.
- [x] A game with all of the port's changes on plays to the ending, the same on the release build and the hybrid.
- [x] With either option off, the program builds, the shell's tests pass, and its netplay version is another. Tried by hand: neither `mise run test` nor CI builds it that way.
- [x] A network game's log has the flags, and replays with them. A replay stops at a line it doesn't know.
- [x] The differential tests pass unchanged, with the flags off.
- [x] Parity is untouched: `mise run parity` reports what it did before.
- [x] The README says what's different from the original, and how to build without it.
- [x] `mise run test` passes.
- [ ] Played by hand: a busy round and a transition feel right.

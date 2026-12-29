# 01: Steady enemies

Status: ready-for-human

**What to build:** Enemies have one steady speed from a round's first second, in the release and dev builds. In rounds 1 and 2 they walk at 45 px/s and fall at 50, where the original starts at 18 and 20 and changes with the round's clock. This is rule 1 of the [spec](spec.md#1-steady-enemies).

- **The speed is the one the original has in seconds 12 to 15**, whatever the clock says. `speeds_pick` is the only place that sets it, and it still reads it from the ROM's table, so later rounds stay harder.
- **It covers climbing too**, the enemies that come after a minute, and those turned by the last flower. Bosses don't use this clock and don't change.
- **A flag, `SteadyEnemies`**, on the pattern of `NoSlowdown`: off by default, and turned on only in the two programs that are played. Parity and the differential tests leave it off (ADR 0001).
- **A build option, `RODLAND_STEADY_ENEMIES`**, on by default, leaves it out of a build. There's no setting.
- **Network games:** two builds that differ in it can't play each other, so a build without it has that in its netplay version. That name is cut off after 31 characters, and it has to fit with every option off and the dev build's ` dev` at the end. The session's input log says when the flag was on, and a replay reads it back.

If 45 px/s feels wrong when it's played, it's one number: step 4 of the table gives 54, and step 3 gives 36.

**Blocked by:** None (can start immediately).

- [x] With the flag on, an enemy in round 2 has the same speed at second 1 and at second 30, in both episodes.
- [x] With the flag on, round 2's longest fall takes 3.6 seconds, not 8.6.
- [x] With the flag off, the enemies' speeds are the original's, and the differential tests pass unchanged.
- [x] The `played` game has the flag on and gets to the ending, the same on the release build and the hybrid.
- [x] A network game's log has the flag, and replays with it.
- [x] With the option off, the program builds, the shell's tests pass, and its netplay version is another.
- [x] Parity is untouched: `mise run parity` reports what it did before.
- [x] The README has it under the differences from the original and among the build options.
- [x] ADR 0014 names the flag among those in the log, and says that a build can leave it out.
- [x] [Post-parity ticket 01](../post-parity/01-slowdown-and-pacing.md) no longer puts the slow enemies at the start of a round down to slowdown: its "What it is" says that the round's clock sets their speed.
- [x] `mise run test` passes.
- [ ] Played by hand: rounds 1 and 2, a last flower and a special round feel right.

## Comments

- The fall is counted from the round's first tick until the enemy has landed, in episode 1: 483 frames, and 201 with the flag on.
- The builds without it were tried by hand, as neither `mise run test` nor CI builds them: once with only this option off (`0 pace dev`), and once with all three off (`1.10.0 slowdown scroll pace dev`, which is all 31 characters). A longer version with all three off doesn't compile, so the name is never cut off.

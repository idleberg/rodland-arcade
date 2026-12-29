# Pacing: steady enemies, shorter fades and transitions

A plan to cut tickets from. It builds on [post-parity ticket 01](../post-parity/01-slowdown-and-pacing.md), which removed the slowdown and sped up the scroll between rounds.

## What's wrong

After ticket 01, the scroll is better. Enemies still walk and fall slowly early in a round, and the fade after the last flower still drags.

Ticket 01 put the slow enemies down to slowdown. That's wrong: with an idle player, the original has 3 late frames in the first 45 seconds of round 1, and none in round 2. Its `NoSlowdown` is still right for the busy rounds, but it can't change this.

**The game sets enemy speed by the round's clock.** `speeds_pick` in `src/enemies.c` is the only place that does. It adds a number for the time to the enemy's own number, and looks the speed up. The numbers for the time are the same in rounds 1 to 32 of both episodes. In rounds 1 and 2 they give:

| Seconds into the round | Adds | Walk | Fall |
| --- | --- | --- | --- |
| 0–7 | 0 | 18 px/s | 20 px/s |
| 8–11 | 1 | 27 | 30 |
| 12–15 | 3 | 45 | 50 |
| 16–23 | 2 | 36 | 40 |
| From 24, last digit 0–4 | 4 | 54 | 60 |
| From 24, last digit 5–9 | 2 | 36 | 40 |

- How many enemies are left makes no difference to their speed. It looks that way because kills take time, and because the last two go straight for the player.
- An enemy gets its new speed only when its plan is renewed, so the change comes late.

**The fades and waits are fixed numbers of frames.** Neither depends on the CPU's load.

## Decided

- Enemies have one steady speed from the first second. In rounds 1 and 2 they walk at 36 px/s, as the original's do in seconds 16 to 23, and fall at 50, as in 12 to 15.
- Fades, and the scenes where nobody can play, run twice as fast.
- Story pages keep their pace, so there's time to read them.
- As in ticket 01: always on in the release and dev builds, no setting, a build option for each flag, and off in parity and the differential tests (ADR 0001).

## The three rules

Each is in one place, so no scene or round needs its own fix.

### 1. Steady enemies

In `speeds_pick`, with the new flag `SteadyEnemies`, `step` is always 3 for walking, the one for seconds 16 to 23, and 2 for climbing and falling, the one for 12 to 15. The speed still comes from the ROM's table.

- Later rounds stay harder: an enemy's own number goes from 1 in round 1 up to 5, which gives 36 to 72 px/s. The player walks at 56.
- It also covers the enemies that come after a minute, and those turned by the last flower.
- Bosses don't use this clock and don't change.

### 2. Fades twice as fast

In `vblank()`, `palette_fade_step` and `palette_fade_out_step` each run twice, with `FastTransition`.

- **Not when `FADE_FROM` is set.** Only the tank, a special round's boss, uses it. It drives in and out for as long as its fade takes, and can't be hit meanwhile, so a faster fade would change the fight. Read `FADE_FROM` before the first step, which clears it at the end of a fade.
- **Not `palette_blink_step`**, the white flashes before a special round. Faster flashing is harder on the eyes.

### 3. Scenes where nobody can play

In `wait_vblank`, with `FastTransition` and a new `Unplayed`, every second wait returns at once, so two ticks share a frame.

- `game_session` sets `Unplayed` before each scene. It's true for `ROUND_START`, `SPECIAL_START` and `FLOWERS_START`, and false for the rest.
- This replaces the second step in `round_scroll_in`.
- Which wait is next to be skipped starts afresh with each scene, and `reset()` clears it with `Unplayed`. Otherwise the two sides of a network game could differ after a reset.
- Left out on purpose: story pages, the EXTRA bonus, CONTINUE, GAME OVER, the name entry and attract. They have text to read, input to take or music to keep time with.

## Tried on a scratch copy

All three rules together, with `NoSlowdown` on:

| | Original | With the rules |
| --- | --- | --- |
| Last flower until play goes on | 83 frames | 42 |
| Fade back when the flowers' time is up | 64 frames | 32 |
| Round 2 scrolls in | 256 frames | 128 |
| Round 2's longest fall | 8.6 s | 3.6 s |

Not tried: special rounds and bosses, a whole game, network games, and parity.

## Flags and options

- New: `SteadyEnemies`, with the CMake option `RODLAND_STEADY_ENEMIES`, on. It goes wherever `NoSlowdown` does: `main.c`, the netplay version, the network game's log, and `read_log` in `tests/test_release.c`.
- `FastTransition` and `RODLAND_FAST_TRANSITION` stay, and now cover rules 2 and 3.

## Tickets

Each can be built and played by itself. None blocks another.

1. **Steady enemies.** Rule 1, with its flag and option. Tests in `tests/test_host.c`: an enemy in round 2 has the same speed at second 1 and second 30, and the longest fall takes 3.6 s, not 8.6. With the flag off, nothing changes.
2. **Faster fades and scenes.** Rules 2 and 3. Tests: the four numbers in the table above, the tank's fades take as long as before, and a reset during a scroll leaves nothing behind.
3. **Skip the EXTRA bonus's picture.** Added later: the bonus keeps its pace, but button 1 skips its picture as it does a story page, under `FastTransition`.

For both:

- The `played` game in `tests/test_release.c` turns the flags on and gets to the ending on both hosts.
- `mise run test` passes, and `mise run parity` reports what it did before.
- README (differences from the original, build options) and ADR 0014 (the log's lines) are updated. Ticket 1 also corrects ticket 01's "What it is", and ticket 2 what `FastTransition` covers.
- Played by hand: rounds 1 and 2, a last flower, and a special round.

Walking was at 45 px/s first, `step` 2 as for the rest, and that felt too fast. The Amiga version walks and climbs at 0.625 pixels a frame and falls at 1, on the same scale and with the same speed for the player. These steps give 0.64, 0.6 and 0.9 a tick.

# 02: Faster fades and scenes

Status: ready-for-human

**What to build:** Fades take half as long, and so do the scenes where nobody can play: the scroll into a round, the pause after the last flower, and the end of a special round. This is rules 2 and 3 of the [spec](spec.md#2-fades-twice-as-fast), with two changes to rule 3, below. Both come under `FastTransition` and its build option, which are there already, so there's no new flag.

**Fades.** At each vertical blank, the fade in and the fade out each move on by two steps.

- **Not the tank's**, a special round's boss. It can't be hit while it fades, so a faster fade would change the fight. It's the only one that sets `FADE_FROM`, which has to be read before the first step, since the end of a fade clears it.
- **Not the white flashes** before a special round. Faster flashing is harder on the eyes.

**Scenes.** While a new flag, `Unplayed`, is set, every second `wait_vblank` returns at once, so two ticks share a frame.

- `game_session` sets it before each scene: on for `ROUND_START` and `FLOWERS_START`, off for the rest.
- `special_over` turns it on for itself, as it's part of the special round's loop. The next scene sets it again.
- Which wait is next to be skipped starts afresh whenever it's set, and `reset()` clears both. Otherwise the two sides of a network game could differ after a reset.
- It replaces the second step that `FastTransition` makes in `round_scroll_in`.

**Where this differs from the spec's rule 3:**

- **`SPECIAL_START` isn't in the list.** Every wait there is for a fade or a flash to finish, so skipping waits does nothing.
- **A special round's end is.** Its two waits of 61 ticks are a fixed length, so with the faster fade alone, only the dark after it would get longer. The players just dance there, and they'll do it twice as fast. The bonus text shows for about 1 second instead of 2.

**What comes with it:** the rounds in attract's demos scroll in at the original's speed again. Since post-parity ticket 01 they've been twice as fast, because they share `round_scroll_in`.

**Left as they are:** story pages, the EXTRA bonus, CONTINUE, GAME OVER, the name entry and attract keep their waits. Only their fades are faster.

**Blocked by:** None (can start immediately).

- [x] From the last flower until play goes on takes 42 frames, not 83.
- [x] The fade back when the flowers' time is up takes 32 frames, not 64.
- [x] Round 2 still scrolls in in 128 frames, not 256, to the same place, in both episodes.
- [x] A special round's end takes half the frames it did, and gives the same bonus.
- [x] The tank's fades, in and out, take as long as before.
- [x] The white flashes before a special round take as long as before.
- [x] The rounds in attract's demos scroll in at the original's speed.
- [x] A reset during a scroll leaves nothing behind: after it, no wait is skipped until the next scene that skips them, and that one starts afresh.
- [x] With the flag off, nothing changes, and the differential tests pass unchanged.
- [x] The `played` game gets to the ending, the same on the release build and the hybrid.
- [x] Parity is untouched: `mise run parity` reports what it did before.
- [x] The README says what `FastTransition` covers now, under the differences from the original and at the build option, and so does the option's own description.
- [x] ADR 0014 still says what's true of the flags in the log.
- [x] `mise run test` passes.
- [ ] Played by hand: rounds 1 and 2, a last flower, and a special round from its start to its end feel right.

## Comments

- **The demos never scrolled in twice as fast.** "What comes with it" is wrong there: their rounds (1, 3 and 10, or 1, 3 and 8 in episode 2) are among those that the original puts straight on the screen, in one tick. Measured in the first two demos, that's one frame with the flag on and off, so there's no test for it.
- `Unplayed` is a count of the waits and not a flag, so setting it always starts afresh, and there's only one thing for `reset()` to clear.
- A special round's end took 122 frames and takes 61, in the tank's round. Its fades still take 120 frames in and 30 out, and the flashes before it 40.
- The frame counts are with `NoSlowdown` on. In a build without it, two ticks that don't fit in one frame take longer.
- For the hand test: in these scenes the sound is also updated twice a frame, so listen for effects that are cut short.

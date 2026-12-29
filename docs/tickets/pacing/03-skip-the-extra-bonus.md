# 03: Button 1 skips the EXTRA bonus's picture

Status: ready-for-human

**What to build:** The EXTRA bonus's picture, where the fairy or elf hands over an extra life, can be skipped as a page of the story can: button 1, either player's, counts once it has been up for 60 ticks, and skips it after being held for 4. The original's bonus takes 28.6 seconds, 24 of them from the picture on, and never reads the buttons.

- **The letters before it always play.** The 60 ticks start with the picture.
- **A skip lands on the award**, which stays as it is: PLAYER-1UP and its sound for a second, then the 10000 points while the screen fades out.
- **It's the story's own rule**, shared and not copied. Only the story clears its page's hold with it: the bonus's words use the same address.
- **The picture may still be fading in.** That fade and the one out share their counters, so the first has to be ended before the second starts.
- **It comes under `FastTransition`** and its build option, so there's no new flag. Off, nothing changes (ADR 0001).

**Blocked by:** None (can start immediately).

- [x] Held from the picture's start, button 1 skips it at tick 64.
- [x] It also skips during the words, the circle and the spiral, and with player 2's button.
- [x] Held for 3 ticks, or not at all, the bonus takes as long as before.
- [x] Skipped or not, it gives one life and 10000 points, takes the letters, and leaves the same maps and palette, in both episodes.
- [x] With the flag off, a held button changes nothing, and the differential tests pass unchanged.
- [x] Parity is untouched: `mise run parity` reports what it did before.
- [x] The README has it under the differences from the original and at the build option, and so does the option's description.
- [x] `mise run test` passes.
- [ ] Played by hand: skipped early and during the words, PLAYER-1UP is readable and the next round looks right.

## Comments

- **The first fade ends by itself.** With `FastTransition` it's over by tick 120, and the fade out can't start before 124: the earliest skip is at 64, and PLAYER-1UP stays for 60. So the picture goes on fading in behind PLAYER-1UP, and nothing cuts it short. A test checks that the two fades are never on together.
- **A skip also clears the words' count of ticks.** It's at the address of the story's page, and a story's first tick still goes by what it finds there. A skip at tick 121 left a 1, which gave the story after round 9 the wrong colours.
- Left alone, the picture takes 1101 ticks up to the life, and 1229 with the flag off.
- Checked besides the tests: player 2's own bonus, skipped at four places in both episodes, and pictures of the award after a skip at tick 64, where PLAYER-1UP is readable.
- For the hand test: after a skip before the spiral, the picture's music plays on under PLAYER-1UP, where the original has the spiral's.

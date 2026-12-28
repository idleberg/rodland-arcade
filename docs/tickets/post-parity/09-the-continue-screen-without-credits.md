# 09: The CONTINUE screen without credits

Status: ready-for-agent

**What to build:** The CONTINUE screen no longer says CREDIT 99. On free play the credits never run out, so the number means nothing.

- **CREDIT and its number go.** It's the only place that counts credits on free play. FREEGAME, on the start screen and in the demo, isn't a count and stays.
- **The countdown from 9 stays**, so a game that's left alone still ends in GAME OVER, the name entry and attract.
- **Button 2, the ladder, hurries the countdown**, a number a press, for either player. In the original that's button 1, which continues since ticket 08.

**This is the first change to the game itself, so it's behind a flag** (ADR 0001). The flag is off by default, on the pattern of the one that's there for the slowdown, and only the two programs that are played turn it on: the release and dev builds. Parity, the differential tests and the release build's test leave it off, and go on checking the original's CONTINUE screen.

**Blocked by:** 08 (Button 1 starts the game, in place of START). Before it, button 1 would do nothing on the CONTINUE screen.

- [ ] In the release and dev builds, the CONTINUE screen shows CONTINUE and the countdown, and no CREDIT.
- [ ] Button 2 takes the countdown down by one a press, for either player, and past 0 the game is over.
- [ ] Button 1 continues, and the round goes on where it was.
- [ ] Left alone, the countdown runs out in the same time as before.
- [ ] A test with the ROM plays to the CONTINUE screen with the flag on, and checks the missing CREDIT, button 2 and continuing.
- [ ] The differential tests and the release build's test pass unchanged, with the flag off.
- [ ] Parity is untouched: `mise run parity` reports what it did before.
- [ ] The README says that button 2 hurries the countdown.
- [ ] `mise run test` passes.

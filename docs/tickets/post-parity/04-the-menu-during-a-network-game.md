# 04: The menu during a network game

Status: done

**What to build:** Escape or Guide opens the menu during a network game too, but the game keeps running behind it. In a local game the menu pauses the game. A network game can't pause: that would stall the other player, and after 5 seconds end the session.

    RESUME
    OPTIONS
    LEAVE

- **The game goes on** behind the menu, dimmed as now, with its sound. The other player notices nothing.
- **Your player stands still** while it's open. A button that's still held when it closes isn't a press in the game, as now.
- **LEAVE** ends the session and goes to the launch screen. The other player's game stops at once, with the reason. There's no RESET and no QUIT here, but closing the window still quits.
- **OPTIONS** has the same pages as everywhere, and changes apply at once.
- **It works during a stall too**, so nobody is stuck waiting for a bad connection.
- **Losing focus** still doesn't open it, and F3 still does nothing.

Today the menu has a loop of its own that waits for events, and the game stands still inside it. Take the loop apart first: handling an event and drawing the menu stay, and the waiting is only for a local game. In a network game each frame does both. The local menu mustn't change.

**Blocked by:** 03 (Host and join a network game from the command line).

- [x] The menu can stay open for 10 seconds, over 5, and the game goes on for both players without a stall.
- [x] While it's open, nothing held on that machine reaches the game.
- [x] RESUME, OPTIONS with its pages, and LEAVE work from the keyboard alone and from a gamepad alone, headless in `test_shell`.
- [x] LEAVE stops the other player's game at once, and both are on their launch screens.
- [x] LEAVE works while the game is stalled.
- [x] The menu in a local game still pauses, and its tests pass unchanged.
- [x] The README's Menu section and the Menu entry in `GLOSSARY.md` say what's different in a network game.
- [x] `mise run test` passes.

## Comments

**2026-12-29:** Built. The boxes are checked by the tests, on macOS only: nobody has opened the menu by hand in a network game yet.

- `test_shell` has the menu open for 10 seconds with a peer in the same process. The game ran at full speed, 562 frames, and no frame took a second on either side.
- `netplay_data`, two processes with the ROM, now ends its second session with LEAVE.
- The local menu's tests are unchanged. The test that Escape and Guide do nothing in a network game had to go, as now they open the menu. What it checked for F3 and losing focus is still there, with the menu open too.
- Fixed on the way: `test_shell` sometimes failed in the test that closes the window, from ticket 03. After `SDL_Quit`, `SDL_WaitThread` doesn't wait, so the test read the peer's answer before it was there. In a loop it failed 595 times in 1216, and since the fix not once in 1162.
- `shell` takes 38 seconds now, so its time limit went from 60 to 120.

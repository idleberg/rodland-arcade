# 04: The menu during a network game

Status: ready-for-agent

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

- [ ] The menu can stay open for 10 seconds, over 5, and the game goes on for both players without a stall.
- [ ] While it's open, nothing held on that machine reaches the game.
- [ ] RESUME, OPTIONS with its pages, and LEAVE work from the keyboard alone and from a gamepad alone, headless in `test_shell`.
- [ ] LEAVE stops the other player's game at once, and both are on their launch screens.
- [ ] LEAVE works while the game is stalled.
- [ ] The menu in a local game still pauses, and its tests pass unchanged.
- [ ] The README's Menu section and the Menu entry in `GLOSSARY.md` say what's different in a network game.
- [ ] `mise run test` passes.

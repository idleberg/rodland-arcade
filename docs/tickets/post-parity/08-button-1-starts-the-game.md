# 08: Button 1 starts the game, in place of START

Status: done

**What to build:** Each player's button 1, the rod, does what START does today. The game is on free play, so without coins there's no reason for a start button of its own: `1` and `2` are a cabinet's.

- **Button 1 starts a game** from attract and from the start screen, **joins** one that's on, and **continues** from the CONTINUE screen, each as the player whose button it is. For a player who's in, it's only the rod, as now.
- **START is gone as a control:** from both players' default keys and buttons, from the Controls page and from the config. `1`, `2` and the gamepad's Start do nothing in the game, and the keys are free for other controls. The gamepad's Start still picks in the menu.
- **It follows the controls:** with button 1 on another key or button, that one starts.
- **A button held from the menu** still isn't a press in the game, so picking RESUME or RESET with it doesn't start or continue anything.
- **The game's texts stay as they are.** They already say PUSH 1P OR 2P BUTTON.
- **It's all in the shell**, where the inputs are read each frame, so it needs no flag. Parity has its own line-240 call and isn't touched (ADR 0001).

What comes with it:

- **A press of about 0.1 seconds in attract goes straight into the game**, as START's does now. A shorter one stops at the start screen, where the code for the other episode goes in, and a second one starts.
- **On the CONTINUE screen, nothing hurries the countdown any more:** that was button 1, which now continues. Ticket 09 gives it to button 2.
- **Pressing the rod as the last life goes** can continue at once, which sets the score to 0. The game notes each player's best score first, so the high scores don't lose it.
- **The code for the bookkeeping screen, on the title,** has button 1 in it, so it can't be entered any more.
- **A config that's already there** still has its four start lines. Each is skipped and logged, as any unknown line is, until the menu next saves the file.

[Ticket 03](03-host-and-join-from-the-command-line.md) sends seven controls and mentions START. If it's still open, it becomes six, without START. If it's done, the network game has to follow this one.

**Blocked by:** None (can start immediately).

- [x] With no config, Z starts a game as player 2 and the first gamepad's south button as player 1, from attract and from the start screen.
- [x] Either player joins the other's game with button 1, and continues with it from the CONTINUE screen.
- [x] `1`, `2` and the gamepad's Start do nothing in the game. Start still picks in the menu.
- [x] After remapping button 1, the new key or button starts, and the old one doesn't.
- [x] Button 1 held on RESUME or RESET doesn't reach the game until it's pressed again.
- [x] The Controls page has no START line, and its lines are still laid out around the middle.
- [x] A config with start lines loads, with its other settings as they were.
- [x] `test_shell` covers this headless, from the keyboard and from a gamepad.
- [x] The README's Controls section says that button 1 starts, joins and continues, and what to press without a gamepad.
- [x] Ticket 03 fits, as above.
- [x] Parity is untouched: `mise run parity` reports what it did before.
- [x] `mise run test` passes.

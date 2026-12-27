# 03: The gamepad for player 1, the keyboard for player 2

Status: done

**What to build:** By default the first gamepad is player 1's and the keyboard is player 2's, as in the Amiga port. Two people with one gamepad can then play without setting anything. Today the first gamepad and the keyboard are both player 1's, and player 2 only has a START key.

| Default       | Player 1          | Player 2                           |
| ------------- | ----------------- | ---------------------------------- |
| Keyboard, now | arrows, Z, X, `1` | `2` for START, nothing else        |
| Keyboard, new | none              | arrows, Z, X, `2` for START        |
| Gamepad       | the first one     | the second one (both as now)       |

- **Player 1 has no START key either.** With no gamepad, `1` would start a player that nothing can move.
- **With only a keyboard, you're player 2.** The game lets player 2 play alone. To be player 1, set the keys on the Controls page.
- **The gamepads' buttons don't change.** Both players' are the same because each player has their own gamepad.
- **Only the defaults change** (`ConfigDefaults` in `src/config.c`). The menu saves every key in `config.txt`, so a config that's already there keeps the old keys until DEFAULTS is picked.

Ticket 02's picture of the Controls page shows player 1 with today's keys.

**Blocked by:** None (can start immediately).

- [x] With no config, the arrows, Z, X and 2 are player 2's, and no key is player 1's.
- [x] With one gamepad and the keyboard, both players can start and play. With the keyboard alone, player 2 can.
- [x] DEFAULTS puts these back.
- [x] The README's Controls section says who has what, and what to do without a gamepad.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** the new defaults are in `ConfigDefaults` in `src/config.c`. `test_shell` plays them headless, and reads both players' Controls pages back.

- **Checked with the ROM**, headless, with no config: with the keyboard alone, 2 starts player 2 and the arrows move them, and 1 does nothing. With a virtual gamepad too, its Start starts player 1, 2 brings player 2 in during the round, and each moves on their own.
- **Not checked:** a real gamepad by hand, and CI on Linux and Windows.

# 09: DIP switches and test mode

Type: wayfinder:research
Status: done
Assignee: research agent
Blocked by: None

## Question

Which DIP settings change what the main program does, and how is test mode reached and laid out?

- Every bit of the `DSW` word (`$80006`) the program reads: where, and what it changes (coinage, lives, difficulty, demo sounds, flip screen, service switch, and any unused bits it still reads). Compare with MAME's DIP definitions for `rodlanda`.
- Test mode (`trap #15` → `test_mode` at `$20DBC`): its screens, how each is reached and left, and the inputs it reads.
- Which settings a master run has to vary to reach every code path, and which can be covered by differential tests alone.

Name the routines in `re/symbols.txt`. Findings go to `docs/research/dip-switches-and-test-mode.md`.

## Comments

**2026-12-17, resolution:** The program reads every `DSW` bit as MAME's `rodland` port defines it, with two exceptions: the difficulty labels and the "unused" switches. Most settings are read once, at boot or at a new game. Test mode is reached only by powering on with the service switch on, and it's left only by a reset. Master runs need test mode, free play and episode 2; differential tests cover the rest. Full findings: `docs/research/dip-switches-and-test-mode.md`. The 16 routines, 7 tables and 16 RAM names are in `re/symbols.txt`, not yet round-tripped through Ghidra.

- **The two banks.** Test mode calls the high byte (`$80006`) DIP SW1: coin A, coin B, demo sounds, service. It calls the low byte (`$80007`) DIP SW2: lives, default episode, difficulty, flip. SW2 1–2 are never tested directly.
- **When each is read.**
  - At boot: difficulty (`DIFFICULTY` `$F3010`) and flip (`FLIP_SCREEN` `$F0D60`, applied to `$84300` bit 0 by `sound_reset`).
  - At the first IRQ 2: the coinage tables, latched by `coinage_read`.
  - At boot and after each game: the default episode.
  - Each new game: lives, in `player1_init`/`player2_init`.
  - Live: the service switch (`wait_vblank` freezes the game), demo sounds (`sound_update`) and the free-play test.
- **Against MAME:**
  - Coin A/B tables, lives, episode, demo sounds and flip match.
  - Difficulty: three of the program's tables rank `$20` above `$40`, so MAME's Hard/Hardest look swapped.
  - Lives and difficulty are decoded with `neg.w` instead of `not.w`. With SW2 1 and 2 both on, the carry shifts lives (3→4, 4→2, 2→infinite, infinite→3). With bits 0–4 all 0, it also shifts difficulty. Measured in MAME.
- **Episode 2 doesn't need the switch.** Down ×3 on the start screen selects it (`episode_select`, `match_input_code`), and Up ×3 selects episode 1 again.
- **Test mode.**
  - `trap #15` from `main`, only at boot. It runs its own RAM test (`ram_error` on failure, shared with the power-on test; the ROM ERROR path is dead).
  - Then `test_loop` cycles four screens: crosshatch, colour bars, sound test, input test.
  - 1P START held 6 frames steps to the next screen. On the input screen, 1P START + BUTTON1 returns to the crosshatch.
  - The sound test steps the code with P1 Up/Down and sends it with BUTTON1, resetting the sound CPU first, with no handshake.
  - Test mode never reads the service switch, so only a reset leaves it.
- **Master runs vs differential tests.**
  - The input log stores `DSW` once, so mid-run changes (the service freeze, the live demo-sounds and free-play tests) are left to differential tests.
  - Master runs needed: test mode (switch on at power-on), free play, and episode 2.
  - Differential tests cover: coinage ratios, lives (including the carry and the Infinite cheat), difficulty (set `DIFFICULTY` directly), demo sounds, and the program's side of flip.
  - The parity harness must return the header's `DSW` word, bits 0–1 included.
- **Open:**
  - What the difficulty values control in play.
  - `$F0D7A`, a constant 1 set at boot and tested about 30 times.
  - `$F3044`, set when the episode code changes the episode.
  - A flipped reference screenshot for the display model belongs to ticket 07.

**2026-12-23, amended:** test mode gets no master run (milestone 1 build, ticket 08). If it's ported, differential tests cover it.

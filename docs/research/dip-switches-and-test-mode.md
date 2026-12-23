# DIP switches and test mode

Research for [ticket 09](../tickets/milestone-1/09-dip-switches-and-test-mode.md), about the World set 2 main program (`rodlanda`, `out/main.bin`, program at address 0).

## Sources

- **The program itself**, disassembled with `build/dis out/main.bin 0 <start> <end>`. Every read of `$80006`/`$80007` was found by disassembling the whole image and searching it, then reading each hit in context. Excerpts below are kept short (ADR 0002).
- **MAME's driver**, `src/mame/jaleco/megasys1.cpp` and `megasys1_v.cpp` at mamedev/mame commit `a2b4e547` (master on 2026-12-17; the driver file last changed in `cfe5c78b`). `rodlanda` uses `INPUT_PORTS_START( rodland )`, which modifies `hachoo`'s `DSW` port, which in turn includes `megasys1_generic`.
- **MAME 0.289 runs with Lua**, from `work/mame` as the mise tasks run it, headless. A read tap on `$80006` forced the whole `DSW` word, a coin went in at frame 300 and start at 400, and the RAM the program derives from each switch was read at frame 1200. Other runs counted the sound-latch commands in 4000 frames of attract, and walked test mode with snapshots. The scripts were throwaway and aren't committed. The method is in the [appendix](#appendix-how-the-mame-runs-were-made).

## Summary

- **The `DSW` word is two 8-switch banks.** The high byte (`$80006`) is the bank test mode calls DIP SW1: coin A, coin B, demo sounds and the service switch. The low byte (`$80007`) is DIP SW2: lives, default episode, difficulty and flip screen. Its switches 1 and 2 (bits 0–1) are never tested directly.
- **The program agrees with MAME's `rodland` definitions bit for bit, with two exceptions.**
  - **Difficulty:** the program's tables rank `$20` as the hardest setting and `$40` as the second hardest. MAME calls `$20` Hard and `$40` Hardest.
  - **Switches 1–2 of SW2:** MAME calls them unused, but they shift lives and difficulty when both are on. Lives and difficulty are decoded with `neg.w` where `not.w` was meant, so a carry ripples up through the low bits when those bits are all zero.
- **Most settings are read once.** Difficulty and flip screen are read at boot. The coinage tables are latched at the first IRQ 2. The default episode is read at boot and again after each game, and lives are read whenever a player starts a new game. Only three things are read live: the service switch, the demo-sounds switch, and the free-play test.
- **Test mode is reached only by powering on with the service switch on**, and it's left only by a reset. It runs its own RAM test, then four screens in a fixed cycle: a crosshatch grid, colour bars, a sound test and an input test. Holding 1P START for 6 frames steps to the next screen. On the input screen, 1P START plus BUTTON1 goes back to the grid. Turning the service switch on during play doesn't enter test mode: the game freezes in `wait_vblank` until it's turned off.
- **Master runs need two settings beyond the defaults:**
  - free play;
  - episode 2, set with the DIP or with the start-screen code.

  Everything else can be covered by differential tests: coin ratios, lives, difficulty, demo sounds, flip screen's program side, and the live mid-run reads. Test mode gets no master run either (section 3).

## 1. The DSW word

MAME maps `DSW` at `$80006`, active low: a switch that's on reads 0. The input-test screen (section 3) prints the high byte as DIP SW1, switches 1–8 = bits 8–15, and the low byte as DIP SW2, switches 1–8 = bits 0–7. MAME's comment "Manual states dips 1 & 2 are 'Unused'" refers to SW2.

| Bits | Switch    | MAME (`rodland`)          | Where the program reads it                                       | When                         |
| ---- | --------- | ------------------------- | ---------------------------------------------------------------- | ---------------------------- |
| 0–1  | SW2 1–2   | unused                    | never tested; carries into the lives and difficulty decode       | with lives and difficulty    |
| 2–3  | SW2 3–4   | Lives 2/3/4/Infinite      | `player1_init` `$E444`, `player2_init` `$E550`                   | a player's new game          |
| 4    | SW2 5     | Default episode 1/2       | `main` `$233E`, `attract_loop` `$24BE`                           | boot, and after each game    |
| 5–6  | SW2 6–7   | Difficulty                | `main` `$235C` → `DIFFICULTY` `$F3010`                           | boot only                    |
| 7    | SW2 8     | Flip screen               | `main` `$23BC` → `FLIP_SCREEN` `$F0D60`                          | boot only                    |
| 8–10 | SW1 1–3   | Coin A (0 = free play)    | `coinage_read` `$386C`/`$388A`, `attract_loop` `$23F8`, attract state 2 `$2C58`, `draw_credits` `$7914` | tables at the first IRQ 2; free play every frame |
| 11–13| SW1 4–6   | Coin B                    | `coinage_read` `$38A8`                                           | the first IRQ 2              |
| 14   | SW1 7     | Demo sounds (1 = off)     | `sound_update` `$39F8`                                           | every tick                   |
| 15   | SW1 8     | Service mode (0 = on)     | `main` `$2322`, `wait_vblank` `$724`                             | boot; every `wait_vblank`    |

MAME's defaults give `$BFFF`. Every bit of the word is read, by `test_input_step` if by nothing else. Outside test mode the program reads `$80006` at 14 places, and `$80007` (bit 7, flip) once. Nothing reaches the port through an address register, except `test_input_step`'s `lea $80000, A2`.

### Coinage

`coinage_read` runs in every IRQ 2. First it checks coin A for free play, every frame:

```
00386C  move.w  $80006.l, D0
003872  andi.w  #$700, D0
003876  bne     $3880
003878  move.w  #$99, $f0d62.l   ; free play: CREDITS = 99
003880  tst.w   $f0d74.l         ; tables already latched?
003886  bne     $38c6            ;   yes: done
```

When `COIN_A_CREDITS` (`$F0D74`) is still 0, it then looks up coin A (bits 8–10) in `COINAGE_A_TABLE` (`$38CC`) and coin B (bits 11–13) in `COINAGE_B_TABLE` (`$38EC`). The results are coins-per-credit pairs, in `COIN_A_COINS`/`COIN_A_CREDITS` (`$F0D72`/`$F0D74`) and `COIN_B_COINS`/`COIN_B_CREDITS` (`$F0D76`/`$F0D78`). Every entry has a nonzero credit count, so the latch takes at the first IRQ 2 after the power-on test clears work RAM. A coinage change after that is ignored until reset, except for the free-play test above.

| Index (3 bits) | 0         | 1    | 2    | 3    | 4    | 5    | 6    | 7    |
| -------------- | --------- | ---- | ---- | ---- | ---- | ---- | ---- | ---- |
| Coin A         | free play | 1C4C | 2C1C | 1C2C | 3C1C | 1C3C | 1C5C | 1C1C |
| Coin B         | 4C1C      | 1C4C | 2C1C | 1C2C | 3C1C | 1C3C | 1C5C | 1C1C |

Both rows match MAME's settings. Free play is stored as 0 coins for 99 credits.

`coin_switches` reads SYSTEM raw and counts a coin when its switch is **released** (bit 6 COIN1 → `COIN_A_PENDING` `$F0D6C`, bit 7 COIN2 → `COIN_B_PENDING` `$F0D70`). `credits_update` converts those counts with the latched ratios. SYSTEM bit 5, MAME's `SERVICE1` and the input screen's SERVICE, is a service coin: `SERVICE_PENDING` (`$F0D68`) is added to `CREDITS` as is, one credit per press whatever the coinage. Credits stop at 99.

Free play also shows outside IRQ 2:

- `attract_loop` (`$23F8`) starts a game on a start button rather than on credits.
- Attract state 2 (`$2C58`) and the start screen call `draw_credits` (`$78F2`), which prints "FREEGAME" instead of "CREDIT" and the count.

Continuing has no free-play code of its own. It tests `CREDITS`, which free play holds at 99, so continues never run out (read from the code, not measured):

- **One player out:** `$E60C` lets them rejoin on their START at any time while the other plays.
- **Both out:** `$7514` counts down from 9 in `$F307C`, 60 ticks a count. START (`$758A` for player 1, `$75FC` for player 2) takes a credit, gives new lives, clears that player's score and goes on in the same round. BUTTON1 skips to the next count. After the last one comes the game over.

### Lives

```
00E444  move.w  $80006.l, D0
00E44A  neg.w   D0               ; meant as not.w
00E44C  andi.w  #$c, D0
00E450  lsr.w   #1, D0
00E452  lea     ($1b0,PC), A2    ; LIVES_TABLE $E604: 3, 4, 2, $FFFF
00E458  move.w  (A2,D0.w), D1
00E45C  move.w  D1, ($16,A0)     ; the player's lives
```

`player1_init` (`$E3EC`) and `player2_init` (`$E4F8`) clear the player's 64-word block (`$F4124` or `$F41A4`). If the player's old life count was 0, they take a new one from the switches; otherwise they keep it. Infinite is `$FFFF`, which `round_loop`'s "lives nonzero" test never runs out of in practice.

`neg.w` is `not.w` plus 1. While bits 0–1 aren't both 0, the +1 stops there and the result is MAME's mapping. With SW2 1 and 2 both on, the carry reaches bits 2–3 and shifts every setting by one:

| Lives switches (bits 2–3) | SW2 1–2 off (MAME) | SW2 1–2 both on |
| ------------------------- | ------------------ | --------------- |
| `$C`                      | 3                  | 4               |
| `$8`                      | 4                  | 2               |
| `$4`                      | 2                  | infinite        |
| `$0`                      | infinite           | 3               |

All eight cases were measured in MAME as the P1 life count (`$F413A`) in round 1.

### Difficulty

`main` decodes bits 5–6 the same way, `neg.w`, `andi.w #$60`, `lsr.w #5`, into `DIFFICULTY` (`$F3010`). Nothing else writes it. The carry reaches bit 5 only when bits 0–4 are all 0: SW2 1–2 on, lives on the Infinite setting, and episode 2.

| Bits 5–6 | MAME     | `DIFFICULTY` | `DIFFICULTY` when bits 0–4 are all 0 |
| -------- | -------- | ------------ | ------------------------------------ |
| `$00`    | Easy     | 3            | 0                                    |
| `$60`    | Normal   | 0            | 1                                    |
| `$40`    | Hardest  | 1            | 2                                    |
| `$20`    | Hard     | 2            | 3                                    |

Three routines read `DIFFICULTY`, and all three rank 3 < 0 < 1 < 2:

- **`$1323E`** adds 0, +5, +10 or 0 (for 0, 1, 2, 3) to a value stored in `($22,A0)`, capped at 16.
- **`$1AC6A`** picks a word from a four-column table per round, for example 8, 10, 12, 6 for 0, 1, 2, 3.
- **`$4DCC2`** caps the counter `$F60A4` at 10, 12, 14 or 8.

Easy gets the smallest value in each, so larger means harder. By the program's own tables, `$20` is the hardest setting. MAME's Hard and Hardest labels look swapped. What the three values control in play wasn't traced.

### Default episode

Bit 4 set gives `EPISODE` (`$F3046`) = 1, and clear gives 2. `EPISODE_SELECT` (`$F3048`) gets a copy. `main` does this at boot, and `attract_loop` does it again after each `game_session` returns (`$24B6`), so a changed switch takes effect from the next game.

The switch only sets the default. On the start screen, `episode_select` (`$29D2`) runs `match_input_code` (`$2B00`) on the players' pressed edges:

- Down three times (`EPISODE_CODE_DOWN` `$2B84`) selects episode 2.
- Up three times (`EPISODE_CODE_UP` `$2B7E`) selects episode 1 again.

Progress is kept in `INPUT_CODE_STEP` (`$F3018`). `game_session` copies the selection into `EPISODE` at `$405A` and sets `$F3044` when the two differ. MAME confirms it: Down ×3 after the coin gave episode 2 in play with the switch at its default. Which table pair is used depends on `$F0D7A`, which `main` sets to 1 unconditionally. No switch sets it.

About 40 places read `EPISODE`, across the story, the rounds and attract. Episode 2 is a different path through the game, not a parameter.

### Demo sounds

```
0039F8  btst    #$6, $80006.l    ; DSW bit 14
003A00  beq     $3a16            ; 0 = demo sounds on
003A02  cmpi.w  #$41f, D0        ; the coin sound always plays
003A06  beq     $3a16
003A08  tst.w   $f300e.l         ; GAME_ACTIVE
003A0E  bne     $3a16
003A10  move.w  #$0, D0          ; attract: silence the request
```

The switch is read on every `sound_update` call. With bit 14 set, the attract mode sends the sound CPU nothing but 0. Over 4000 frames of attract, the default `$BFFF` sent 14 distinct commands besides 0, and `$FFFF` sent only 0. MAME's labels (`$4000` = Off) match.

### Flip screen

`main` writes 0 to `VREG_SCREEN_FLAG` (`$84300`), then sets `FLIP_SCREEN` (`$F0D60`) to 1 if bit 7 is 0 (`$23BC`). Nothing else reads the switch or the flag, except `sound_reset`:

```
003CE8  move.w  $f0d60.l, D0
003CEE  ori.w   #$10, D0
003CF2  move.w  D0, $84300.l     ; sound CPU held in reset, flip in bit 0
003CF8  andi.w  #$ffef, D0
003CFC  move.w  D0, $84300.l
```

The first `sound_reset` comes at the end of `main` (`$23E6`), so the screen flips before attract starts. Later resets (story, round) keep it. MAME's `screen_flag_w` takes bit 0 as flip for all three tilemaps, and the sprite code flips with it. The program does nothing else for flip: no mirrored coordinates and no swapped inputs. Flip is wholly the display hardware's job, which is ticket 07's concern. With the switch on, MAME logged `$84300` ← 0, 0, `$11`, 1, `$11`, 1. Test mode writes `$84300` only as 0 or `$10`, so test mode is never flipped.

### The service switch

Bit 15, active low:

- **At boot,** `main` loops on `trap #15` while it's on (`$2322`–`$232E`). That enters `test_mode`, which never returns.
- **Every `wait_vblank`** spins while it's on (`$724`), so turning it on after boot freezes the game. IRQ 2 still runs, so coins still count. Turning it off resumes the game where it stopped. See [frame-scheduling.md](frame-scheduling.md#wait_vblank).

The power-on test doesn't read it. It's the only way into test mode: `trap #15` appears nowhere else in the code. The other `$4E4F` words in the image are text.

## 2. Test mode

### Entry and the RAM test

`test_mode` (`$20DBC`) is entered by `trap #15`, so it runs in supervisor mode. It sets `SR` = `$2700` (IRQs masked) and tests four RAMs in turn. For each, it clears the RAM, checks every word reads 0 while writing a rising pattern (+3 a word), and then checks the pattern:

| `D7` | Range               | Message on failure  |
| ---- | ------------------- | ------------------- |
| 0    | `$88000`–`$887FF`   | COLOR RAM ERROR     |
| 1    | `$90000`–`$9BFFF`   | VIDEO RAM ERROR     |
| 2    | `$8E000`–`$8FFFF`   | SPRITE RAM ERROR    |
| 3    | `$F0000`–`$FFFFF`   | WORK RAM ERROR      |

A failure goes to `ram_error` (`$21502`). It prints the message and "ADDRESS" with the failing address in 8 hex digits, then spins forever. The power-on test branches to the same routine. A fifth message, ROM ERROR, has a `D7 = 4` setter at `$20F44` (and `$2175E` in the power-on test), but nothing branches to either. It's a ROM check that was taken out.

The work-RAM test overwrites the supervisor stack, so the trap frame is gone. After the test, `test_mode` clears work RAM, refills `SPRITE_TABLE` with a fixed pattern, and clears palette and scroll RAM. It sets `SR` = `$2000` (supervisor, IRQs enabled) and falls into `test_loop`.

### The loop

`test_loop` (`$20FD8`) runs one pass per frame:

1. It takes `TEST_SCREEN` (`$F0100`) & 3.
2. If `TEST_SCREEN_READY` (`$F0102`) is 0, it sets that flag and picks the screen's init routine from `TEST_INIT_TABLE` (`$21012`). Otherwise it picks the screen's step routine from `TEST_STEP_TABLE` (`$2101A`).
3. It jumps to `test_wait_vblank` (`$215CC`), which clears `VBLANK_FLAG`, waits for IRQ 2 to set it, and then does `jmp (A0)`. The routine ends with `bra test_loop`.

IRQ 2 runs the normal `vblank` all through test mode. It reads the inputs into RAM, counts coins and converts credits, and steps `RNG`. The test screens ignore all of that and read the ports directly. `sound_update` never runs, so the coin sound request goes nowhere.

`test_mode` starts by computing two layout registers from a `D6` it has just set to 0: `D5` = 0, which picks the first of two screen positions stored with each string, and `D6` = `$40`, the step between characters. The second positions, and a second input-screen layout at `$20C6E`, are never used. They're probably for a rotated monitor.

### The screens

| `TEST_SCREEN` | Init / step                          | Shows                                                                                       | Inputs (read raw from the ports)                                                                 |
| ------------- | ------------------------------------ | ------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| 0             | `test_grid_init` / `test_grid_step`  | white crosshatch on layer 3                                                                 | 1P START held 6 frames → screen 1                                                                 |
| 1             | `test_colour_init` / `test_colour_step` | four 16-step ramps (white, red, green, blue), columns labelled 0–F                       | 1P START held 6 frames → screen 2                                                                 |
| 2             | `test_sound_init` / `test_sound_step` | "SOUND REQUEST" and a 2-digit hex code (`TEST_SOUND_CODE` `$F010E`)                        | P1 Up / Down held 6 frames: code ±1, wrapping at `$FF`. P1 BUTTON1 held 6 frames: send. 1P START held 6 frames → screen 3 |
| 3             | `test_input_init` / `test_input_step` | 1P and 2P joystick (four digits in a diamond), BUTTON1–4, 1P START, 2P START, SERVICE, COIN1, COIN2, DIP SW1 and DIP SW2 as `12345678` rows, and "PUSH 1P START AND BUTTON1" | 1P START + P1 BUTTON1 held 6 frames → screen 0                              |

- **Hold counting.** Each "held 6 frames" is a counter, `TEST_HOLD` (`$F0104`) or one of the sound test's own counters at `$F0106`–`$F010A`, cleared on any frame the input is up. Reaching 6 acts and clears the counter. Holding START therefore steps through the screens every 7 frames: one init frame, then 6 counted. Holding Up repeats every 6 frames.
- **The input screen.** It reads `$80000`, `$80002`, `$80004` and `$80006` in order and inverts them. Each bit in the per-port mask lists is drawn as `0`, or as a highlighted `1` while it's active. So for the DSW rows, `1` means the switch is on. P1/P2 bits 6–7 are labelled BUTTON3 and BUTTON4, which MAME leaves unmapped for this game.
- **The sound test** sends without the handshake. BUTTON1 pulses `VREG_SCREEN_FLAG` bit 4, which resets the sound CPU, the YM2151 and the OKIs, and then writes the code to `$84308`. It repeats every 6 frames while held. Entering and leaving the screen writes 0 to `$84300` and to `$84308`. MAME logged it at frame 376 after Up ×30 frames: `$84300` ← `$10`, 0, then the latch ← 5.

### Leaving

Nothing in test mode reads the service switch. The input screen only displays it. The four screens cycle until the machine is reset. In MAME, the switch turned off at frame 400 left the program on screen 3, and then screen 0, through frame 520. On the board, leaving test mode means switching off and resetting (or power-cycling). The port's shell needs the same: a reset after the setting changes.

## 3. What master runs must vary

A master run is plain play recorded in MAME, and its input log carries the `DSW` word **once**, in the header (ticket 04, ADR 0007). Two consequences:

- **A DIP change in the middle of a run can't be recorded.** The live reads (the service freeze, the demo-sounds test, the free-play test) differ from boot-time behaviour only at such a change. Differential tests are their only coverage.
- **The parity harness must answer every `$80006` read with the header word**, including bits 0–1, because of the `neg.w` carry.

**Needs a master run.** These steer scene loops, which are translated top-down along the master runs and aren't leaf routines:

1. **Free play** (coin A = 0). `attract_loop` starts on a start button, `draw_credits` prints FREEGAME, and `coinage_read` holds `CREDITS` at 99. It's an operator setting, not a cheat.
2. **Episode 2.** Recording it with the Default episode switch keeps the run plain play. The start-screen code (Down ×3) reaches the same episode, plus `game_session`'s `EPISODE_SELECT` ≠ `EPISODE` branch (`$405A`, which sets `$F3044`). A short second run or a differential test covers that branch.

**Differential tests are enough:**

- **Coinage.** `coinage_read` and `credits_update` with all 8 × 8 coin settings, the service coin, and the 99 cap. They're leaf routines in IRQ 2, driven by the `DSW` word and the pending-coin counts.
- **Lives.** `player1_init`/`player2_init` across all 16 values of bits 0–3, and the keep-the-old-count path. Infinite is a cheat setting and never appears in a master run.
- **Difficulty.** `main`'s decode at `$235C`, including the carry. The three consumers (`$1323E`, `$1AC6A`, `$4DCC2`) read `DIFFICULTY` from RAM, so a test sets it to 0–3 directly. The master runs at the default only reach value 0.
- **Default episode.** The two reads (`$233E`, `$24BE`).
- **Demo sounds.** The branch at `$39F8` in `sound_update`.
- **Flip screen.** The program side is `main` at `$23BC` and `sound_reset`'s write. The display model's flip needs a reference screenshot with flip on. That's a short capture rather than a master run, and ticket 07's question.
- **The service switch in play.** `wait_vblank`'s spin, and `main`'s `trap #15` branch.
- **Test mode.** A run with the service switch on at power-on would fit the log format, but it was dropped (milestone 1 build, ticket 08). Test mode is its own program (`$20DBC`–`$215E2`) and shares nothing with the game but `vblank`. If it's ported, tests cover its RAM test, the four screens, the sound codes and the inputs.

## Open questions

- **MAME's Hard and Hardest look swapped,** going by three of the program's tables. A manual or a board would settle it. The port follows the program either way. Only the shell's labels (ticket 11) depend on it.
- **What the difficulty values control in play** (`($22,A0)` at `$1323E`, `$F60A4` at `$4DCC2`, the per-round word at `$1AC6A`) wasn't traced.
- **`$F0D7A`** is set to 1 at boot and tested at about 30 places, including the choice of episode-code tables. It looks like a build or region constant rather than a setting. It's not a DIP.
- **`$F3044`**, set when the start-screen code changes the episode, wasn't traced.

## Appendix: how the MAME runs were made

MAME 0.289 ran `rodlanda` from `work/mame` with `-rompath roms -noreadconfig`, a scratch `-cfg_directory`, `-video none -sound none -nothrottle` and an `-autoboot_script`.

- **The DSW word.** Setting DIP fields through `ioport.ports[":DSW"].fields` can't reach bit 0: SW2 1 and 2 are both named "Unused", and the `fields` table is keyed by name. So the scripts install a read tap on `$80006` that returns the forced word.
- **Inputs** were pulsed with `field:set_value`.
- **Writes** to `$84300` and `$84308` were logged with write taps.
- **Snapshots of the test screens** were taken with `manager.machine.video:snapshot()`, which works under `-video none`.

| `DSW`  | `DIFFICULTY` | `EPISODE` | `FLIP_SCREEN` | P1 lives | Coin A / B (coins/credits) |
| ------ | ------------ | --------- | ------------- | -------- | -------------------------- |
| `BFFF` | 0            | 1         | 0             | 3        | 1/1, 1/1                   |
| `BFF7` | 0            | 1         | 0             | 2        |                            |
| `BFFB` | 0            | 1         | 0             | 4        |                            |
| `BFF3` | 0            | 1         | 0             | `FFFF`   |                            |
| `BFFC` | 0            | 1         | 0             | 4        |                            |
| `BFF8` | 0            | 1         | 0             | 2        |                            |
| `BFF4` | 0            | 1         | 0             | `FFFF`   |                            |
| `BFF0` | 0            | 1         | 0             | 3        |                            |
| `BF9F` | 3            | 1         | 0             | 3        |                            |
| `BFBF` | 2            | 1         | 0             | 3        |                            |
| `BFDF` | 1            | 1         | 0             | 3        |                            |
| `BFE0` | 1            | 2         | 0             | 3        |                            |
| `BFC0` | 2            | 2         | 0             | 3        |                            |
| `BFA0` | 3            | 2         | 0             | 3        |                            |
| `BF80` | 0            | 2         | 0             | 3        |                            |
| `BFEF` | 0            | 2         | 0             | 3        |                            |
| `BF7F` | 0            | 1         | 1             | 3        |                            |
| `B8FF` |              |           |               |          | 0/99, 1/1; `CREDITS` 99 by frame 299 |
| `BAFF` |              |           |               |          | 2/1, 1/1                   |
| `87FF` |              |           |               |          | 1/1, 4/1                   |

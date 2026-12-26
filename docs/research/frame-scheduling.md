# How the main program schedules its frame

Research for [ticket 01](../tickets/milestone-1/01-how-the-main-program-schedules-its-frame.md), about the World set 2 main program (`rodlanda`, `out/main.bin`, program at address 0).

## Sources

- **The program itself**, disassembled with `build/dis out/main.bin 0 <start> <end>` (`mise run dis`), and the sound program likewise from `out/sound.bin`. Excerpts below are kept short (ADR 0002).
- **MAME's driver**, `src/mame/jaleco/megasys1.cpp` and `megasys1_v.cpp` at mamedev/mame commit `f129bacd` (master on 2026-12-17). It's the source for the board's interrupt wiring, clocks, screen timing and the latches. MAME is 0.289 here.
- **MAME runs with Lua memory taps** (`rodlanda`, default DIPs, no recording): a write tap on `$F0010` logs each IRQ 2 and each `wait_vblank` entry, with its call site (the return address on the user stack) and the CPU cycle within the frame. A write tap on `$84308` counts the sound-latch handshake. The runs covered 8000 frames of attract, and 6000 frames with a coin at frame 300, start at 400 and no other input. The scripts were throwaway and aren't committed. The method is in the [appendix](#appendix-how-the-mame-measurements-were-taken).

## Summary

- The main 68000 takes **IRQ 2 once per frame at scanline 240, the start of vblank**. It's the only interrupt that does any work. IRQ 1 (scanline 96) and IRQ 3 (scanline 16) also fire every frame, but their handlers return at once.
- **All game logic runs outside interrupts, in user mode,** as nested synchronous loops. Each loop iteration starts with `wait_vblank` (`$71E`), then `sound_update` (`$39EC`), then one tick of logic. There are 50 such call sites. During play the loop is `round_loop` at `$4382`, and during attract it's `attract_loop` at `$23EC`.
- **When the game runs out of time, the logic tick takes two (or more) frames.** `wait_vblank` clears the flag when it's entered, so a vblank that passed during the overrun is dropped, and the logic waits for the next one. IRQ 2 still runs every frame, interrupting the logic mid-tick. The logic never runs twice in a frame to catch up.
- **No busy flag exists.** The evidence is in counters that advance once per logic tick while frames keep coming: `$F306E`/`$F306C` in a round, and `$F2FE8` in attract. In the second attract demo, half the logic ticks took two frames.
- **The sound handshake is a busy-wait.** Each loop iteration writes a command to `$84308` and polls `$80008` until the sound CPU echoes it back. The poll gives up after 500 tries, about 51,000 cycles, so a stalled handshake costs about half a frame of CPU time.
- **A frame is 406 × 263 = 106,778 main-CPU cycles at 6 MHz, about 56.19 Hz.**

## 1. Interrupt levels, sources and handlers

### The board (MAME)

The main CPU's clock is `SYS_A_CPU_CLOCK = XTAL(12'000'000) / 2`, 6 MHz, marked "6MHz verified". Rod-Land's machine configs (`system_A_gs88000` for `rodlanda`, `system_A_unkarray` for `rodland`) build on `system_base`. That uses the scanline timer `megasys_base_scanline`, which raises three autovectored levels with `HOLD_LINE`:

```c
// rodland: IRQ 1 & 3 RTE, IRQ 2 valid (sets palette, vregs ...)
if (scanline == 224 + 16) // vblank-out IRQ
    m_maincpu->set_input_line(2, HOLD_LINE);
if (scanline == 80 + 16)
    m_maincpu->set_input_line(1, HOLD_LINE);
if (scanline == 0 + 16)
    m_maincpu->set_input_line(3, HOLD_LINE);
```

The screen is `set_raw(SYS_A_CPU_CLOCK, 406, 0, 256, 263, 16, 240)`, so the visible lines are 16 to 239. MAME's comment calls scanline 240 "vblank-out", but 240 is where vblank begins (`vbstart`). The measurements agree: IRQ 2's first write lands at cycles 97,509 to 97,629 of the frame, which is scanline 240.2 (cycle ÷ 406), in every frame after boot.

MAME itself flags this wiring as uncertain ("Understand properly how IRQs truly works"). For Rod-Land it doesn't matter much, because only level 2 does any work.

### The program's vectors and handlers

The vectors at `$64`, `$68` and `$6C` point to `$418`, `$420` and `$430`. Every other autovector and trap points to the bare `rte` at `$434`, except TRAP 15 (`$BC` → `$20DBC`, test mode).

```
000418  jsr     $390c.l          ; irq1_handler: calls a bare rts
00041E  rte
000420  move.w  #$ffff, $f0010.l ; irq2_handler: VBLANK_FLAG = $FFFF
000428  jsr     $390e.l          ; vblank
00042E  rte
000430  rte                      ; irq3_handler
```

`vblank` (`$390E`) runs at interrupt mask 2 and does the following, in order:

1. It copies the nine scroll-register shadows into the hardware registers:
   - `$F0018`, `$F001C`, `$F0012` → `$84200`/`$84202`/`$84204` (layer 1 x, y, flags)
   - `$F0020`, `$F0024`, `$F0014` → `$84208`/`$8420A`/`$8420C` (layer 2)
   - `$F0028`, `$F002C`, `$F0016` → `$84008`/`$8400A`/`$8400C` (layer 3)

   Logic writes only the shadows, and the hardware sees them once per vblank.
2. It runs five palette jobs, each switched on by a RAM flag the logic sets:
   - `palette_fade_step` `$17056`: fade toward a target, one nibble step per component.
   - `palette_fade_out_step` `$17200`: fade toward black.
   - `palette_upload` `$16F8C`: up to four 256-entry banks copied into `$88000`–`$887FF` from pointers at `$F496E`/`$F4974`/`$F497A`/`$F4980`.
   - `palette_blink_step` `$172B6`: blanks palette blocks and restores them.
   - `palette_cycle_step` `$173A2`: cycles 8 colours every 8 frames.
3. `coinage_read` (`$3868`) reads the coin DIPs into `$F0D72`–`$F0D78`. With the coin-A bits all 0, which is free play, it forces the credits to 99.
4. `coin_switches` (`$3714`) detects edges on the three coin inputs (SYSTEM bits 5–7). It counts them in `$F0D68`/`$F0D6C`/`$F0D70` and requests the coin sound `$41F`.
5. `credits_update` (`$37C6`) converts the coin counts into BCD credits in `CREDITS` (`$F0D62`).
6. `read_system_inputs` (`$738`) reads SYSTEM until 6 consecutive reads agree, at most 10 tries. It stores the result, active-high, in `SYSTEM_HELD` (`$F000C`). Bits 0 and 1 of its low byte (`$F000D`) are the start buttons.
7. `read_player_inputs` (`$6A4`) stores the held buttons in `$F0000` (P1; the address is `WORK_RAM`'s, and Ghidra's export keeps one name per address) and `P2_HELD` (`$F0006`). It stores the buttons pressed since the last vblank in `P1_PRESSED`/`P2_PRESSED` (`$F0002`/`$F0008`), and a copy of the held value in `$F0004`/`$F000A`, kept for the next vblank's edge test.
8. `rng_step` (`$39BE`) does `addi.w #$156F, $F301C`.
9. It calls `bookkeeping_call` (`$130A`) with D0 = 10, which runs `bookkeeping_tick` (`$1B2C`). That ticks two 32-bit vblank counters, `$F22CE` and `$F22D2`, each only while its enable word (`$F22D6`/`$F22D8`) is set. The other bookkeeping services start, stop and clear them. They look like play-time statistics, not a game clock.

With no palette job active, IRQ 2 costs about **3,640 cycles**, from the IRQ to `wait_vblank` seeing the flag (3,610–3,648 over 1,700 round frames). That's about 3.4% of the frame.

## 2. The main loop and the wait

### Reset to user mode

`$400` jumps to the power-on self test at `$215E2`. That tests palette, scroll, OBJ and work RAM with interrupts masked, clears them, and fills the sprite table. It then jumps to `$406`:

```
000406  movea.l #$f8000, A0
00040C  move    A0, USP      ; user stack just below SPRITE_TABLE
00040E  move    #$0, SR      ; user mode, interrupt mask 0
000412  jmp     $22fa.l      ; main
```

From here on, the game runs in **user mode with all interrupts enabled**. User mode can't write SR, so the logic can't mask IRQ 2: the vblank handler can interrupt it anywhere.

`main` (`$22FA`) checks the service switch first (DSW `$8000`, active low, read as bit 7 of byte `$80006`). If the switch is on, it loops on `trap #15` into `test_mode` (`$20DBC`). Otherwise it initialises and falls into `attract_loop` (`$23EC`).

### wait_vblank

```
00071E  clr.w   $f0010.l         ; VBLANK_FLAG = 0, on entry
000724  btst    #$7, $80006.l    ; service switch (active low)
00072C  beq     $724             ;   on: spin here, the game freezes
00072E  tst.w   $f0010.l         ; set by irq2_handler
000734  beq     $724
000736  rts
```

It waits on `VBLANK_FLAG` (`$F0010`), which only `irq2_handler` sets. The power-on test has its own copy of the wait at `$215CC`. Because the flag is cleared on **entry**, a vblank that came before the call is dropped. A side effect: turning on the service switch during play freezes the game inside `wait_vblank` until it's turned off. The vblank handler keeps running, so coins are still counted.

### The loops

No single main loop exists. Every scene is its own loop, and each one starts with `jsr wait_vblank` followed by `jsr sound_update`. There are 50 call sites of `wait_vblank` between `$23EC` and `$78B8`, and they all call `sound_update` right after.

- **`attract_loop`** (`$23EC`, in `main`) checks for credits or a start button (free play). Otherwise it dispatches one tick of the attract state `$F2FE6` through the table at `$2566` (`$2576`, `$2630`, `$2C58`, `$2B8A`), with `$F2FE8` counting the state's ticks down. State 2 (`$2C58`) is the demo, and it calls the same per-tick routines as a round (`$E60C`, `$4B968`, `$1129C` at `$2DBA`). With credits, it calls `game_session`.
- **`game_session`** (`$3D06`) is one long routine with a loop per scene: the start screen at `$3F54`, the story at `$40DC`, then `$41B0`, the round at `$4382`, and the game over at `$756A`, `$7778` and `$78B8`. It returns to `attract_loop` when the game ends. The coin-and-start run went through `$23EC` → `$3F54` → `$40DC` → `$41B0` → `$4382` (1,856 frames) → `$756A` → `$7778` → `$78B8` → `$23EC`.
- **`round_loop`** (`$4382`–`$44CA`) is the in-round tick:

  ```
  004382  jsr     $71e.l           ; wait_vblank
  004388  jsr     $39ec.l          ; sound_update
  00438E  bsr     $79e4            ; ...the round's per-tick routines:
  ...                              ; $7ADE $E60C $4B968 $12FDC $1129C $7E24
  0043BE  jsr     $17e6a.l         ; $177F4 $17AB6 $17E6A
  0043C4  addq.w  #1, $f306e.l     ; ROUND_TICKS
  0043CA  cmpi.w  #$3c, $f306e.l   ; 60 ticks ...
  0043D4  addq.w  #1, $f306c.l     ; ... = one ROUND_SECONDS
  ```

  The round clock counts **logic ticks**, not vblanks. From 55 "seconds" it plays a warning sound (`$33D`) and calls `$7B38` with the remaining count. The loop branches back to `$4382` while either player's `$16(A0)` word is nonzero (A0 = `$F4124` or `$F41A4`), and leaves for `$7514` or `$5398` otherwise.

With the player idle in round 1, a tick of `round_loop` reached `wait_vblank` at a median cycle of 69,971 of the following frame (10th percentile 62,129, 90th percentile 80,089, latest 87,587). Taking off the 3,640-cycle IRQ, that's a logic tick of about 72,000 cycles and about 27,500 cycles to spare. Only 3 of 1,856 ticks overran.

## 3. What slowdown looks like

**One logic tick spans two frames, and the next vblank is dropped.** When a tick runs past scanline 240:

1. IRQ 2 interrupts the logic. It sets `VBLANK_FLAG`, uploads the scroll shadows and pending palette jobs as they stand mid-tick, steps the RNG and reads the inputs.
2. The logic finishes and calls `wait_vblank`, which clears the flag that was just set.
3. The logic waits for the **next** IRQ 2, so this tick took two frames, and the scroll and palette values written late in it show a frame later.

Logic never catches up: it runs at most once per vblank. Frames 5900–5913 of attract (state 2, the second demo) show this. `I` marks IRQ 2 and its cycle. `W` marks `wait_vblank` being entered, with its caller and cycle.

```
5900 I@97515 W023EC@88335
5901 I@97517                  <- no wait: the tick that started at 5900 overran
5902 I@97519 W023EC@101757    <- ... ending after this frame's IRQ, whose flag it clears
5903 I@97531 W023EC@96847
5904 I@97513 W023EC@89527
5905 I@97525                  <- overrun
5906 I@97587 W023EC@104019
```

Measured as "IRQ 2s between two `wait_vblank` entries", which is frames per logic tick:

| Run                              | 1 frame | 2 frames | 5–6 frames |
| -------------------------------- | ------: | -------: | ---------: |
| attract, all (frames 101–8000)   |   6,954 |      452 |          8 |
| attract, demo 2 (frames 5600–6900) |     434 |      433 |          0 |
| coin + start, `round_loop`        |   1,853 |        3 |          0 |

The 5–6 frame ticks happen at scene changes and after sound resets (section 4), not under game load.

**The evidence in RAM** is any counter that advances once per logic tick, compared with the frame count:

- `ROUND_TICKS` `$F306E` (0–59) and `ROUND_SECONDS` `$F306C`, in a round.
- `ATTRACT_TICKS` `$F2FE8`, which counts down once per tick in attract. In the first demo it fell 247 per 250 frames. In the second it fell 225, 178, 149, 150 and 171 per 250 frames.

There is **no busy flag or frame-skip counter**. `VBLANK_FLAG` is `$FFFF` after any IRQ 2 until the next `wait_vblank`, slow tick or not, so it doesn't show slowdown in a per-frame dump.

**What still changes every frame, slow or not**, because IRQ 2 does it:

- The scroll registers.
- Palette fades, uploads, blinks and cycling. Fades and cycles move in frames, so under slowdown they run fast compared with the game.
- Coins and credits.
- The `P*_HELD`/`P*_PRESSED` inputs.
- `RNG` `$F301C`, which gains `$156F` per vblank as well as one step per `random` (`$39C8`) call.
- The bookkeeping timers.

So in a slow frame, a reference dump differs from the previous frame in these, and the logic's own state either doesn't change or is half done.

**Parity hazards** for the CPU-time model:

- **Pressed edges are lost.** `P*_PRESSED` is recomputed every vblank. A press whose edge falls in a frame the logic skips is gone before the logic reads it.
- **IRQ 2 lands mid-tick.** When a tick overruns, IRQ 2 lands in the middle of it and copies half-written scroll shadows to the display.
- **`palette_blink_step` clobbers A2.** `$172B6` saves only D0/A0–A1 but loads A2 (`movea.l ($4,A0), A2` at `$172F8`). While a blink job is active, an IRQ 2 that lands mid-tick overwrites the interrupted logic's A2. That's a bug in the original. In a round it can only show in slow frames, but it also outlasts the blinks that start a special round: there `strike_enemies` reads an enemy's place through A2 without setting it (`$4F2AA`), and gets the words at `$F51A4` and `$F51A6`. The ball and the ricochet don't use what it stores there, but the dart (`$4C184`) and the star (`$4C4AC`) would.
- **The sprite list is buffered two frames.** MAME's `screen_vblank` copies OBJ RAM and the work-RAM sprite table at `$F8000` at the start of vblank, and shows them two frames later ("Sprite are TWO frames ahead"). A slow tick still writing `$F8000` at scanline 240 gets a half-built sprite list buffered.

## 4. Talking to the sound CPU

### The wiring (MAME, `megasys1A_map` and `megasys1A_sound_map`)

| Direction    | Main CPU                                      | Sound CPU            | Latch             |
| ------------ | --------------------------------------------- | -------------------- | ----------------- |
| main → sound | write `$84308` (`IO_SOUND_LATCH`/`VREG_SOUND_LATCH`) | read `$040000`  | `soundlatch[0]`, 16-bit |
| sound → main | read `$80008`                                 | write `$060000`      | `soundlatch[1]`, 16-bit |

Writing `$84308` also raises the sound CPU's IRQ 4 (`soundlatch_w`: `set_input_line(4, HOLD_LINE)`). Bit 4 of `$84300` (`screen_flag_w`) holds the sound CPU, the YM2151 and both OKIs in reset.

The Rod-Land sound program never takes that IRQ. It runs with `ori #$700, SR` (MAME: "rodland & rodlandj all rte (4 is different, but rte)"). Instead it polls YM2151 timer A:

```
00046E  ...                       ; YM regs: $10=$EC, $11=$00 (timer A = 944), $14=$05
0004AA  move.w  $80002.l, D6      ; YM2151 status
0004B0  btst    #$0, D6           ; timer A overflow?
0004B4  beq     $4aa
0004BE  bsr     $18a0             ; $14=$15: clear the flag, reload
0004C2  move.w  $40000.l, D0      ; command from the main CPU
0004C8  move.w  D0, $60000.l      ; echo it straight back
```

So the sound CPU reads the latch and echoes it **once per timer A period**: 64 × (1024 − 944) / 3.5 MHz = 1.463 ms. That's about 683 Hz, about 8,780 main-CPU cycles, about 12 per frame. The 3.5 MHz is MAME's YM clock, `SOUND_CPU_CLOCK/2`, marked "verified".

### The main side

The logic requests a sound by writing `SOUND_REQUEST` (`$F0D64`): the high byte is the channel (0, 2, 3 or 4) and the low 12 bits are the code. Every loop iteration's `sound_update` (`$39EC`) then does the following:

- With demo sounds off (DSW `$4000`), it silences everything in attract except the coin sound `$41F`. `GAME_ACTIVE` (`$F300E`) is `$FFFF` while a credit is being played.
- It handles channel 0 (music, current code in `$F3020`) **on every call**, even when the code hasn't changed.
- It handles channels 2–4 (`$F3024`/`$F3028`/`$F302C`: code plus a hold count) by priority and hold time. When a hold expires, it sends `$200`/`$300`/`$400`.

The handshake loop itself:

```
003B6C  move.w  #$1f4, D2         ; 500 tries
003B70  subq.w  #1, D2
003B74  beq     $3b92             ; give up
003B78  move.w  (A0), $84308.l    ; command -> latch
003B7E  move.w  $80008.l, $f301e.l ; SOUND_ECHO
003B88  move.w  $f301e.l, D0
003B8E  cmp.w   (A0), D0
003B90  bne     $3b70             ; until the echo matches
```

Measured over 3000 frames with a coin and start:

- **The echo usually matches on the first try**, in 2,811 of 2,823 handshakes. That's because the reply latch still holds the echo of the same command from an earlier call.
- **A new command waits for the next timer A tick.**
- **The poll times out after 499 writes, about 50,980 cycles, about 102 cycles per try.** This happened in 11 handshakes, all in the frames right after `sound_reset` (`$3CBE`). That routine pulses `$84300` bit 4 at the start of the story (`$40BA`) and of a round (`$4230`). The rebooting sound program spends its first ~6 frames clearing its RAM: a 24-cycle loop × 32,768 words at 7 MHz is about 112 ms. So the main CPU spends about half of each of those ~6 frames polling.

## 5. What a frame is

| Quantity             | Value                       | Source                                                   |
| -------------------- | --------------------------- | -------------------------------------------------------- |
| Main CPU clock       | 6 MHz (12 MHz / 2)          | `SYS_A_CPU_CLOCK`, "6MHz verified"                       |
| Pixel clock          | 6 MHz, the same clock       | `set_raw(SYS_A_CPU_CLOCK, ...)`                          |
| Line                 | 406 clocks, 256 visible     | `set_raw` htotal/hbstart                                 |
| Frame                | 263 lines, 224 visible (16–239) | `set_raw` vtotal/vbend/vbstart                        |
| Refresh              | 6e6 / 106,778 = **56.19 Hz** (17.796 ms) | MAME `refresh_attoseconds` = 17,796,333,333,262,148 |
| **Cycles per frame** | **406 × 263 = 106,778**     | the pixel clock is the CPU clock                         |
| IRQ 3 / 1 / 2        | lines 16 / 96 / 240, every frame | `megasys_base_scanline`                             |
| Sound CPU            | 7 MHz 68000, YM2151 at 3.5 MHz | `SOUND_CPU_CLOCK`, "7MHz verified"                    |

Out of the 106,778 cycles, IRQ 2 takes about 3,640 without palette jobs. IRQ 1 and IRQ 3 cost only their exception overhead plus `rte` (IRQ 1 also a `jsr`/`rts`), a few dozen cycles each. `sound_update` takes almost nothing when the echo is stale, and up to about 51,000 cycles when it times out. Everything else is the logic tick. The original's slowdown appears when the logic tick plus everything else in the frame runs past scanline 240 of the frame after the one it started in.

## Open questions

- **The IRQ wiring is MAME's reading, not a schematic.** For Rod-Land only IRQ 2 does any work, so getting IRQ 1 or IRQ 3 wrong costs at most a few dozen cycles a frame.
- **MAME's cycle counts are approximate.** The 68000 core's cycle counts and MAME's CPU interleaving (`set_maximum_quantum` 120 kHz) bound the precision of the cycle measurements. They're good for "which frames overran", not for exact cycles.
- **MAME's OKI status is forced to 0.** `m_ignore_oki_status = 1` means that if the sound program ever waits on OKI status, the sound CPU's timing, and so its echo latency, may differ from the board's.
- **The echo latency depends on the sound CPU's phase.** It's the YM timer's phase at the moment of the request. A CPU-time model of slowdown has to choose how to account for it: model the timer, or take the measured latency.
- **When MAME's frame dumps are taken is unconfirmed.** `tools/capture.lua` dumps from `add_machine_frame_notifier`. Whether that runs before or after IRQ 2's handler in the same frame wasn't checked here. It matters when aligning master-run dumps with the port's frames.

## Appendix: how the MAME measurements were taken

Write taps were installed with `space:install_write_tap` on `$F0010` and `$84308`, and a read tap on `$F0010` for the moment `wait_vblank` exits. The position within the frame came from `screen:time_until_pos(0, 0)`: 106,778 − t × 6 MHz, modulo 106,778. The call site came from `read_u32(USP) − 6` while `clr.w $F0010` executes. MAME 0.289's Lua has no `screen.vpos`, and `cpu.state["SP"]` is the supervisor stack in user mode, so `USP` has to be read. An error inside a tap callback silently uninstalls the tap. The coin and start buttons were pulsed with `ioport.ports[":SYSTEM"].fields[...]:set_value`.

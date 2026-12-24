# How the sound program is built

Research for [ticket 08](../tickets/milestone-1/08-how-the-sound-program-is-built.md), about the World set 2 sound program (`rodlanda`, `out/sound.bin`, loaded at address 0 of the sound 68000).

## Sources

- **The program itself**, disassembled with `build/dis out/sound.bin 0 <start> <end>`. `dis` always labels from `re/symbols.txt`, so for the sound program it was run from a scratch directory whose `re/symbols.txt` links to `re/symbols-sound.txt`. Code runs from `$400` to `$21A8`, and data follows. Excerpts below are kept short (ADR 0002).
- **MAME's driver and the cores it uses**, at mamedev/mame commit `f129bacdd2cb95560e5b43a5458145937061bbaa` (master on 2026-12-17), the same commit as [frame-scheduling.md](frame-scheduling.md) and [sound-chip-cores.md](sound-chip-cores.md):
  - `src/mame/jaleco/megasys1.cpp`, `megasys1.h` and `megasys1_v.cpp` for the wiring;
  - `3rdparty/ymfm/src/ymfm_fm.ipp` and `ymfm_opm.cpp`, and `src/devices/sound/ymfm_mame.h`, for YM2151 timers and busy;
  - `src/devices/machine/gen_latch.cpp` for the latches.
- **MAME 0.289 with Lua taps** on `:audiocpu` (the sound 68000's tag) and `:maincpu`: `rodlanda`, default DIPs, no recording. One run is 8,000 frames of attract. The other is 6,000 frames with a coin at frame 300, start at frame 400 and no other input. A third run diffed the sound RAM between latch reads for frames 1800–1899 of attract. A fourth used MAME's debugger to trace the sound CPU's instructions for frames 1731–1736. The scripts were throwaway and aren't committed. The method is in the [appendix](#appendix-how-the-mame-measurements-were-taken).

Sound-CPU cycles are at 7 MHz, main-CPU cycles at 6 MHz. One sound-CPU cycle is 6/7 of a main-CPU cycle.

## Summary

- **The sound program is a polling loop timed by YM2151 timer A, with no interrupts.** After reset it clears all 64 KB of RAM (786,604 cycles, 6.31 frames), starts timer A at 944 and then loops. Each time it sees the timer-A flag, it clears the flag, reads the latch, echoes the value straight back and runs one **timer-A tick** of every active sound.
- **The timer is free-running: 10,240 sound-CPU cycles (8,777.1 main-CPU cycles) per period, about 12.17 per frame.** It doesn't wait for the program, so a timer-A tick whose work outlasts the period loses the periods it covers. The work runs from 720 cycles when idle to 303,384 when a song starts. In MAME, 1.0% (attract) and 1.6% (play) of timer periods were lost this way.
- **A command is a group in the high byte and a code in the low byte.** The six groups (0–5) are priority slots, each with 16 tracks: 8 FM channels, 4 voices on OKI #1 and 4 on OKI #2. Every group starts its code from the same 68-entry table at `$9000`. Group 2 takes only the OKI tracks, group 3 FM 6–7 plus the OKI tracks, and the others all 16. Groups 2–5 take priority over group 0 (music), and group 1 is muted while group 0 plays. A code that's already playing in its group is ignored. A code of 0 stops the group, which is what main's hold-expiry `$200`/`$300`/`$400` do.
- **The echo appears at the first latch read after main's write, plus 16 cycles.** That read comes 336–394 cycles after the next timer-A expiry, or about 408 cycles after the current timer-A tick's work ends if that runs past the expiry. A new command took main 706–8,840 main-CPU cycles to see, with a median of 4,430 in play and 5,606 in attract. After `sound_reset`, the first echo comes 798,452 sound-CPU cycles (684,387 main-CPU cycles, 6.41 frames) after the reset is released.
- **The program reads OKI status** while starting samples, and would wait on it. MAME's status of 0 means it never waits.
- **Sound RAM is 12 KB of track and group state at `$E0000`–`$EBCB1`, plus the stack.** While music plays, about 14 bytes change per timer-A tick, mostly duration and gate countdowns. In MAME, the frame notifier fell inside a timer-A tick's work in 26% of attract frames and 41% of play frames.

## 1. Reset path and main loop

### Wiring (MAME)

- The sound 68000 runs at 7 MHz (`SOUND_CPU_CLOCK`, "7MHz verified"). The YM2151 runs at 3.5 MHz (`SOUND_CPU_CLOCK/2`, "verified") and the OKIs at 4 MHz (`system_base`).
- Main's write to `$84308` goes to `soundlatch[0]`, read at `$040000`, and raises IRQ 4 with `HOLD_LINE` (`soundlatch_w`). The YM2151's IRQ also goes to IRQ 4 (`sound_irq`). The sound program writes its reply to `$060000`, which is `soundlatch[1]`, read by main at `$80008` (`megasys1A_sound_map`).
- Bit 4 of `$84300` holds the sound CPU in reset and resets the YM2151 and both OKIs (`screen_flag_w`, `megasys1_v.cpp`). `soundlatch[1]` isn't reset, so main keeps reading the last echo from before the reset.

### Vectors and reset

All vectors point to a bare `rte` at `$40E`, except reset (`$400`) and level 4 (`$70` → `$40A`, also an `rte`). MAME's comment matches: "rodland & rodlandj all rte (4 is different, but rte)". Nothing is taken in practice. The program runs at mask 7 throughout, and no taken exception ever fetched `$70`–`$73` in the runs.

```
000400  ori     #$700, SR          ; reset
000404  jmp     $412.l
000412  ori     #$700, SR          ; sound_init
000416  movea.l #$f0000, A7        ; stack at the top of RAM ($F0000 mirrors $E0000)
00041C  move    A7, USP
00041E  clr.w   D7
000420  lea     $e0000.l, A6
000426  lea     $f0000.l, A5
00042C  move.w  D7, (A6)+          ; ram_clear: 32,768 words, 24 cycles each
00042E  cmpa.l  A6, A5
000430  bne     $42c
```

Then `sound_init` stores three constants that later code reads back:

- `TRACK_SIZE` = `$1F4`, the size of a track;
- `TRACK_VOICE_OFS` = `$120`, the offset of a track's copy of its FM instrument;
- `GROUP_SIZE` = `$1F40`, which is 16 tracks.

It then programs the YM2151 timer through `ym_write_raw` (`$18A0`):

| Register | Value | Meaning |
| --- | --- | --- |
| `$14` | `$14` | clear the timer-A flag, enable timer A's flag |
| `$10` | `$EC` | timer A high 8 bits |
| `$11` | `$00` | timer A low 2 bits: CLKA = 944 |
| `$14` | `$05` | load (start) timer A, flag enabled |

It sets `CMD_NONZERO` to 1 and falls into `main_loop`. It writes no other chip register at reset. Two YM setup blocks that would set the LFO, noise and test registers (`$7C2` and `$962`) are unreferenced. The program has no indirect jumps, so they're dead.

**Measured:** from the release of reset to the write of `$1F4` into `TRACK_SIZE`, the clear takes **786,604 sound-CPU cycles** (112.37 ms, 674,232 main-CPU cycles, 6.31 frames). That's 32,768 × 24 for the loop plus 172 for the reset exception and setup. It was the same at both power-ons and after all 7 `sound_reset`s, to within half a cycle. The load write to `$14` follows 1,216 cycles later.

### main_loop

```
0004A6  ori     #$700, SR          ; main_loop
0004AA  move.w  $80002.l, D6       ; YM2151 status
0004B0  btst    #$0, D6            ; timer-A flag?
0004B4  beq     $4aa               ;   36 cycles a poll
0004B6  move.w  #$14, D0
0004BA  move.w  #$15, D1
0004BE  bsr     $18a0              ; $14 = $15: clear the flag (timer keeps running)
0004C2  move.w  $40000.l, D0       ; command_read
0004C8  move.w  D0, $60000.l       ; echo it back, unchanged
0004CE  ...                        ; decode (section 2), then timer_tick, then jmp main_loop
```

**Timer A in ymfm** (`ymfm_fm.ipp`) is free-running:

- `engine_timer_expired` sets the flag and restarts the timer at once.
- `update_timer` only restarts it if it isn't already running, so the `$14 = $15` write clears the flag without moving the phase.
- The period is (1024 − 944) × 32 operators × prescale 2 = 5,120 YM clocks, which is **10,240 sound-CPU cycles**. In main-CPU cycles that's 8,777.14, or 12.165 per 106,778-cycle frame.

The flag is a single bit, so expiries that pass while the program is busy merge into one.

**Measured (all timer-A ticks in both runs):**

- From the computed expiry (load write + k × 10,240) to the latch read takes 336–394 cycles (median 376) when the program was idle at the expiry. That's 0–36 for the poll, then the `$14` write with its busy-wait (section 3).
- Latch read to latch read: median 10,236, with 10,222–10,274 between p10 and p99. The 36-cycle poll quantises the phase, and the mean stays at the timer's 10,240 whenever no period is lost.
- When the previous timer-A tick ran past the expiry, the flag is already set and the latch read follows the end of the work by about 408 cycles.
- The echo write always follows the latch read by **16 cycles**.

### What a timer-A tick does

`timer_tick` (`$AF6`):

1. It sets `CMD_NONZERO` to 1 and copies the six group codes to `ACTIVE_CODES`.
2. It runs each active group, in the order 2, 3, 4, 5, 0, 1 (`tick_group2` … `tick_group1`). After group 0, if it was active, it sets `G1_MUTED`.
3. It clears `G1_MUTED` and the 16 claim flags (`FM_CLAIMED`, `OKI1_CLAIMED`, `OKI2_CLAIMED`) and jumps back to `main_loop`.

A group's tick runs its tracks in a fixed order: FM 0–7, OKI #1 voices 1, 2, 4, 8, then OKI #2 voices 1, 2, 4, 8 (only the ones the group owns). Each track:

- counts its note duration down by one;
- on reaching 0, fetches and runs sequence words until the next note or rest;
- runs gate (key-off), pitch-sweep and roll steps;
- claims its FM channel or OKI voice for the rest of the timer-A tick.

`ym_write` (`$1866`) drops any write to a channel that an earlier group has claimed in this timer-A tick, and every write while `G1_MUTED` is set. **Priority is the processing order.** Group 0 is the music: it plays under whatever groups 2–5 have claimed this timer-A tick, and its claims mute group 1.

A command whose high byte isn't 0–5 skips `timer_tick` altogether (`jmp $4a6`), so nothing advances in that period. Main never sends one: its `SOUND_REQUEST` value `$600` isn't sent.

## 2. The command set

`command_read` splits the word: the high byte selects the group and the low byte the code (`$00`–`$FF`, compared as a byte).

| High byte | Group | Code slot | Starts with | Tracks | Main sends it on |
| --- | --- | --- | --- | --- | --- |
| `$00` | 0, music | `G0_CODE` | `release_fm_tracks`, `start_code_16` | FM 0–7, OKI 1–8 (all 16) | channel 0 |
| `$01` | 1 | `G1_CODE` | `release_fm_tracks`, `start_code_16` | all 16 | never |
| `$02` | 2 | `G2_CODE` | `start_code_8` | OKI #1 and #2 only | channel 2 |
| `$03` | 3 | `G3_CODE` | `release_fm6_fm7`, `start_code_10` | FM 6–7, OKI 1–8 | channel 3 |
| `$04` | 4 | `G4_CODE` | `release_fm_tracks`, `start_code_16` | all 16 | channel 4 |
| `$05` | 5 | `G5_CODE` | `release_fm_tracks`, `start_code_16` | all 16 | never |

- **One code table for every group.** `SEQ_TABLE` (`$9000`) holds 68 codes (`$00`–`$43`), 64 bytes each: 16 longword pointers to sequence data, one per track, null for an unused track. `start_code_16` takes all 16 entries, `start_code_10` entries 6–15 and `start_code_8` entries 8–15. So a code's FM part is lost in group 2, and its FM 0–5 part in group 3. Code 0 is all null, and codes `$1B`–`$1E` are empty too.
- **A repeated code is ignored.** If the new code equals the group's current code (`G0_CODE` …), the program skips straight to `timer_tick`. That's why main can re-send the music command every tick (frame-scheduling.md, section 4) without restarting it. The code slot isn't cleared when a sequence ends by itself, so a finished effect can't be retriggered until its group gets code 0.
- **Code 0 stops the group.** It sets `CMD_NONZERO` to 0 and stores 0 as the group's code. It releases the group's FM tracks, then starts code 0, whose null pointers leave every track idle. `release_track` (`$1C5A`) also looks through the other groups for a track still playing on the same FM channel, and reloads that track's instrument, but at the released track's volume.
- **Main's hold expiry, `$200`/`$300`/`$400`,** is exactly this for groups 2–4. It frees the effect's channels to the music underneath and lets the same effect be requested again. Main writes it once, without waiting for the echo (`$3BFA`, `$3C4C`, `$3C9E` in the main program).
- **`$00FF`** is a music fade, `cmd_fade_out` (`$742`). If no fade is running, it sets `MUSIC_FADING` (group 0's header `+$C`) and `FADE_TIMER` = 80. Each time `FADE_TIMER` runs out (it's reloaded to 96 timer-A ticks), group 0's FM tracks get one attenuation step quieter, and a track past 100 steps skips a sequence word and ends the fade, where it was meant to end itself (section 7). On the OKI tracks, `MUSIC_FADING` just freezes them: `oki1_track_tick` jumps over its own fade code at `$1394`. Any other group-0 command clears `MUSIC_FADING`. Main never sent `$00FF` in these runs.

**What main sent** in the two runs:

- `$0000`, `$0001`, `$000B`, `$000C`, `$0011`, `$0014` and `$001A` (music);
- `$032A`–`$033B` (group 3 effects) and `$041F` (the coin);
- `$0300` and `$0400` (hold expiry).

Main's `sound_update` gives group-2 codes `$216`–`$225` their own hold times, but no group-2 request came up in these runs. Main's request words are 12 bits wide, but only the low byte reaches a code here.

### Sequence data

Each track reads 16-bit words through its pointer (`+$08`). `fm_fetch` (`$12DA`), `oki1_fetch` (`$149A`) and `oki2_fetch` (`$157E`) read on until a note or rest:

- **Up to `$8100`, a note.**
  - On FM, the high byte indexes `NOTE_PITCHES` (`$22CE`, written to KC/KF), shifted by the octave and transpose fields.
  - On an OKI track, the high byte is the phrase number.
  - The low byte indexes `DURATIONS` (`$238E`), and the result is multiplied by the group's tempo (header `+$8`) into the track's countdown `+$04`. That's measured in timer-A ticks.
  - With the group header's `+$4` set (`$EC`), the low byte is used raw.
  - Indexes of `$0C` and up also set a roll count (`+$90` = 3).
- **`$80xx`, a rest:** a key-off, with the same duration rule.
- **Above `$8100`, an opcode.** `seq_opcode` (`$193E`) compares the high byte:

| Opcode | Effect |
| --- | --- |
| `A3` | the next word is the group's tempo (header `+$8`) |
| `A4` | FM level offset `FM_LEVEL_OFS`; 0 also restores the track level from `+$FC` |
| `A7` | key-on operator mask (`+$C0`, default `$78`) |
| `B0` | track level (`+$0C`, `+$FC`) and rewrite operator levels, unless fading |
| `B1` | octave (`+$20`) |
| `B2` | gate ratio (`+$44`) |
| `B3` | instrument: copy `$6A` bytes from `INSTRUMENTS` (`$2400` + n × `$6A`) to `+$120`, then `load_instrument` |
| `B4` | pan and enable bits (`+$2C`), and write register `$20+ch` |
| `B5` | key fraction ×8 (`+$3C`, `+$B8`) |
| `B6` | detune (`+$1C`) |
| `B7` / `B8` | tie on and off (`+$D8`, the gate saved in `+$DC`) |
| `B9` | pitch sweep from the next word (`+$CC`, `+$C4`, `+$C8`, `+$D0`, `+$F4`) |
| `BA` | `+$A8` ×8 (not read anywhere else) |
| `BC` | level curve (`+$14`, a row of `LEVEL_CURVES`) |
| `BD` | OKI level offset `OKI_LEVEL_OFS`; 0 restores the track level |
| `E0` / `E1` / `E2` / `E3` | YM `$18` (LFO rate), `$1B` (waveform), `$19` AMD, `$19` PMD |
| `E4` | LFO reset before each note (`+$24`: YM `$01` = 2, then 0) |
| `E5` | YM `$0F` (noise), then reload the instrument |
| `E6` | operator levels in the instrument copy, on the carriers (`CARRIER_MASKS`) |
| `E7`–`EB` | single fields in the instrument copy |
| `EC` / `ED` | group header `+$4` (raw durations) / `+$0` |
| `EE` | auto-pan (`+$104`–`+$114`) |
| `F0` | jump to the next longword |
| `F2` / `F4` | call the next longword / return (`+$88`) |
| `F5` | end the track (`+$100`), and `release_track` |
| `F6` / `F7` | loop start (count in the low byte) / loop end, nested (`+$28`, stack at `+$48`) |
| `F8` / `F9` | set a mark / go to it (`+$8C`) |
| anything else | skip one word |

A comparison with `#$1930` at `$1B7C` can never match a masked high byte, so its handler (`+$B0`) is dead.

## 3. How it drives the chips

### YM2151

- **Every write goes through `ym_write_raw` or `ym_write`.**
  - It writes the register number to `$80000`, then calls `ym_wait_busy` (`$18B6`), which polls status bit 7 until it clears.
  - It writes the value to `$80002` and calls `ym_wait_busy` again.
  - `ym_write` also returns at once if the channel is claimed or `G1_MUTED` is set (section 1).
- **Busy in ymfm:** each data write makes the chip busy for 32 × prescale 2 = 64 YM clocks (`ym2151::write_data`, `ymfm_set_busy_end`). That's **128 sound-CPU cycles**, so a write pair costs about 130 cycles of polling on top of its own instructions.
- **The registers written are:**
  - `$08` (key on with the `+$C0` operator mask, or key off);
  - per channel: `$20+ch` (pan, FB, CON), `$28+ch`/`$30+ch` (KC, KF) and `$38+ch` (PMS, AMS);
  - per operator, in the order M1, C1, M2, C2 (`$40`, `$50`, `$48`, `$58`): DT1/MUL, TL, KS/AR, AMS-EN/D1R, DT2/D2R and D1L/RR;
  - from opcodes: `$01`, `$0F`, `$18`, `$19` and `$1B`;
  - the timer registers at reset and once per timer-A tick.
- **An instrument load** (`load_instrument`, `$166C`) is 26 writes: 2 channel registers and 6 for each of the 4 operators. Carrier levels add the track level, the curve and `FM_LEVEL_OFS`, and are clamped at `$7F`.
- **The only YM read is status:** the timer-A flag in `main_loop`, and the busy bit.

### The OKI M6295s

`oki1_fetch` starts a sample on OKI #1 (`$A0000`) like this, if the voice isn't claimed and `G1_MUTED` is clear:

1. Write the voice's stop command (`voice << 3`), then wait for the voice and delay.
2. Write the phrase select (`$80` | phrase), then wait and delay.
3. Write the start command (`voice << 4` | attenuation), then wait and delay. The attenuation is the track level plus `OKI_LEVEL_OFS`, clamped to 0–8.

`oki2_fetch` does the same on OKI #2 (`$C0000`), with two differences: it waits without the delay after the phrase and start writes, and its start command takes the track level alone (`OKI_LEVEL_OFS` is computed and then unused).

- **The waits read OKI status.** `oki1_wait_voice` (`$2014`) and `oki2_wait_voice` (`$2038`) read the status word and loop while the voice's bit in the low nibble is set.
  - For voices 1, 2 and 4 that's bits 0–2.
  - For voice 8, a `move.w D5, D6` overwrites the intended bit 3 with 4, so the wait never waits.
  - In MAME the status read returns 0 (`m_ignore_oki_status`, `oki_status_r`), so no wait ever spins. In the play run, all 97 timer-A ticks that wrote to an OKI also read its status.
- **What a real status would do.** If the status reported the voice busy, the wait after the start command would spin until the phrase ends. MAME's comment on other Mega System 1 games (avspirit, 64street) describes exactly that slowdown. The port's OKI status must return 0, as [sound-chip-cores.md](sound-chip-cores.md) already says.
- **`oki_delay`** (`$2000`) counts down `$36` plus the group header's first word, which is always 0 here (`ED` writes a long 1). That's 54 loops of 14 cycles, about 820 cycles a call. A sample start costs about 2,700 cycles on OKI #1 and about 1,000 on OKI #2.
- **No OKI register is read other than status,** and there's no banking.

## 4. RAM

| Address | Size | Contents |
| --- | --- | --- |
| `$E0000`–`$EBB7F` | 6 × `$1F40` | six groups of 16 tracks, `$1F4` bytes each. The group base is `$E0000` + slot × `$1F40`, and the slots in order hold groups 2, 3, 4, 5, 0, 1 (`G2_TRACKS` … `G1_TRACKS` name the first track each group uses). Groups 2 and 3 leave their FM slots 0–7 and 0–5 unused. |
| `$EBBA0` | word | `CUR_CON`, the current instrument's connection (a scratch value) |
| `$EBBBC`–`$EBBC7` | 3 longs | `TRACK_SIZE`, `TRACK_VOICE_OFS`, `GROUP_SIZE` (constants) |
| `$EBBC8`–`$EBBDD` | words | `G0_CODE`, `G1_CODE`, `G2_CODE` … `G5_CODE` (with gaps) |
| `$EBBE4`–`$EBC53` | 16 bytes each | group headers `G2_HDR`, `G3_HDR`, `G4_HDR`, `G5_HDR`, `G0_HDR`, `G1_HDR`: `+$0` long (`ED`), `+$4` long raw-duration flag (`EC`), `+$8` tempo, `+$C` fading (`MUSIC_FADING` for group 0) |
| `$EBC5C`–`$EBC7B` | 16 words | `FM_CLAIMED` (8), `OKI1_CLAIMED` (4), `OKI2_CLAIMED` (4), cleared after every timer-A tick |
| `$EBC7C`–`$EBC87` | 6 words | `ACTIVE_CODES`, the group codes copied at the start of each timer-A tick |
| `$EBC88`–`$EBCB1` | words | `G1_MUTED`, `CMD_NONZERO`, `RESTORE_PENDING`, `TMP_CODE`, `FM_LEVEL_OFS`, `OKI_LEVEL_OFS`, `LOOP_COUNT`, `FADE_TIMER` |
| `$EBCB2`–`$EFEFF` | | never written after the clear: no instruction addresses it, and the RAM diff saw no change there |
| below `$F0000` | | the stack (`$F0000` mirrors `$E0000`, so it grows down from `$EFFFF`). It's under 200 bytes deep: `movem` of 15 registers plus a few calls. |

**A track** (`$1F4` bytes):

- `+$00` started flag (long), `+$04` duration countdown (long) and `+$08` sequence pointer (long, null when idle);
- `+$0C` level, `+$10` instrument or phrase, `+$14` curve, `+$18` transpose, `+$1C` detune and `+$20` octave;
- `+$28`–`+$87` loop stack, `+$88` call return and `+$8C` mark;
- `+$90`–`+$F4` gate, roll and sweep state, `+$F0` the current note word, and `+$FC` the saved level;
- `+$100` ended flag (long) and `+$104`–`+$114` auto-pan;
- `+$120`–`+$189` the instrument copy.

**What changes per timer-A tick** (frames 1800–1899 of attract, 1,179 timer-A ticks, group 0 and group 3 effects playing):

- About **14 bytes a timer-A tick** (16,831 in all): 15,438 in group 0's tracks, 1,020 in group 3's, 24 in the globals and 349 in the stack.
- Each playing track's duration countdown (`+$06`, the low word of `+$04`) changes almost every timer-A tick. Next is its gate countdown (`+$40`).
- On a fetch: the sequence pointer `+$08`, the note `+$F0`, the level and the KF.
- Globals changed rarely. At a latch read the stack pointer is back at `$F0000`, so the whole stack is dead there. It changed only where deeper calls left different leftovers.
- An idle timer-A tick rewrites `ACTIVE_CODES`, the claim flags and `CMD_NONZERO` with the same values, so nothing changes.

**For sound parity,** the meaningful state is `$E0000`–`$EBCB1`. `CUR_CON`, `TMP_CODE` and `LOOP_COUNT` are scratch, and the stack below the stack pointer is dead, as for the main CPU (ticket 03's parity mask). A timer-A tick's duration countdowns make a lost or extra timer period show at once.

**When to compare is the hard part.** MAME's frame notifier, where `snd.bin` is dumped, fell inside a timer-A tick's work in **26.0%** of 7,900 attract frames and **40.7%** of 5,900 play frames. A dump at the frame boundary therefore often catches the sound program halfway through a timer-A tick. Only an instruction-exact sound clock would match it there. At the latch read, by contrast, the previous timer-A tick's work is always complete.

## 5. Timing

### Cycles per timer-A tick

| | Value |
| --- | --- |
| Timer-A period | 10,240 sound-CPU cycles = 8,777.14 main-CPU cycles = 1.4629 ms; 12.165 per frame |
| Expiry → latch read (program idle at expiry) | 336–394 sound-CPU cycles, median 376 |
| Latch read → echo write | 16 |
| Work, latch read → end of `timer_tick`, nothing playing | 720 |

The work, from latch read to the end of `timer_tick`, in sound-CPU cycles:

| Run | Timer-A ticks | Median | p90 | p99 | Max | Longer than a period | Periods lost |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| attract, 8,000 frames | 96,018 | 720 | 5,460 | 7,938 | 275,012 | 574 (0.6%) | 995 of 97,014 (1.0%) |
| coin + start, 6,000 frames | 71,421 | 5,332 | 5,830 | 9,046 | 303,384 | 611 (0.9%) | 1,182 of 72,606 (1.6%) |

**The work is dominated by YM writes:** a timer-A tick with 7 writes took about 12,000 cycles, and one with 28 about 26,000.

- **Starting a 16-track code** loads up to 16 instruments and keys every track: 274–372 YM writes and 217,668–303,384 cycles. That's 21–30 timer periods, or 1.7–2.4 frames, during which the latch isn't read. Examples are the song starts `$0014`, `$001A`, `$000B`, `$000C`, `$0011` and `$0001`, and the coin `$041F`.
- **A group-3 effect start** takes 81,000–101,000 cycles.
- Some timer-A ticks in the middle of a song took 182,000–184,000 cycles (260–266 writes). What triggers them wasn't traced.

The instruction trace of the `$0014` start (frames 1731–1736) shows 24,085 instructions:

- 348 calls to `ym_write`, each with about 5 busy polls;
- 424 iterations of the `B3` instrument copy.

So the sound clock depends on the sound program's own instruction timing and on the YM busy time, and not only on the timer.

### The RAM clear after `sound_reset`

| From the release of reset (`$84300` bit 4 written 0) to | Sound-CPU cycles | Main-CPU cycles | Frames |
| --- | ---: | ---: | ---: |
| end of the RAM clear (`TRACK_SIZE` written) | 786,604 | 674,232 | 6.31 |
| timer A loaded (`$14` = `$05`) | 787,820 | 675,274 | 6.32 |
| first latch read | 798,436 | 684,374 | 6.41 |
| first echo | 798,452 | 684,387 | 6.41 |

All 9 measured (2 power-ons, 7 resets) agree to within a cycle. `sound_reset` sets and clears bit 4 in two writes 28 sound-CPU cycles apart, so the release is the second write. Until the first echo, main reads the last echo from before the reset.

- **Boot:** the reset at frame 73 cost nothing. Main's command was `$0000`, and the reply latch already held `$0000`.
- **Attract:** the resets before the two demos each cost 3 handshake timeouts of 499 tries (frames 1727–1731 and 5469–5473).
- **Coin + start:**
  - The reset on the start screen (frame 405) cost 6 timeouts, one per frame from 406 to 411. The command was `$0001`.
  - The first latch read then started that song: a 266,346-cycle timer-A tick.
  - The round resets cost 4 and 3 timeouts.

### The echo latency as main sees it

A **new command** is one whose first `$80008` read doesn't already match: the reply latch still holds a different echo. Main polls it with about 102 main-CPU cycles a try (frame-scheduling.md, section 4). The sound program had read the command at the first latch read after main's first write in 71 of 71 cases. All figures are in main-CPU cycles:

| | Attract (49) | Coin + start (22) |
| --- | --- | --- |
| first write → sound's latch read | 610–8,746, median 5,485 | 771–8,775, median 4,332 |
| echo write → main's matching read | 21–117, median 77 | 13–117, median 56 |
| first write → matching read | 706–8,840, median 5,606, p90 8,056 | 902–8,840, median 4,430, p90 7,772 |
| tries | 1–91, median 58 | 1–91, median 46 |

The other handshakes in these runs were:

- **Stale echoes:** 5,646 and 5,394 matched on the first try, because the latch already held that command's echo.
- **Write-only:** 39 and 13 were written once with no read: the hold-expiry `$x00` writes, and a `$0000` main writes during its initialisation (frame 72).
- **Timeouts:** 6 and 14 timed out after 499 tries, about 51,000 main-CPU cycles each. All followed a `sound_reset` but one.
- **Busy timeout:** at frame 306 of the play run, the coin's `$041F` started a 217,668-cycle timer-A tick. Main's next command, `$0000`, timed out before the sound program read the latch again.

So the echo time for a write at main-CPU cycle `t` is:

- **the latch read:** the first latch read after `t`. That's at the next timer-A expiry + 336–394, or about 408 after the current timer-A tick's work ends, whichever is later. Expiries are every 10,240 sound-CPU cycles from the load write, which comes 787,820 cycles after the reset's release.
- **the echo:** the latch read + 16 sound-CPU cycles.
- **seen by main:** at main's next `$80008` read.

**MAME adds up to one slice.** Its latches set their value through `scheduler().synchronize()` (`gen_latch.cpp`). That makes main → sound exact: the write cuts the sound CPU's slice. Sound → main isn't, because main has already run the slice. In 0–1 reads per handshake (mean 0.3), main still saw the old value after the echo's write. The delay is under one 120 kHz quantum (50 main-CPU cycles; `set_maximum_quantum` in `system_base`).

## 6. The port's sound clock against MAME (2026-12-24)

Ticket 16's sound side, fed MAME's latch reads and resets, was lined up with MAME 0.289 over 8,000 frames of attract. A throwaway script logged the cycle of every `$40000` read and the sound PC at every line 240.

- **Every instruction the program runs takes as long as in MAME.** All 96,019 latch reads are the same distance from MAME's, across the power-on and three resets. No timing needed correcting beyond `src/timing.c`'s.
- **The reset exception takes 35 cycles, where Musashi has 40.** With main's cycle rounded up on the sound clock at line 240, and rounded down at a reset's release, the PC is MAME's at all 8,000 dumps. One cycle more or less, and hundreds differ.
- **A `move.w` to or from a register is at it 7 cycles after it starts,** on that clock. So a latch read begun just before line 240 belongs to the next frame.
- **It has to be exact.** The phase of the 36-cycle poll carries over from one timer-A tick to the next, so an error of a few cycles changes when later ticks start.

## 7. What the translation found (2026-12-24)

- **The end of a fade doesn't end the track.** `fm_track_tick` calls `$1C44`, the `F5` test inside `seq_opcode`, with the last YM register written still in D0 instead of an opcode. Nothing matches, so the track skips one word. `G0_CODE` and `MUSIC_FADING` are then cleared, which stops the music from ticking.
- **`release_track` tests the high word of the other track's sequence pointer** (`tst.w` on a long). A track whose sequence is below `$10000` doesn't count as playing, and its instrument isn't restored.
- **A negative detune sends table reads into RAM.** `load_operator` sign-extends DT1, and one instrument has -3 there. The high word stays in D2, so the level curve and the carrier mask are then read at `$F21xx`, the RAM's mirror.
- **D2's high word carries over between tracks.** After an `F7` that loops back it holds the passes left and the address's high bits, and `set_gate` adds all of it to the length of the next note that rolls. The C keeps it in `SndD2High`.
- **Never reached:** `$12C8`, `$139A`-`$13B8`, `$155E`, `$163C`, `$1846`, `$1B84`, `$1CE4` and `$1F2C`. The C leaves them out. It also leaves out the case of `CMD_NONZERO` at 0 in `$1F1A`: `timer_tick` sets it first, and without it the original would never get past the opcode. Nor does it have two checks of the sequence pointer that can only go one way: in the OKI fetches an ended track's is always null, and at the end of `fm_fetch` it never is.

## Open questions

- **What a real OKI status does.** With MAME's 0 the program never waits on an OKI. On hardware the wait after each start command may spin for the whole sample, or the status may not be wired as MAME assumes. Parity is against MAME, so the port returns 0.
- **Whether YM busy timing matches hardware.** The cost of a timer-A tick depends on ymfm's 64-clock busy after each data write. The real chip's busy time decides how slow song starts are on the board.
- **The interleave of the two CPUs in MAME** is bounded by its 120 kHz quantum and by the latch synchronisation. Main sees an echo up to a slice late. A port that's exact here would see some echoes a poll earlier than the reference.
- **Mid-song timer-A ticks of about 183,000 cycles** in attract weren't traced to their opcode. A trace of frames 2434 or 6165 of attract would show it.
- **`ED`, `BA` and the `$1930` comparison** set fields nothing reads, or can't be reached. A translation keeps them as they are.

## Appendix: how the MAME measurements were taken

- **Times.** In tap callbacks, `manager.machine.time:as_double()` is the executing CPU's local time. Times were logged × 7e6 (sound-CPU cycles) and converted to main-CPU cycles × 6/7.
- **Sound side (`:audiocpu`).**
  - Read tap on `$40000` (latch read) and write tap on `$60000` (echo).
  - Write tap on `$80000`–`$80003`, which tracks the YM register number, counts data writes and logs each write to `$14`.
  - Write taps on `$A0000`–`$C0003` and read taps on `$A0000`/`$C0000` count OKI writes and status reads.
  - Read tap on `$70`–`$73` (never hit).
  - Write tap on `$EBC7A`, the last claim flag `timer_tick` clears, for the end of a timer-A tick's work.
  - Write tap on `$EBBBE`, for the end of the RAM clear. The `$1F4` constant is written as a long, and the tap sees its low word. The clear itself also writes these addresses, so the taps only count after `$1F4` arrives and stop at each reset.
- **Main side.** Write taps on `$84300` (reset) and `$84308`, and a read tap on `$80008`. A handshake is a run of `$84308` writes with the same value, less than 300 sound-CPU cycles apart.
- **Timer expiries** were computed as the `$14` = `$05` write + k × 10,240. That holds because ymfm's timer is free-running.
- **RAM diff.** At each latch read, `space:read_range(0xe0000, 0xeffff, 8)` was compared with the previous read's copy.
- **Instruction trace.** MAME's debugger ran `trace <file>,audiocpu,noloop`. The `tracelog` cycle prefix that works for `maincpu` printed nothing here, so the timer-A tick was profiled by instruction count.
- **Input.** The coin and start were pulsed with `ioport.ports[":SYSTEM"].fields[...]:set_value`, as in frame-scheduling.md.

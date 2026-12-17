# 08: How the sound program is built

Type: wayfinder:research
Status: done
Assignee: research agent
Blocked by: None

## Question

How is the sound CPU's program (`out/sound.bin`) structured, so it can be translated like the main program and given a time model of its own?

- Its reset path and main loop: the timer-A poll (`$4AA`), the latch read and echo, and what runs per timer-A tick.
- The command set: how codes from `$040000` are decoded, which ranges select music, sound effects and OKI samples, and what `$200`/`$300`/`$400` (hold expiry) do.
- How it drives the YM2151 and both OKI M6295s: register writes, sample starts, and any reads of chip status (OKI status reads return 0 in MAME).
- Its RAM: layout, what changes per timer-A tick, and what's worth comparing as sound parity.
- Its timing: the cycles per timer-A tick, the RAM clear after `sound_reset` (about 6 frames), and the echo latency the main side sees (ticket 05's interface).

Name the routines and RAM in `re/symbols-sound.txt`. Findings go to `docs/research/sound-program.md`.

## Comments

**2026-12-17, resolution:** The sound program is a polling loop timed by YM2151 timer A, with no interrupts. Once per timer period it reads the latch, echoes the value straight back and runs one timer-A tick of every active sound. The timer is free-running, so a timer-A tick that runs past its period loses periods. Full findings: `docs/research/sound-program.md`. The 54 routines, 7 tables and 36 RAM and register names are in `re/symbols-sound.txt`, not yet round-tripped through Ghidra.

- **Reset and loop.** After reset the program clears all 64 KB of RAM, then starts timer A at 944: 10,240 sound-CPU cycles, or 8,777.14 main-CPU cycles, about 12.17 per frame. `main_loop` polls the timer-A flag, clears it, reads `$040000`, writes the same word to `$060000`, decodes it and runs `timer_tick`. IRQ 4 is never taken.
- **Commands.**
  - The high byte selects one of six groups, each a priority slot of 16 tracks: FM 0–7, OKI #1 voices, OKI #2 voices. The low byte is a code in the shared 68-entry table at `$9000`.
  - Main uses group 0 (music, all 16 tracks), 2 (OKI tracks only), 3 (FM 6–7 and the OKI tracks) and 4 (all 16). Groups 2–5 take priority over group 0, and group 1 is muted while group 0 plays.
  - A code already playing in its group is ignored, which is why main can re-send the music every tick.
  - Code 0 stops a group and hands its FM channels back to the group underneath. That's what main's hold expiry `$200`/`$300`/`$400` does, and it also lets the same effect be requested again. `$00FF` fades the music.
- **Chips.**
  - Every YM write waits on the busy bit, which in ymfm lasts 128 sound-CPU cycles after a data write. An instrument load is 26 writes.
  - OKI samples start with stop, phrase and start commands, each followed by a wait on the OKI status bit and a delay of about 820 cycles. MAME's status of 0 means the waits never spin, so the port's OKI status must return 0. The voice-8 wait never waits, because of a register mix-up in the code.
  - Two YM setup blocks are dead code.
- **RAM.** `$E0000`–`$EBCB1` holds six groups of 16 tracks (`$1F4` bytes each) and the globals. The stack sits below `$F0000`. While music plays, about 14 bytes change per timer-A tick, mostly duration and gate countdowns.
- **Measured in MAME** (8,000 attract frames, and 6,000 frames with coin and start):
  - **The RAM clear** takes 786,604 sound-CPU cycles (6.31 frames). The first latch read comes 798,436 cycles after reset is released, and its echo at 798,452 (684,387 main-CPU cycles, 6.41 frames). That held at all 9 resets and power-ons.
  - **Work per timer-A tick:** 720 cycles idle, a median of 5,332 with music, and up to 303,384 when a 16-track code starts. That's about 670 cycles per YM write.
  - **Long timer-A ticks:** 0.6–0.9% ran past their period, and 1.0–1.6% of timer periods were lost.
  - **Echo latency:** a new command's echo appears at the first latch read after main's write, plus 16 cycles. That read is 336–394 cycles after the next expiry, or about 408 after the current timer-A tick ends if that's later. Main saw new commands 706–8,840 main-CPU cycles after its first write.
  - **Timeouts** (499 tries) came after `sound_reset`, 3–6 each, and once when the coin's 217,668-cycle timer-A tick blocked the next command.
- **Open, for ticket 10.**
  - The sound clock has to be instruction-level, with the YM busy time, because song starts outlast 21–30 timer periods.
  - MAME's frame-boundary dump catches the sound program mid timer-A tick in 26–41% of frames.
  - MAME delivers an echo to main up to one 120 kHz slice late.
  - Neither the real OKI status nor the real YM busy time matches MAME's for certain.

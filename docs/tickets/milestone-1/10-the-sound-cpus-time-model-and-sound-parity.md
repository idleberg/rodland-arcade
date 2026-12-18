# 10: The sound CPU's time model and sound parity

Type: wayfinder:grilling
Status: done
Assignee:
Blocked by: 08 (How the sound program is built)

## Question

How does the port time the sound CPU, and what does sound parity compare?

- The sound side's clock: per instruction like the main CPU (ADR 0008's model on a 7 MHz CPU), per timer-A tick, or coarser. How it lines up with the main CPU's clock and with frames.
- Ticket 05's interface: the main-CPU cycle the echo of a latch write appears at, including after `sound_reset`.
- Whether the sound program runs in the hybrid on a second Musashi, and how it's swapped to C.
- What `snd.bin` is compared against and when: every frame, settled frames only, or at timer-A boundaries, and what goes in the sound parity mask.
- How the YM2151 (ymfm) and the OKI model are clocked from it.

## Comments

**2026-12-18, resolution:** the sound CPU gets its own instruction-level cycle model, run lazily behind main. In parity it's fed from the trace, like main's IRQ 2. ADR 0011 records the model, the sync and when sound RAM is compared. It supersedes ADR 0008's echo cycle reported in advance, and ADR 0009's echo stub. The terms (timer-A tick, echo, and the sound sides of settled frame, sync and model miss) are in `GLOSSARY.md`.

- **The sound clock.** It counts sound-CPU cycles at 7 MHz.
  - Translated sound code charges per basic block, from the same generator (`tools/charges.c` over `sound.bin` with `re/symbols-sound.txt`) and the same MAME 0.289 table. Musashi gets the same four corrections.
  - The sound charge only moves the clock and fires timer-A expiries. It has no line 240 and no interrupts.
  - ymfm's timer A and busy flag are deadlines on this clock, not counted down in `generate()`. `sound-chip-cores.md` has a note on it.
  - A coarser clock can't work: a song start loses 21–30 timer periods, depending on 274–372 writes and their busy waits.
- **The two clocks.** Each counts from power-on, and they meet through the exact ratio 7/6.
  - The sound side runs behind main and never ahead. It's caught up at each `$84308` write, `$80008` read and `$84300` write, and at every line 240, to the first sound-CPU instruction boundary at or after main's cycle.
  - Main → sound is exact, as in MAME. Sound → main is exact too, where MAME is up to one 120 kHz slice late.
- **Ticket 05's interface is the bus.** A `$80008` read catches the sound side up and returns the reply latch. A translated `sound_update` polls in C as the original does, at about 102 cycles a try and at most 499 tries.
  - While bit 4 of `$84300` is set, the sound CPU and the chips are held in reset. On release the program starts again from its reset vector, and its clock keeps counting.
  - The 6.41 frames to the first echo come from running the RAM clear, with no special case.
- **The hybrid.** The sound program runs from its reset vector on a second Musashi context (`m68k_get_context`/`m68k_set_context`, with the memory callbacks dispatching on which CPU is running).
  - It has its own flat 1 MB `snd_mem`: ROM at 0, RAM at `$E0000` mirrored at `$F0000`, the latches at `$40000`/`$60000`, the YM2151 at `$80000` and the OKIs at `$A0000`/`$C0000`. OKI status reads return 0.
  - Translated sound routines are swapped in by address from their own table, with the same `rts` trap.
  - No sound interrupt is raised: the program runs at mask 7.
  - The echo stub goes from dev play.
- **Sync, in parity only.** The trace feeds both sides of the handshake.
  - Main takes its `$80008` reads from it, as it does today.
  - The sound side takes its latch reads from it: the reference's reads from this line 240 on, in order, falling back to the live latch.
  - The sound side takes its resets from it, at the reference's cycle, not when the port's main writes `$84300`.
  - A **handshake miss** is reported where the port's own value would have differed: a sound latch read where main's last write isn't the reference's value, a main `$80008` read where the sound side's reply isn't the reference's, or a reset write in a different frame. The exception is a new echo the port shows one read before MAME, which is MAME's slice lag.
- **When sound RAM is compared.** `snd.bin` is compared on settled sound frames, where the reference's sound PC at the dump is in the timer poll, `$4AA`–`$4B4`. That's 59–74% of frames in ticket 08's runs.
  - Whether main's frame is settled doesn't matter.
  - A frame where only one of the two sound CPUs is in the poll is a **sound model miss**, reported and not compared.
- **The sound parity mask** is ticket 03's rule: 512 bytes below the lower of the two sound stack pointers, `$EFE00`–`$EFFFF` in a settled sound frame.
  - The scratch words `CUR_CON`, `TMP_CODE` and `LOOP_COUNT` are compared, because translations keep their RAM writes (ADR 0003).
  - Chip state isn't compared. The chips are checked by ear.
- **The runner.** `parity` stops at the first difference on either side, naming the side and the symbol from `re/symbols.txt` or `re/symbols-sound.txt`.
- **The bar.** Misses are reported and never fail parity. Milestone 1 holds each kind to at most 1 in 10,000 in every master run: sound model misses per settled sound frame, and handshake misses per handshake.
- **The chips.**
  - Before each YM or OKI write, that chip is rendered up to the write's sound cycle, at its native rate (54,687.5 Hz for the YM, 30,303 Hz for each OKI), into that frame's buffers. The frontend takes them at line 240.
  - Parity renders no audio.
  - Mixing, resampling, the audio device and keeping audio in step with video are ticket 11's, now a bullet there.
- **Hardware against MAME.** The OKI status stays 0 and the YM busy time stays ymfm's 128 cycles, because parity is against MAME. What the real chips do is left open.
- **Capture adds to `trace.txt`,** per frame: the sound PC at the dump, the sound side's latch reads in order, and each change of `$84300` bit 4 with its sound-CPU cycle from line 240. The line format is the feature ticket's call.
- **For ticket 12,** three pieces to place and size:
  1. **The sound side on Musashi, with sound parity.** The second context and `snd_mem`, the sound charge and clock, catch-up, ymfm's timer and busy deadlines (the program can't get past its first poll without them), the OKI status at 0, `capture`'s additions, and `parity`'s sound sync, settled-sound compare, mask and miss reports. It doesn't depend on main's translation progress.
  2. **Audio.** ymfm and the OKI model rendering into per-frame buffers. Needs piece 1.
  3. **Translating the sound program,** its 54 routines, with the charge generator over `sound.bin`. Needs piece 1.

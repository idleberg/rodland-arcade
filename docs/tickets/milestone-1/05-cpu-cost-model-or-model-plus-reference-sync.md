# 05: CPU cost model or model plus reference sync

Type: wayfinder:grilling
Status: done
Assignee:
Blocked by: 01 (How the main program schedules its frame), 03 (Hybrid dev build)

## Question

How does the port reproduce the original's slowdown?

- **A cycle cost model:** each translated routine charges the original's 68000 cycles (counts generated per basic block from the disassembly), and a frame's logic stops where the original's would. Live play slows down like the original, and switching the model off is the next milestone's fix.
- **The model plus reference sync:** the same model in live play, and in parity replays the port also waits where the reference says the original was busy (the Amiga port's ADR 0009), closing whatever the model gets wrong.

Where the model's seam sits, so the later fix is one flag. How accurate it has to be for live play to feel right.

From ticket 01: an overrun is per tick, not per frame. A tick that doesn't finish within its frame's 106,778 cycles takes two frames, and IRQ 2 runs mid-tick: it reads inputs, and uploads whatever scroll and palette state the tick has written so far. So the model has to place IRQ 2 within the tick, not just total the cycles. `sound_update`'s handshake costs nothing or up to about half a frame, depending on the sound CPU (the timeouts follow `sound_reset`).

From ticket 03: the hybrid dev build needs this model from its first translated routine. With no charge, `clear_sprites` in C (about 27,000 cycles) moves the hybrid a frame off the original by frame 73. Hand-counted charges per routine fix that. An IRQ due while C runs waits for the C's next call into 68000 code, so the model also decides where inside C it can land.

## Comments

**2026-12-17, resolution:** the model plus sync. One clock, timed by MAME-matched charges per basic block in C and by a corrected Musashi in the hybrid. `charge()` delivers IRQ 2 at line 240 inside C. In parity, the trace decides where each frame ends. ADR 0008 records the model and the sync, and ADR 0009 the hybrid dev build, superseding ADR 0005's "only in tests". The measurement is `docs/research/cpu-timing.md`, and the terms (charge, sync, model miss) are in `GLOSSARY.md`.

- **Measured (8,000 attract frames, MAME 0.289 against the prototype's untrapped Musashi).**
  - The prototype's sound stub parts the two machines at frame 1727, where MAME's handshake times out.
  - With MAME's `$80008` reads replayed, Musashi runs about 2,400 ppm slow and parts at frame 5687.
  - Four instruction timings (`adda.w #imm,An`, `adda.l Dn,An`, `andi.l #imm,Dn`, and `bclr`/`bset`/`bchg` with a bit number below 16) and interrupt entry (44 plus 6–15 in MAME) explain all of it. With them corrected, and entry at 44 + 9, all 7,935 frames agree on every overrun.
  - The margins are thin: under 50 cycles to spare in 1 of 7,442 ticks.
  - A like-for-like run needs power-on at line 240, DIPs at `$BFFF`, and IRQ 1 and IRQ 3 taken every frame.
- **One clock and one table.**
  - Musashi times untranslated code, with the four corrections applied to its cycle table at startup (no patch to the pin) and entry at 44 + 9.
  - Translated code calls `charge(block_addr, cycles)` per basic block. A C tool generates the counts from the disassembly with the same MAME-matched table, and data-dependent costs (shift counts, `MULU` bits) are charged at run time.
  - A test per correction checks that the generator and the corrected Musashi agree.
  - The E-clock phase and MAME's late interrupt recognition aren't modelled.
- **The seam.**
  - When a charge crosses line 240, `charge()` calls the frontend and runs IRQ 2 there, at a block boundary. That replaces ticket 03's "at the C's next call into 68000 code".
  - The next milestone's no-slowdown flag is read only in `charge()` and the C `wait_vblank`.
  - Release ships with the model on.
- **Sound handshake.** The sound side reports the main-CPU cycle the echo appears at, and `sound_update` charges its polls (about 102 cycles each, at most 499) up to then. The sound-program ticket answers from its timer-A phase and reset state. Until then, the hybrid's stub answers, and sync covers it in parity.
- **Sync, in parity only.** Ticket 04's `trace.txt` decides where each frame ends.
  - In a settled frame, line 240 comes at `wait_vblank`.
  - In an overrun frame, IRQ 2 is taken at the trace's PC and USP: in C, at the charge point of the block holding that PC. The first match counts once the clock is within W = 256 cycles of line 240.
  - With no match by line 240 + W, IRQ 2 is taken there and counted as a model miss.
  - The clock is re-anchored after every frame. A loop landing on the wrong iteration would get a disambiguator in the trace then.
- **Accuracy.** Parity reports model misses but fails on memory only. Milestone 1's bar is at most 1 tick length wrong in 10,000, with the model alone, in every master run.
- **Unsettled frames** stay out of parity (ADR 0007). Where IRQ 2 lands shows in the next settled frame, through `RNG`, the inputs and the screenshots.
- **`palette_blink_step`'s A2 clobber.** Code on Musashi gets it for free. `charge()` logs IRQ 2 delivered inside C while a blink job runs, and A2 is made visible at that routine's charge points only once a master run hits it.
- **Scope.** All of this goes into the first feature ticket, alongside ticket 04's pipeline: `charge()`, Musashi's corrections and their tests, the block-charge generator, and sync with model-miss reporting in `parity`.

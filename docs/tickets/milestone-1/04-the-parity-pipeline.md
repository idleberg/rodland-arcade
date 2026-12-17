# 04: The parity pipeline

Type: wayfinder:grilling
Status: done
Assignee:
Blocked by: 01 (How the main program schedules its frame)

## Question

What does a master run consist of, and how does the parity runner replay it?

- The input log: replay MAME's `.inp` directly, or convert it into the port's own log, as the Amiga port did.
- What a frame is on this board, and how the port, the capture and the input log count them.
- The reference layout: which RAM ranges capture dumps and when, screenshots at selected frames for the pixel-exact check, sound-CPU RAM for sound parity, and any trace the CPU-time model will need.
- Which of the Amiga port's parity pieces (masks, tiers, the oracle as a reference) carry over, and which don't apply to this board.

From ticket 01: a frame is one IRQ 2, about 56.19 Hz. A tick is one pass of a scene loop, and in slow passages it spans two frames. Still open: whether `tools/capture.lua`'s per-frame dump falls before or after IRQ 2's handler in the same frame, and so which of the port's states it lines up with.

## Comments

**2026-12-17, resolution:** The port replays its own input log, converted from MAME's `.inp` by `capture`. It's compared with the reference at line 240 of each settled frame, before IRQ 2. ADR 0007 records the shape, and `GLOSSARY.md` the terms.

- **When the dump is taken (measured, MAME 0.289, 3,000 attract frames).** The frame notifier fires at line 240, hpos 0, every frame. IRQ 2 enters 67–153 cycles later. So dump n is the state after frame n−1's IRQ 2 and tick, before frame n's IRQ 2. `.inp` samples the inputs at the same instant, once per frame. Frames 1–64 have no IRQ 2 (the power-on test runs masked), and the first one lands mid-frame in frame 65.
- **Input log.** `capture`'s Lua writes it as it replays the `.inp`. The header holds the MAME version, the run and the 16-bit `DSW` word (`$80006`). Each frame line holds `SYSTEM`, `P1` and `P2` (`$80000`, `$80002`, `$80004`), raw and active-low, as read at the dump. Line n is what frame n's IRQ 2 reads. A read tap on `$80000–$80005` checks that every read in frame n returns line n's words, or capture fails. `SHOT <frame>` lines, added by hand, pick the screenshot frames. The logs are committed under `tests/fixtures/<run>.log`, and the `.inp` stays in `work/`.
- **Frame.** One pass of line 240, counted from 1 at power-on, the same in the log, the dumps and the port. Ticks are game state, never an index.
- **Reference layout**, under `work/ref/<run>/`:
  - `ram.bin`: the main CPU's palette, sprite, scroll and work RAM as `capture.lua` already lays it out, frame n at offset (n−1)·0x1E800, every frame. No tiers.
  - `snd.bin`: the sound CPU's work RAM, every frame. What sound parity compares, and when, is the sound-program ticket's call.
  - `trace.txt`: per frame, the PC and USP where IRQ 2 interrupted the main program, and the cycle and caller of the `wait_vblank` entry (or none, when the tick overran). It gives parity its settled flag and ticket 05 its calibration data.
  - `shot_<n>.png` at the log's `SHOT` frames. MAME's screen at dump n is what the port's frontend presents at its line-240 call in frame n, so the two are compared pixel for pixel there. Video registers aren't dumped: IRQ 2 writes them from shadows in work RAM, so the screenshots cover them.
- **Parity runner.** `parity <log> <refdir>`, in `tools/`, never shipped. It runs the hybrid dev build from reset on the log's input and serves each frame's words from its line-240 call to the next. It compares at that call, before the hybrid takes IRQ 2, on settled frames only (the main program in `wait_vblank`). It stops at the first difference and names the ranges from `re/symbols.txt`. There's no `--from`: dumps hold no CPU registers. Parity is skipped without the romset.
- **From the Amiga port.**
  - Kept: the vocabulary, settled frames, and the parity mask below each stack pointer (ticket 03).
  - Dropped: tiers (that dump was 512 KB a frame), the separate oracle (the hybrid with nothing trapped is the oracle), boot residue (both start from the same reset), and the text-scratch and `TaskHud` masks (Amiga code specifics).
  - Deferred: taking the reference's residue (ADR 0015 there), until a master run shows the game reading dead stack.
  - Ticket 05's: sync points (ADR 0009 there), and whether unsettled frames get compared once cycles line up exactly.
- **Building it** (the `capture` extensions and the `parity` runner) is the first feature ticket's scope, in the map's slicing. The runner needs ticket 05's cycle charges to get past the first translated routine.

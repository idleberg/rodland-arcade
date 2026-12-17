# 01: How the main program schedules its frame

Type: wayfinder:research
Status: done
Assignee: research agent
Blocked by: None

## Question

How does the main program divide its work over a frame, and what happens on the board when it runs out of time?

- Which interrupt levels does the main 68000 take, from what source, and what does each handler do?
- Is there a main loop outside the interrupts? Where does it wait for the next frame, and on what?
- When the game is busy, how does slowdown show: a frame where game logic doesn't run, a frame the handler skips, or something else? Which RAM holds the evidence (a frame counter, a busy flag)?
- How does the main CPU talk to the sound CPU (the latch, its address, who writes and reads it, and when)?
- What is a frame on this board: the vblank rate and how many CPU cycles one frame gives the main 68000.

Name every routine found in `re/symbols.txt`.

## Comments

**2026-12-17, resolution:** All game logic runs outside interrupts, in one loop per scene. The only interrupt that does work is IRQ 2, once a frame. When a tick runs out of time, it takes two frames. Full findings: `docs/research/frame-scheduling.md`. The 30 routines and 14 RAM names are in `re/symbols.txt`, not yet round-tripped through Ghidra.

- **Interrupts.** MAME raises IRQ 1, 2 and 3 every frame. IRQ 1 and IRQ 3 do nothing. IRQ 2 (`irq2_handler`, at the start of vblank) sets `VBLANK_FLAG` and calls `vblank`, which:
  - uploads the scroll shadows;
  - runs five palette jobs;
  - handles coins and credits;
  - reads the inputs;
  - steps `RNG`;
  - ticks the play-time counters.

  That costs about 3,640 cycles a frame with no palette job running.
- **Loops.** After the power-on test, the game runs in user mode with interrupts unmasked. There's no single main loop. Each scene has its own (`attract_loop`, `round_loop`, ...), and all 50 call sites tick the same way: `wait_vblank`, then `sound_update`, then one tick of logic. `wait_vblank` clears `VBLANK_FLAG` and polls it. With the service switch on, it spins forever.
- **Slowdown.** A tick that runs past vblank is interrupted mid-tick by IRQ 2, which still uploads scroll, palette and inputs. Then `wait_vblank` clears that frame's flag, so the tick takes two frames and never catches up. There's no busy flag: the tick counters (`ROUND_TICKS`, `ATTRACT_TICKS`) fall behind the frames.
  - **Measured:** in the second attract demo, 433 of 867 ticks overran. In round 1 with an idle player, 3 of 1,856 overran (about 72,000 of 106,778 cycles used).
  - **Mid-tick side effects:** a press in a skipped frame is lost; half-written scroll shadows or sprite list can be shown; `palette_blink_step` clobbers A2, which only shows in slow frames.
- **Sound latch.** Main writes `$84308` (which also raises the sound CPU's IRQ 4, ignored there). The sound CPU polls YM2151 timer A, echoes the command back, and main reads the echo at `$80008`. `sound_update` re-sends the music command every tick and polls for the echo up to 500 times. That's usually free, but after `sound_reset` it times out at about half a frame each.
- **Frame.** 6 MHz, 406 × 263 = 106,778 main-CPU cycles, about 56.19 Hz.
- **Open:** whether `tools/capture.lua`'s dump comes before or after IRQ 2 in the same frame (ticket 04). MAME's cycle counts are approximate: good for telling which ticks overran, not for exact counts.

# 03: Hybrid dev build

Type: wayfinder:prototype
Status: done
Assignee: prototype agent
Blocked by: 01 (How the main program schedules its frame)

## Question

Can a dev build run untranslated routines on Musashi and translated ones in C, over the one flat memory, so the whole game runs from the start and each routine is swapped to C and checked in context? Or should the port stop at the first untranslated call, with the oracle as a separate tool, as the Amiga port did?

A throwaway prototype answers it: the original's callers of `clear_sprites` on Musashi, `clear_sprites` itself trapped to its C translation, and an interrupt delivered on Musashi's side. What it costs (calls in both directions, interrupts, stack contents that need a parity mask), and whether it widens ADR 0005 or needs a new ADR.

From ticket 01: the game is a plain program, with per-scene loops that call `wait_vblank`, so the port has to hand control back to the frontend there. IRQ 2 can land anywhere in a tick that overruns. The prototype should show how the hybrid yields at `wait_vblank`, and how IRQ 2 is delivered when the 68000 side holds the stack.

## Comments

**2026-12-17, resolution:** build the hybrid. The original boots from reset on Musashi over the port's own `mem`, C translations are swapped in by address, and each one can be checked in context against an untrapped Musashi running in lockstep. The catch is time: C runs in no time, so the hybrid needs per-routine cycle charges from the first routine it translates, which is ticket 05's model. The prototype is `tests/proto_hybrid.c` (target `proto_hybrid`). It belongs on the throwaway branch `prototype/hybrid-dev-build`, not on main. It traps `clear_sprites`, `wait_vblank` and `irq2_handler` to C. Over 6,000 frames of boot and attract, the memory matches the reference in every frame where both machines wait in `wait_vblank`, the live stack included. Outside the dead stack, only 17 frames differ, all of them frames where IRQ 2 lands mid-tick.

- **Calls in both directions.** The hybrid steps Musashi one instruction at a time from its own loop, so C never runs inside `m68k_execute` and nesting is free.
  - 68000 → C: the loop checks the PC against the translated addresses, runs the C, then pops the return address (rts) or SR and PC (rte).
  - C → 68000: push a sentinel return address, set the PC, and step until it comes back. `irq2_handler` in C calls the untranslated `vblank` this way.
  - Speed: about 1,900 frames a second without the reference (`proto_hybrid 6000 alone`), 34 times real time.
- **Interrupts.** The hybrid takes IRQ 2 itself instead of using Musashi's IRQ line: SR and PC go onto the supervisor stack, and the PC comes from the vector at `$68`. So a handler in C is entered like any other trapped address, before any of the original's instructions run. The reference takes IRQ 2 through Musashi's own IRQ line instead and gives the same results, which checks the hand-written entry. Like MAME's `HOLD_LINE`, IRQ 2 stays pending until the mask drops below 2, which covers the power-on test running masked. The game runs in user mode, so interrupt frames go on the supervisor stack, and the game's own call frames on the user stack are never touched.
- **Yielding at `wait_vblank`.** The game drives, and the frontend is a call made at line 240: present, poll input, pace. The C `wait_vblank` clears the flag, skips the spin to line 240 (the cycles the spin would burn), calls the frontend, and then has IRQ 2 taken with the PC set to the sentinel, so the handler's `rte` comes back to the C. When a tick overruns, the step loop reaches line 240 mid-tick in 68000 code, calls the frontend there, and IRQ 2 lands before the next instruction. An IRQ due while C is running is taken at the C's next call into 68000 code if the mask allows, or else after the C returns. Placing it inside C is up to ticket 05's model.
- **Time is the real cost.** With no charge, `clear_sprites` in C (about 27,000 cycles, a quarter of a frame) moves the hybrid a frame off the original from frame 73 on: a tick that overran there no longer does. Charging each trapped routine the original's cycles, counted by hand from the disassembly (the counts are in the code), removes that. A small offset remains. After IRQ 2 the C `wait_vblank` returns at once, while the original finishes its spin loop, and the original takes IRQ 2 only at its next instruction boundary. So in the 17 frames where IRQ 2 lands mid-tick, the two machines are a few instructions apart: different PCs, different user-stack depths. Each of those frames matches again on the next one. In frame 68, for example, the reference is still in `clear_sprites` and the hybrid is already past it. Mid-tick frames will only match once cycles line up exactly (ticket 05), or if parity compares at tick boundaries.
- **Parity mask: memory below each stack pointer.** C routines don't push or pop, so the dead stack below SP differs. `clear_sprites`'s `movem` leaves 16 bytes there, and IRQ frames leave the sentinel where the original has the interrupted PC. `compare` masks 512 bytes below the lower SP of the two machines, for each stack, and that was enough: nothing below it differed. The mask follows SP; fixed ranges won't do.
- **Board stubs the hybrid needs** before it can boot, which the oracle-only approach didn't:
  - input ports idle at `$FF`;
  - ROM writes dropped;
  - the sound echo at `$80008` returning the last command written to `$84308`. Without that, `sound_update` would time out every tick at about half a frame.
- **ADR.** This widens ADR 0005, which says Musashi is used only in tests. With the hybrid it's in the dev build too, and still never in release (ADR 0006). That's worth a new ADR that supersedes that line of 0005, written once ticket 05 decides how cycles are charged.

# 03: Hybrid dev build

Type: wayfinder:prototype
Status: open
Assignee:
Blocked by: 01 (How the main program schedules its frame)

## Question

Can a dev build run untranslated routines on Musashi and translated ones in C, over the one flat memory, so the whole game runs from the start and each routine is swapped to C and checked in context? Or should the port stop at the first untranslated call, with the oracle as a separate tool, as the Amiga port did?

A throwaway prototype answers it: the original's callers of `clear_sprites` on Musashi, `clear_sprites` itself trapped to its C translation, and an interrupt delivered on Musashi's side. What it costs (calls in both directions, interrupts, stack contents that need a parity mask), and whether it widens ADR 0005 or needs a new ADR.

From ticket 01: the game is a plain program, with per-scene loops that call `wait_vblank`, so the port has to hand control back to the frontend there. IRQ 2 can land anywhere in a tick that overruns. The prototype should show how the hybrid yields at `wait_vblank`, and how IRQ 2 is delivered when the 68000 side holds the stack.

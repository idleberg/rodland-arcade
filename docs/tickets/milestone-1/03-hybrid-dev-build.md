# 03: Hybrid dev build

Type: wayfinder:prototype
Status: open
Assignee:
Blocked by: 01 (How the main program schedules its frame)

## Question

Can a dev build run untranslated routines on Musashi and translated ones in C, over the one flat memory, so the whole game runs from the start and each routine is swapped to C and checked in context? Or should the port stop at the first untranslated call, with the oracle as a separate tool, as the Amiga port did?

A throwaway prototype answers it: the original's callers of `clear_sprites` on Musashi, `clear_sprites` itself trapped to its C translation, and an interrupt delivered on Musashi's side. What it costs (calls in both directions, interrupts, stack contents that need a parity mask), and whether it widens ADR 0005 or needs a new ADR.

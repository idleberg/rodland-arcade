# 05: CPU cost model or model plus reference sync

Type: wayfinder:grilling
Status: open
Assignee:
Blocked by: 01 (How the main program schedules its frame), 03 (Hybrid dev build)

## Question

How does the port reproduce the original's slowdown?

- **A cycle cost model:** each translated routine charges the original's 68000 cycles (counts generated per basic block from the disassembly), and a frame's logic stops where the original's would. Live play slows down like the original, and switching the model off is the next milestone's fix.
- **The model plus reference sync:** the same model in live play, and in parity replays the port also waits where the reference says the original was busy (the Amiga port's ADR 0009), closing whatever the model gets wrong.

Where the model's seam sits, so the later fix is one flag. How accurate it has to be for live play to feel right.

From ticket 01: an overrun is per tick, not per frame. A tick that doesn't finish within its frame's 106,778 cycles takes two frames, and IRQ 2 runs mid-tick: it reads inputs, and uploads whatever scroll and palette state the tick has written so far. So the model has to place IRQ 2 within the tick, not just total the cycles. `sound_update`'s handshake costs nothing or up to about half a frame, depending on the sound CPU (the timeouts follow `sound_reset`).

From ticket 03: the hybrid dev build needs this model from its first translated routine. With no charge, `clear_sprites` in C (about 27,000 cycles) moves the hybrid a frame off the original by frame 73. Hand-counted charges per routine fix that. An IRQ due while C runs waits for the C's next call into 68000 code, so the model also decides where inside C it can land.

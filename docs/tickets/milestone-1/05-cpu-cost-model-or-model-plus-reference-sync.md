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

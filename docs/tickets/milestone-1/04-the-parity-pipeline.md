# 04: The parity pipeline

Type: wayfinder:grilling
Status: open
Assignee:
Blocked by: 01 (How the main program schedules its frame)

## Question

What does a master run consist of, and how does the parity runner replay it?

- The input log: replay MAME's `.inp` directly, or convert it into the port's own log, as the Amiga port did.
- What a frame is on this board, and how the port, the capture and the input log count them.
- The reference layout: which RAM ranges capture dumps and when, screenshots at selected frames for the pixel-exact check, sound-CPU RAM for sound parity, and any trace the CPU-time model will need.
- Which of the Amiga port's parity pieces (masks, tiers, the oracle as a reference) carry over, and which don't apply to this board.

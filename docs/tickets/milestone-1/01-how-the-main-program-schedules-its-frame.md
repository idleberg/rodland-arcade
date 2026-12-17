# 01: How the main program schedules its frame

Type: wayfinder:research
Status: open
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

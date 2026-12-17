# 10: The sound CPU's time model and sound parity

Type: wayfinder:grilling
Status: open
Assignee:
Blocked by: 08 (How the sound program is built)

## Question

How does the port time the sound CPU, and what does sound parity compare?

- The sound side's clock: per instruction like the main CPU (ADR 0008's model on a 7 MHz CPU), per timer-A tick, or coarser. How it lines up with the main CPU's clock and with frames.
- Ticket 05's interface: the main-CPU cycle the echo of a latch write appears at, including after `sound_reset`.
- Whether the sound program runs in the hybrid on a second Musashi, and how it's swapped to C.
- What `snd.bin` is compared against and when: every frame, settled frames only, or at timer-A boundaries, and what goes in the sound parity mask.
- How the YM2151 (ymfm) and the OKI model are clocked from it.

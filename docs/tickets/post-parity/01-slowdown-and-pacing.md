# 01: Slowdown and pacing seen while recording episode1

Status: needs-triage

Noted while recording `episode1` ([milestone 1 build, ticket 05](../milestone-1-build/05-record-episode1.md)) in MAME 0.289. Not for milestone 1: parity has to reproduce the original's slowdown (ADRs 0001 and 0008). Revisit once parity holds.

**What was seen**

- At the start of a round (round 2, for one), the enemies fall in much slower than usual.
- With all enemies on screen, the fighting (catching enemies and throwing them around) is noticeably slower.
- Movement speeds don't feel consistent overall.
- The scroll transition between rounds (round 1 into round 2) is slow.

**What it likely is**

MAME runs the board at its real speed, so this is the original game, not the port. The first three fit slowdown: a tick that overruns its frame takes two, so the logic runs at half speed while the load lasts, while what IRQ 2 moves every frame (scroll registers, palette fades) keeps full speed ([frame-scheduling.md](../../research/frame-scheduling.md), section 3). That mix reads as uneven speed.

The round transition may be slowdown too, or just the pace the original scrolls at. Counting frames per tick across one in `episode1`'s reference tells which.

**Where a fix goes**

Removing the slowdown is planned for the next milestone: one flag over milestone 1's CPU-time model, read only in `charge()` and the C `wait_vblank` ([ADR 0008](../../adr/0008-cpu-time-is-a-mame-matched-cycle-model-synced-to-the-trace-in-parity.md), [milestone 1 map](../milestone-1/map.md)). If the transition turns out to be the original's own pace, speeding it up changes the game rather than its performance, and needs its own flag.

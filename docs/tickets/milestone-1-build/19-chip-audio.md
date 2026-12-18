# 19: Chip audio

Status: needs-triage

**What to build:** Milestone 1's ticket 10, piece 2: the chips make sound. Before each YM2151 or OKI write, that chip is rendered up to the write's sound cycle into the frame's buffers, at its native rate: 54,687.5 Hz stereo for the YM2151 through ymfm, and 30,303 Hz mono for each OKI through our own small model (ticket 02). The shell takes the buffers at line 240. Parity renders no audio. Code ported from MAME gets its BSD-3 header (`AGENTS.md`).

**Blocked by:** 16 (Sound side on Musashi).

- [ ] Each chip renders into the frame's buffers up to each write, at its native rate.
- [ ] Parity renders nothing and runs no slower.
- [ ] `mise run test` passes.

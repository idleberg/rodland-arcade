# 12: Display model

Status: needs-triage

**What to build:** The port draws each frame from its own memory, pixel-exact against MAME's screenshots. What it draws is in milestone 1's ticket 07 and section 7 of `docs/research/video-features.md`:

- layers 1 and 2 at 16×16 and layer 3 at 8×8, with MAME's page layouts and wrapping scroll;
- the one priority order, and the enables from `$84000`;
- sprites through OBJ RAM, with colour and X flip, and the two-frame buffer;
- the 1,024-entry palette;
- the EXTRA bonus's trails, following MAME's code.

Frame n is drawn from tile and palette RAM at frame n, the register shadows at n − 1 and the sprites at n − 2 (ticket 07). `$84000`, `$84100` and `$84300` aren't in the reference, so the model takes them from the port's own writes.

- `SHOT <n>` lines go into the committed logs at frames picked per feature: each page layout, a demo, an EXTRA bonus with its trails, and a text screen. Those runs are captured again.
- `parity` draws at each `SHOT` frame and compares with `shot_<n>.png`.
- Screen flip is deliberately left out. It only serves a monitor mounted upside down, and it's the finished frame rotated by 180°, so it's a small addition if ever wanted. The program's side (`main` `$23BC`, `sound_reset`) stays, with its differential test.
- ADR 0004 holds: only what the game uses.

**Blocked by:** 05 (Record episode1).

- [ ] Every `SHOT` frame matches MAME's screenshot pixel for pixel.
- [ ] Each item in the list above is exercised by at least one `SHOT` frame.
- [ ] `mise run test` passes.

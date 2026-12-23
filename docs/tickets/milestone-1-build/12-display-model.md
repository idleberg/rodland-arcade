# 12: Display model

Status: done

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

- [x] Every `SHOT` frame matches MAME's screenshot pixel for pixel.
- [x] Each item in the list above is exercised by at least one `SHOT` frame.
- [x] `mise run test` passes.

## Comments

**2026-12-23, implementation:** the display is `src/video.c`, one call per line 240. `parity` makes that call and compares the picture at each `SHOT`; one that differs is saved as `port_<n>.png` next to MAME's.

| Run | `SHOT` | Shows |
| --- | --- | --- |
| `attract` | 45 | the power-on test: only layer 1, everything else off in `$84000` |
| | 74 | boot, all layers at 16×16, layout 0 |
| | 600 | the story: a text screen |
| | 1740, 2200, 6200 | both demos: layer 3 at layout 2 |
| | 3000 | the high scores scrolling: layer 3 at layout 3, wrapping |
| `episode1` | 12221, 12250, 12263 | the EXTRA bonus: its trails, and the frame after they end |
| | 20000 | a round: layers 1 and 2 at layout 3 |
| `episode2` | 2500 | a round: layer 1 at layout 2, layer 2 at layout 1 |
| | 13060 | the EXTRA bonus's trails again |
| | 36250 | scene 15: Y flip |
| | 48250 | a round from index 23: layers 1 and 2 at layout 1 |
| | 79500 | a text screen near the ending |

- **Y flip is in the model**, though ticket 07 said the game never sets it. `episode2`'s scene 15 does. The research doc is corrected.
- **Checked beyond the committed `SHOT`s**, with throwaway captures: about 1,430 screenshots over all five runs match. The two that didn't are `attract`'s frames 1 and 3, in the power-on test. MAME's tile RAM powers on as `$FF` and the port's as 0, and in frame 3 the test clears the scroll registers at line 198, a mid-frame change that ADR 0004 leaves out.
- **The bookkeeping text screen** (`$84000` = `$0004`) has no `SHOT`: no run reaches it. The text screens here are the story, the high scores and the ending.
- **Layouts the runs can't tell apart.** With each feature broken in turn, some `SHOT` catches all but three layouts: 16×16 at 0 and 2, and 8×8 at 2. The game never scrolls those across a page. 8×8 at 0 is only set in frame 73, which is black. All eight layouts match MAME in a throwaway sweep that poked the flags, the scroll and patterned tiles into both, and there each broken layout shows.
- `ram.bin`, `snd.bin` and `trace.txt` came out identical in the three runs captured again.
- `mise run test` compares only `attract`'s `SHOT`s. The other runs' need `mise run parity`.
- Not run here: CI on Linux and Windows.

# 07: Which video features the game uses

Type: wayfinder:research
Status: done
Assignee: research agent
Blocked by: None

## Question

Which parts of the Mega System 1-A video hardware does Rod-Land actually use, so the port's display model (ADR 0004) covers exactly those?

- The three tile layers: which modes and tile sizes (8×8 or 16×16) the game sets, through which registers (`$84000`–`$8420C` and the flags shadows `$F0012`/`$F0014`/`$F0016`), and whether they change between scenes.
- The priority PROM: which priority orders the game selects, and how MAME applies the PROM for this set.
- Sprites: the format of the sprite table at `$F8000` and of OBJ RAM, flipping, colour banks, and MAME's two-frame sprite buffering.
- Palette: the format of `$88000`–`$887FF` and how colours are built.
- Screen flip, and anything the game sets once and never changes.

Name the routines that write each register in `re/symbols.txt`. Findings go to `docs/research/video-features.md`.

## Comments

**2026-12-17, resolution:** Rod-Land uses a small, fixed part of the MS1-A video. There's one priority order, layers 1 and 2 are always 16×16 and layer 3 always 8×8, sprites use X and Y flip and colour only, and there's one special effect: the sprite trails of the EXTRA bonus. Full findings: `docs/research/video-features.md`. The 18 routines and 13 data names are in `re/symbols.txt`, not yet round-tripped through Ghidra.

- **Layers.** Only the page layout changes:
  - layers 1/2 `3`, layer 3 `$13` in attract, at game start and through episode 1;
  - `2`/`2`/`$12` in the attract demo;
  - `2`/`1` in episode 2, and `1`/`1` from its round index 23.

  `vblank` uploads the shadows `$F0012`/`$F0014`/`$F0016` every frame. The logic never writes the registers mid-frame, so there are no raster effects. `$78E` and its helpers (`set_active_layers`, `set_layer_flags`, ...) set every register but are dead code, so `$F000E` isn't a live shadow.
- **Priority.** `$84000` is `$000F` from boot on: everything enabled, priority code 0. MAME turns the PROM's code 0 into layer 1, layer 2, sprites, layer 3, bottom to top. Sprite splitting is never on, so the sprites' priority bit does nothing. All 16 PROM codes are simple stacks.
- **Sprites.**
  - **OBJ RAM** is built once at boot by `obj_ram_build` from `OBJ_LAYOUT` and never written again. Sprite-table entries 0–`$63` are fixed 1×1, 2×2 or 4×4 meta-sprites, and `$64`–`$7F` can't be drawn.
  - **Attributes:** the game sets colour (all 16) and X flip, never mosaic. (Corrected 2026-12-23: this said never Y flip either, but `episode2` uses it in scene 15.)
  - **Order:** in MAME's code, OBJ RAM entry 255 is frontmost, so a lower sprite index is in front.
  - **Buffering:** frame n shows the sprite RAM of frame n − 2.
- **Trails.** `$84100` = `$001E` only during the EXTRA bonus (`extra_trails_on_p1`/`_p2`, about 60 frames). MAME's partial clear keeps colours 14–15, and its own comments call it a guess.
- **Palette.** 1,024 entries of `RRRRGGGGBBBBRGBx`, 5 bits per channel. The ROM's colour tables use the low bits, and bit 0 is ignored. During play only IRQ 2's palette jobs write it.
- **Flip.** The DIP sets `FLIP_SCREEN`, and `sound_reset` writes it to `$84300` bit 0. Nothing else in the game changes. In MAME the flipped frame is the unflipped one rotated by 180°, identical in four snapshots.
- **Frame timing.** MAME composes frame n at line 240, then runs the Lua frame notifiers, then the vblank callback, all before IRQ 2's handler. So `tools/capture.lua`'s dump comes before IRQ 2, which answers ticket 01's open question. Frame n is drawn from:
  - tile and palette RAM in dump n;
  - the registers from the shadows in dump n − 1;
  - the sprites in dump n − 2.

  `$84000`, `$84100` and `$84300` have no RAM copy.
- **Open:**
  - MAME's trail effect and its sprite order aren't checked against hardware; parity follows MAME.
  - The staff roll, test mode and the bookkeeping text screen come from the code only; no run reached them. (`episode2` has since reached round index 23.)

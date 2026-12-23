# Which video features the game uses

Research for [ticket 07](../tickets/milestone-1/07-which-video-features-the-game-uses.md), about the World set 2 main program (`rodlanda`, `out/main.bin`, program at address 0). The question is which parts of the Mega System 1-A video hardware Rod-Land sets, so the display model of [ADR 0004](../adr/0004-minimal-display-hardware-model.md) covers those and no more.

## Sources

- **The program itself**, disassembled with `build/dis out/main.bin 0 <start> <end>` (`mise run dis`). Excerpts below are kept short (ADR 0002).
- **MAME's driver and its tilemap device**, `src/mame/jaleco/megasys1.cpp`, `megasys1_v.cpp` and `ms1_tmap.cpp` at mamedev/mame commit `f129bacd` (master on 2026-12-17, the same commit as [frame-scheduling.md](frame-scheduling.md)). Also `src/emu/emupal.cpp` for the palette format and `src/emu/screen.cpp`, `video.cpp` and `src/frontend/mame/luaengine.cpp` for the order of events at vblank. MAME is 0.289 here.
- **The priority PROM**, `out/prom.bin` (`ps89013a.14m`, 512 bytes), run through a C copy of MAME's `priority_create()`.
- **MAME runs with Lua write taps** on `$84000`–`$843FF` (all video registers), `$F000E`–`$F0017` (the layer shadows), OBJ RAM and palette RAM, plus a per-frame scan of the sprite table and, every 300 frames, of the three layers' tile words. Seven runs:
  - **a:** 30,000 frames, default DIPs. Attract to frame 8100, then a coin, a start and random joystick and button input.
  - **b:** as a, 60,000 frames with the Lives DIP on infinite.
  - **c:** 9,000 frames with the Flip Screen DIP on.
  - **d:** 10,400 frames, with the jump into the EXTRA bonus forced at frame 9200 (see [section 3](#the-sprite-trail-effect)) and a snapshot every 20 frames.
  - **e:** 12,000 frames with the Default Episode DIP on 2 and infinite lives.
  - **f** and **g:** 6,001 frames of attract with and without Flip Screen, with a snapshot every 1,500 frames.

  The scripts were throwaway and aren't committed. The method is in the [appendix](#appendix-how-the-mame-runs-were-taken).

## Summary

- **The game uses one priority order and never changes it.** `$84000` is `$000F` from boot on: all three layers and sprites on, priority code 0. Code 0 in the PROM is a plain stack: layer 1 at the bottom, then layer 2, then all sprites, then layer 3 on top. Sprite splitting is never turned on, so the sprites' priority bit has no effect.
- **Layers 1 and 2 always use 16×16 tiles, layer 3 always 8×8.** Only the page layout changes, and only with the scene and episode. Every flags write during play comes from `vblank`, the IRQ 2 handler, so there are no raster effects.
- **Sprites use colour, X and Y flip and the sprite table's position and code, and nothing else.** No mosaic. Y flip is rare: only `episode2` has shown it (section 3). OBJ RAM is built once at boot by `obj_ram_build` and never written again. It gives sprite-table entries 0–`$63` a fixed meta-sprite shape of 1×1, 2×2 or 4×4 16-pixel tiles. Entries `$64`–`$7F` can never be drawn.
- **The sprite trail effect is used once:** during the EXTRA bonus, `$84100` is `$001E` for about 60 frames, and the flying EXTRA letters in colour 14 leave trails. MAME's emulation of this is marked as a guess.
- **The palette is 1,024 entries of `RRRRGGGGBBBBRGBx`**, 5 bits per channel. The game's colour tables use the low bits.
- **Screen flip is a DIP switch.** It sets bit 0 of `$84300` on each `sound_reset` and changes nothing else in the game. In MAME the flipped frame is exactly the unflipped frame rotated by 180°.
- **MAME composes frame n at line 240 before IRQ 2 runs.** It uses tile and palette RAM as they are then, the registers that IRQ 2 uploaded one frame earlier, and the sprite list as it was two frames earlier.

## 1. The three tile layers

### Naming

The repo numbers the layers from 1, after their RAM. MAME numbers them from 0.

| Here | MAME | Tile RAM | Registers (x, y, flags) | Shadows (x, y, flags) | Colours |
| --- | --- | --- | --- | --- | --- |
| layer 1 | `m_tmap[0]`, "Scroll 0" | `$90000`–`$93FFF` | `$84200`/`$84202`/`$84204` | `$F0018`/`$F001C`/`$F0012` | `$000`–`$0FF` |
| layer 2 | `m_tmap[1]`, "Scroll 1" | `$94000`–`$97FFF` | `$84208`/`$8420A`/`$8420C` | `$F0020`/`$F0024`/`$F0014` | `$100`–`$1FF` |
| layer 3 | `m_tmap[2]`, "Scroll 2" | `$98000`–`$9BFFF` | `$84008`/`$8400A`/`$8400C` | `$F0028`/`$F002C`/`$F0016` | `$200`–`$2FF` |

In `re/symbols.txt` the shadows are `SCROLL1_X`, `SCROLL1_Y`, `SCROLL1_FLAGS` and so on. The scroll shadows are longwords: the word at `$F0018` is the pixel position and `$F001A` a fraction. Some routines add 32-bit speeds to them (`add.l D7, $F0028` at `$130AC`), and `vblank` uploads the high word.

### Tile words and the flags register

From `ms1_tmap.cpp`:

- **A tile word** is `cccc nnnn nnnn nnnn`: colour in bits 15–12, tile number in bits 11–0. Pen 15 is transparent.
- **In 16×16 mode** a 16×16 tile is four 8×8 tiles from the layer's ROM, numbered `n × 4 + q`. Here q is 0 for top left, 1 bottom left, 2 top right, 3 bottom right.
- **The flags register.** Bit 4 selects 8×8 tiles (1) or 16×16 tiles (0). Bits 1–0 (N) select the page layout. A page is 256×256 pixels:

  | N | 16×16 tiles: pages (x × y), pixels | 8×8 tiles: pages, pixels |
  | --- | --- | --- |
  | 0 | 16 × 2, 4096 × 512 | 8 × 1, 2048 × 256 |
  | 1 | 8 × 4, 2048 × 1024 | 4 × 2, 1024 × 512 |
  | 2 | 4 × 8, 1024 × 2048 | 4 × 2, 1024 × 512 |
  | 3 | 2 × 16, 512 × 4096 | 2 × 4, 512 × 1024 |

  Bits 3–2 are "? (used, by p47!)" and MAME ignores them. Rod-Land never sets them.
- **Where a tile lives.** With c and r the tile's column and row across the whole layer, and P the pages across:
  - 16×16 tiles: word `c × 16 + (r / 16) × 256 × P + r % 16`
  - 8×8 tiles: word `c × 32 + (r / 32) × 1024 × P + r % 32`

  So a page's tiles run down columns, the pages of a row of pages follow one another, and the next row of pages starts after them.
- **Scrolling.** MAME's tilemap wraps modulo the layer's size. Screen row v (0–223) shows tilemap row `v + 16 + scroll y`, because the visible lines are 16–239 of the 263.
- **The bottom layer is drawn opaque.** `screen_update` draws the first layer in the priority order with `TILEMAP_DRAW_OPAQUE`, so layer 1's pen 15 shows its palette colour, not black.

### What the game sets

| Value written | Meaning | Where |
| --- | --- | --- |
| layers 1/2 `3`, layer 3 `$13` | 16×16 at 512 × 4096; 8×8 at 512 × 1024 | attract states (`$2598`, `$265A`, `$2BAC`), starting a game (`$245A`), `game_session` at `$3D16`–`$3D46`, and `round_scroll_in` (`$29FBE`) in episode 1 |
| layers 1/2 `2`, layer 3 `$12` | 16×16 at 1024 × 2048; 8×8 at 1024 × 512 | the attract demo (`$2C90`–`$2CC0`) |
| layer 1 `2`, layer 2 `1` | 16×16 at 1024 × 2048 and 2048 × 1024 | `round_scroll_in` in episode 2 (`$2A350`), for round indices 0, 2, 7 and 12 |
| layers 1/2 `1` | 16×16 at 2048 × 1024 | `round_scroll_in` in episode 2 for round index 23 (`$2A38C`), which stays until the episode ends |
| layer 3 `$10` | 8×8 at 2048 × 256 | boot (`main` at `$23AC`), `text_screen_init` (`$1CBE`), the staff roll (`$28394`), test mode (`$20DE4`, `$20F4C`) |
| `$0000` | 16×16 at 4096 × 512 | boot only, from `fill_words` over `$84000`–`$843FF` |

- **Run a and run b saw only the first three rows.** Run e saw the episode 2 row (layer 1 `2`, layer 2 `1`) from frame 1724, when the attract demo scrolls in its round. None of the runs got far enough for round index 23, the staff roll or test mode. The `episode2` master run has since reached round index 23, at frame 47859, with the layouts in the table. The other rows come from the code alone.
- **Bit 4 is only ever set on layer 3.** So layers 1 and 2 are always 16×16 and layer 3 is always 8×8. The port needs all four 16×16 layouts in principle, but in practice N = 1, 2 and 3 for layers 1 and 2, and N = 0, 2 and 3 for layer 3. The whole MAME table is eight rows, so it's simpler to implement it all.
- **Tile usage seen:**

  | Layer | Colours used | Highest tile number |
  | --- | --- | --- |
  | 1 | all but B in run a; all but F in run b | `$E17` |
  | 2 | 0–9, B, D | `$DFF` |
  | 3 | 0–4, 8–B | `$840` |

  (Every 300 frames of runs a and b.)

### Who writes the registers

The logic writes only the shadows. `vblank` (`$390E`) copies all nine into the hardware every frame (frame-scheduling.md, section 1). The only other writes during play are `game_session`'s direct writes at `$3D06`–`$3D46` when a game starts: x, y and flags `3`/`3`/`$13`.

Runs a, b, c and e logged writes to `$84204`, `$8420C` and `$8400C` only from `$3922`, `$3940` and `$395E` (`vblank`), `$3D16`, `$3D2E` and `$3D46` (`game_session`), and `$23AC` (`main`), apart from the power-on test. IRQ 2 lands at line 240, so all of these fall in vblank, and each frame is drawn with one set of values. MAME's `scroll_w` calls `update_partial`, which would split the frame on a mid-screen write. Rod-Land never makes one.

**A library of video routines the game doesn't call.** `$78E` sets every video register through four helpers:

- `set_active_layers` (`$7FE`): `$84000` and the shadow `$F000E`.
- `set_layer_flags` (`$81A`): the three flags registers and their shadows, masked with `$D`.
- `set_layer_scroll` (`$872`): x and y, masked to the layer size.
- `scroll_upload_xy` (`$8A6`).

Nothing calls `$78E`, nor any of the helpers except through it, and its address appears nowhere as data. The runs never executed them. MAME's driver comment ("7fe d0.w -> 84000.w & f000e.w") describes this dead code. So `$F000E` (`LAYERS_SHADOW`) is not a live shadow, and **`$84000`, `$84100` and `$84300` have no copy in RAM**. They aren't in a reference dump, and the port has to keep them as state.

## 2. Priority

### The register

The low byte of `$84000` enables layers 1–3 (bits 0–2) and sprites (bit 3). Bits 11–8 select one of 16 priority codes. MAME never lets the bottom layer be disabled.

| Value | When | Written at |
| --- | --- | --- |
| `$0000` → `$0008` → `$000F` | boot | `sprites_init` (`$16EA2`, `$16EC2`), `fill_words` from `main` (`$239E`), `main` (`$23A4`) |
| `$0004` | the bookkeeping text screen | `text_screen_init` (`$1CA0`) |
| `$001F` | test mode | `$20F54` |
| `$000F` | the staff roll | `$283A8` |
| `$000F` | attract, after an input code is matched (it doesn't change the value) | `$29BA`, before `episode_select` |

`sprites_init` clears bit 3 (sprites off) while it rebuilds OBJ RAM, then sets it again. In all runs `$84000` took its last value, `$000F`, at frame 72 and never changed. **The priority code is 0 in every value the program writes.**

### The PROM and how MAME applies it

The 512-byte PROM holds 16 codes of 32 bytes. The address within a code is:

- bit 0: the sprite pixel is low priority and sprite splitting is on;
- bits 1–4: layer 1, layer 2, layer 3 or sprite pixel present (opaque and enabled).

The byte there (0–3) names the layer whose pixel is shown.

For code 0 the even and odd addresses agree, and the output is layer 3 if present, else sprite, else layer 2, else layer 1. That's a plain stack, bottom to top: **layer 1, layer 2, sprites, layer 3**.

MAME doesn't read the PROM per pixel. `priority_create()` turns each code into a stack order and logs a warning when a code isn't a simple stack. Run on this PROM, all 16 codes come out as simple stacks with no warning, and code 0 is `0x01432`:

- in MAME's numbering, layer 0 at the bottom, then layer 1;
- then the high-priority sprite group (4) and the other sprites (3);
- then layer 2.

`screen_update` then draws the layers in that order and writes a priority mask of 3 under layer 3's opaque pixels. `mix_sprite_bitmap` hides sprite pixels there. Sprite splitting is `$84100` bit 8, which Rod-Land never sets, so both sprite groups sit at the 3 position and the attribute's priority bit (bit 3) changes nothing on screen.

For the port, a fixed order of layer 1, layer 2, sprites, layer 3 matches MAME for everything Rod-Land does.

## 3. Sprites

### OBJ RAM (`$8E000`–`$8FFFF`)

From `megasys1_v.cpp`:

- **An object entry** is four words: sprite-table index (bits 6–0), x offset, y offset, tile-number offset.
- **There are four quarters of 256 entries**, at `$8E000`, `$8E800`, `$8F000` and `$8F800`. They're for sprites with no flip, X flip, Y flip and both. An entry draws only if its sprite's flip bits match its quarter.
- **Drawing order.** `draw_sprites` walks the entries from the last (255) to the first. Each tile writes only pixels that no earlier tile drew this frame. So **entry 255 is the frontmost**. MAME's header comment says the opposite ("first in Object RAM (frontmost)"); the code is what MAME does.

**The game writes OBJ RAM only at boot.** The power-on test fills and clears it. Then `sprites_init` (`$16E74`) clears it and calls `obj_ram_build` (`$D5A`) with the table at `$4B7DA` (`OBJ_LAYOUT`). Runs a–e all logged exactly 20,463 writes to it, all from the power-on test, `fill_words` and `obj_ram_build` at boot.

The table is a list of (width, height, sprite index) records in 16-pixel tiles, ending with a zero word. `obj_ram_build` writes width × height entries per record into each quarter:

- the x and y offsets step by 16 per tile, mirrored to suit each quarter's flip;
- the tile-number offset counts 0, 1, 2, … across the rows.

The records give 255 entries:

| Sprite indices | Shape |
| --- | --- |
| `$60`–`$63`, `$3A`–`$45`, `$08`–`$20`, `$04` | 2×2 tiles (32 × 32) |
| `$46`, `$47` | 4×4 tiles (64 × 64) |
| `$48`–`$5F`, `$21`–`$39`, `$01`–`$03`, `$05`–`$07` | 1 tile (16 × 16) |

Entry 255 stays 0, which makes sprite 0 a single tile with no offsets, and the frontmost. Sprite `$63` takes entries 0–3, the backmost, and sprite 1 takes entry 254. So a lower sprite index is in front. Sprite-table entries `$64`–`$7F` have no object entry and can never be drawn.

`$B24` and `$C3E` are two more builders of the same shape that nothing calls.

### The sprite table (`$F8000`, 128 entries of 16 bytes)

MAME reads, per entry:

| Offset | Bits | Meaning | Rod-Land |
| --- | --- | --- | --- |
| `$00`–`$07` | | ignored by the hardware | the game keeps its own data here |
| `$08` | 3–0 | colour; bit 3 is "priority" | used, all 16 values |
| | 4–5 | ignored | bit 4 seen in 135 entry-frames of run b; ignored |
| | 6 | X flip | used |
| | 7 | Y flip | used in one round of `episode2` |
| | 11–8, 12 | mosaic, mosaic "sol" | never seen |
| `$0A` | 8–0 | x, signed 9-bit after adding the object's x offset | |
| `$0C` | 8–0 | y, likewise; screen row = y − 16 | |
| `$0E` | 11–0 | tile number, plus the object's tile-number offset | |

- **"Never seen"** means across runs a and b, and in every frame of the five master runs, outside the power-on test's fill patterns before frame 72.
- **Y flip** wasn't seen in runs a and b. It's in `episode2`'s frames 32167–37243, in scene 15, on enemies that point upwards, and never together with X flip.
- **Pixels.** A sprite tile is 16×16 at 4 bits per pixel, pen 15 transparent. Colour c uses palette entries `$300 + 16c` to `$30F + 16c`.
- **`clear_sprites`** (`$16ED2`) parks all 128 entries with `SPRITE_TEMPLATE`: attribute 0, x = y = `$180`, tile 0.

### MAME's two-frame sprite buffer

`screen_vblank` runs at the start of vblank. It copies the previous copy of OBJ RAM and the sprite table into a second buffer, then the live RAM (`$F8000` and 8 KiB of OBJ RAM) into the first. `draw_sprites` reads the second buffer.

`screen.cpp`'s `vblank_begin` composes the frame first (`update_if_primary`) and calls the vblank callbacks after. So frame n is drawn with the sprite RAM as it was at line 240 of frame n − 2. The comment calls it "Sprite are TWO frames ahead, like NMK16 HW". The buffer isn't in RAM, so a port that composes frame n from the frame n reference dump has to take the sprite list from dump n − 2.

### The sprite trail effect

`$84100` is the sprite control register:

- bit 8 splits the sprites into two priority groups;
- bit 4 stops the sprite framebuffer being cleared between frames;
- bits 3–0 are an "effect number".

The game writes only `$001E` and `$0000`:

- **`extra_trails_on_p1`** (`$5D64`) and **`extra_trails_on_p2`** (`$6BDE`) write `$001E`. They're called from `extra_bonus_p1` (`$5818`) and `extra_bonus_p2` (`$6694`). `game_session` branches there when all five bits of `EXTRA_LETTERS_P1` (`$F4230`) or `EXTRA_LETTERS_P2` (`$F4232`) are set (`andi.w #$1F` / `cmpi.w #$1F` at `$555E`). `extra_trails_on_p1` places five sprites at table entries `$26`–`$2A` from the table at `$6506`: attribute `$000E` (colour 14), y `$E0`, tiles `$38C`–`$390`. `extra_trails_on_p2` does the same from `$7386`.
- **The same scene writes `$0000`** when all five have arrived (`$5E1C`, `$6C96`) or when it ends (`$6108`, `$6F86`).

Run d forced the jump to `extra_bonus_p1`. `$84100` went to `$001E` at frame 9355 and back to 0 at frame 9414, and the snapshots show the letters flying up from the bottom left with rainbow trails behind them.

MAME implements bit 4 in `partial_clear_sprite_bitmap`. Each frame it keeps the old sprite bitmap but clears every pixel whose colour is below the effect number (14). So colours 14 and 15 persist, and new sprites draw over them. The code is marked "guess, very unclear" and "P47 sprite trails effect.. not quite right tho". For parity the port should copy MAME's version, which is all the reference shows.

## 4. Palette (`$88000`–`$887FF`)

- **Banks.** 1,024 entries: `$000`–`$0FF` layer 1, `$100`–`$1FF` layer 2, `$200`–`$2FF` layer 3, `$300`–`$3FF` sprites. Each bank is 16 colours of 16 pens.
- **Format.** `system_base` sets `palette_device::RRRRGGGGBBBBRGBx`. `emupal.cpp` decodes it as:

  ```c
  r = pal5bit(((raw >> 11) & 0x1e) | ((raw >> 3) & 0x01));
  g = pal5bit(((raw >> 7) & 0x1e) | ((raw >> 2) & 0x01));
  b = pal5bit(((raw >> 3) & 0x1e) | ((raw >> 1) & 0x01));
  ```

  So red is bits 15–12 with bit 3 as its lowest bit, green is bits 11–8 with bit 2, and blue is bits 7–4 with bit 1. `pal5bit` expands to 8 bits as `x << 3 | x >> 2`. Bit 0 is ignored. The bit layout in `megasys1_v.cpp`'s header comment is older and doesn't match.
- **The low bits are used.** In the four 256-colour tables `palette_load_banks` (`$16F0A`) points at (`$46FBA`, `$473BA`, `$475BA`, `$47DBA`), 102–207 colours each have a low bit set, and bit 0 is always clear.
- **Fades keep the low bits.** The fade steps (`$17158`, `$171AC`) move each 4-bit high nibble one step towards the target and copy the low nibble straight from it.
- **Bit 0 is set only by `palette_blink_step`,** which blanks blocks to `$FFFF` (white).
- **All palette writes during play come from IRQ 2's palette jobs** (frame-scheduling.md, section 1): `palette_upload`, the two fades, `palette_blink_step` and `palette_cycle_step`. The power-on test, `text_screen_init` (it clears `$88000`–`$881FF`) and the staff roll (`$281AE`) also write it directly.

## 5. Screen flip and the screen control register

`$84300`:

- bit 0 flips the screen;
- bit 4 holds the sound CPU, YM2151 and OKIs in reset;
- MAME knows no other bits.

The game writes:

- **`main`** clears all video registers at boot (`$238E`, `fill_words`), writes `$84300` = 0 (`$23B4`), and reads the Flip Screen DIP (`btst #7, $80007`; active low, DSW bit `$0080`). With the DIP on, it sets `FLIP_SCREEN` (`$F0D60`) to 1.
- **`sound_reset`** (`$3CBE`) writes `FLIP_SCREEN | $10`, then `FLIP_SCREEN`. It's called at boot and at the start of the story and of each round.

Nothing else reads `FLIP_SCREEN`. The game doesn't adjust positions or scroll values for the flip; the hardware does all of it. Run c logged `$0011`/`$0001` from `$3CF2`/`$3CFC` and no other change.

In MAME:

- `screen_update` sets `TILEMAP_FLIPX | TILEMAP_FLIPY` on all three layers;
- `draw_sprites` inverts both flip bits and maps x → 240 − x and y → 240 − y.

Runs f and g took snapshots at frames 1500, 3000, 4500 and 6000 of the same attract sequence. **Each flipped snapshot was identical to the unflipped one rotated by 180°.** So the port can implement flip as a 180° rotation of the composed 256 × 224 frame.

## 6. What a frame shows, in MAME

`vblank_begin` (`screen.cpp`) runs at line 240 and does the following, in order:

1. It composes the frame (`update_if_primary` → `video_manager::frame_update`).
2. In the same call, it runs the Lua frame notifiers (`MACHINE_NOTIFY_FRAME` → `lua_engine::on_machine_frame`). `tools/capture.lua`'s dump is taken here.
3. It calls `screen_vblank`, which shifts the sprite buffers.

The scanline timer raises IRQ 2 at the same line, but the CPU only runs its handler after these timer callbacks. So the reference dump of frame n is taken **after frame n is composed and before IRQ 2 runs**, which settles the open question at the end of frame-scheduling.md.

Frame n is composed from:

- tile RAM and palette RAM as they are at line 240 of frame n;
- the video registers that IRQ 2 uploaded at frame n − 1, which are the shadows in dump n − 1;
- the sprite table and OBJ RAM as they were at line 240 of frame n − 2, which is dump n − 2.

In a slow frame, tile RAM can be half written when it's shown, as frame-scheduling.md describes for the shadows and the sprite list.

## 7. What the display model needs

Everything the game uses:

- **Three layers.** Layers 1 and 2 are 16×16, layer 3 is 8×8, with MAME's page layouts and wrapping scroll. Pen 15 is transparent, except on layer 1, which is drawn opaque.
- **Fixed priority:** layer 1, layer 2, sprites, layer 3.
- **Layer and sprite enables** from `$84000`, for the boot and text screens.
- **Sprites through OBJ RAM.** Up to 255 objects, X and Y flip, 16 colours, entry 255 frontmost, and the two-frame buffer.
- **The trail mode of `$84100`** (`$001E` only).
- **The 1,024-entry `RRRRGGGGBBBBRGBx` palette.**
- **Screen flip** as a 180° rotation. The port leaves it out (milestone 1 build ticket 12).

What it can leave out:

- **Sprites:** mosaic, sprite splitting, and the sprite bank (MS1-C only).
- **Priority:** priority codes other than 0.
- **Layers:** flags bits 2–3, and mid-frame register changes.

## Open questions

- **The trail effect is MAME's guess.** How the board really keeps and clears sprite pixels with `$84100` bit 4 isn't known. Parity is against MAME, so the port copies MAME. The real board may differ in which pixels persist.
- **Which way the board orders sprites isn't checked against hardware.** MAME's code makes OBJ RAM entry 255 frontmost, against its own comment. Overlapping sprites in Rod-Land would show which is right, but parity follows MAME's code.
- **The staff roll, test mode and the bookkeeping text screen were not reached.** Their layer layouts and `$84000` values come from the code, not from runs.
- **The scene behind the staff roll's layer 3 write isn't traced.** The code at `$28250`–`$283A8` sits next to staff-roll strings, but only one caller was found, a branch at `$281F8`, and the scene wasn't run.

## Appendix: how the MAME runs were taken

- **Write taps.** `space:install_write_tap` covered `$84000`–`$843FF`, `$F000E`–`$F0017`, `$8C000`–`$8FFFF` (OBJ RAM and its mirror) and `$88000`–`$887FF`. Each write was keyed by address, value and `cpu.state["CURPC"]`, which is the address of the writing instruction, with the first frame and a count.
- **Per frame:** the 128 sprite-table entries were read. Entries not parked at x = y = `$180` added to a histogram of attribute values.
- **Every 300 frames:** each layer's 8,192 tile words were scanned for colours and the highest tile number.
- **Inputs** were set with `ioport.ports[":SYSTEM"/":P1"].fields[...]:set_value`, and DIPs with `fields["Flip Screen"/"Lives"/"Default episode"].user_value = 0` before the first frame.
- **Forcing the EXTRA bonus (run d).** At the first frame notifier from 9200 on with PC inside `wait_vblank`, the script:
  - wrote `$1F` to `$F4230`;
  - popped `wait_vblank`'s return address (`USP` + 4);
  - set PC to `$5818`.
- **Snapshots** came from `manager.machine.video:snapshot()` in the frame notifier, which works with `-video none`.
- **Comparing flipped frames.** Snapshots were compared after `sips -f horizontal` and `-f vertical`, as BMP bytes with `cmp`.
- **Each run** had its own `-cfg_directory`, `-nvram_directory` and `-snapshot_directory` in the scratchpad, with `-noreadconfig -nowriteconfig`, so nothing under `work/mame` changed.

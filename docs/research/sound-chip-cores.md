# Sound chip cores

Research for [ticket 02](../tickets/milestone-1/02-sound-chip-cores.md): which YM2151 core the port should drive, and how much work our own OKI M6295 model is.

Sources were read on 2026-12-17:

- MAME at commit `f129bacdd2cb95560e5b43a5458145937061bbaa`, in `src/mame/jaleco/megasys1.cpp`, `src/devices/sound/ymopm.{h,cpp}`, `src/devices/sound/ymfm_mame.h`, `src/devices/sound/okim6295.{h,cpp}`, `src/devices/sound/okiadpcm.{h,cpp}` and `3rdparty/ymfm/`.
- ymfm at commit `7c14828549bcfc0fde5347aa32518eb25386d68b`: <https://github.com/aaronsgiles/ymfm>.
- Nuked-OPM at commit `f209e6ed3712032b641d53ce8fb24824eae6adc3`: <https://github.com/nukeykt/Nuked-OPM>.
- MAME's legacy YM2151 core, at tag `mame0229`, in `src/devices/sound/ym2151.cpp`. The same core is in libvgm as `emu/cores/ym2151.c`: <https://github.com/ValleyBell/libvgm>.

## How the board wires the sound chips

These facts come from `megasys1.cpp`. Rod-Land (World, set 1) is `system_A_unkarray`, which builds on `system_A` and `system_base`.

| Part | Clock | Source |
|---|---|---|
| Sound 68000 | 7 MHz (`SOUND_CPU_CLOCK = XTAL(7'000'000)`) | l. 146, 1926 |
| YM2151 | 3.5 MHz (`SOUND_CPU_CLOCK/2`, marked "verified") | l. 1955 |
| OKI M6295 #1 and #2 | 4 MHz each (`OKI4_SOUND_CLOCK`), `PIN7_HIGH` | l. 147, 1960–1966 |

- **YM2151 output rate.** The YM2151 produces one sample per 64 input clocks, so 3.5 MHz / 64 = 54,687.5 Hz. ymfm's `sample_rate(3500000)` returns 54,687, and its README explains the divide-by-2, 32-operator pipeline.
- **OKI output rate.** With pin 7 high the divisor is 132 (`okim6295.cpp`, `device_start`), so 4 MHz / 132 = 30,303 Hz per chip. The driver's comment "3.5MHz for FM, 30KHz (!) for ADPCM" (l. 1918) agrees.
- **Sound CPU map** (`megasys1A_sound_map`, l. 739–750):
  - `040000` reads the latch from the main CPU, and `060000` writes the latch back to it.
  - `080000–080003` is the YM2151, on the low byte (`umask16(0x00ff)`).
  - `0a0000–0a0003` is OKI #1, and `0c0000–0c0003` is OKI #2. Writes go to the command register; byte reads at `0a0001` and `0c0001` return the status.
  - `0e0000–0effff` is RAM, mirrored at `0f0000`.
- **YM2151 IRQ.** The YM2151 IRQ drives sound CPU IRQ 4 (`sound_irq`, l. 710). For Rod-Land the driver notes "all rte (4 is different, but rte)" (l. 669). It also says these games take music tempo from the YM2151 timers by polling the status register, not from interrupts (l. 685–689). **So the port has to model the timer flags in the status register in sound-CPU time.** The FM output alone isn't enough.
- **No OKI bank switching on Rod-Land.** Each OKI has its own 256 KB sample ROM (`ROM_REGION( 0x040000, "oki1" )` and `"oki2"`, l. 4605–4609). 256 KB is exactly the M6295's 18-bit address space: `okim6295.cpp` masks start and stop with `0x3ffff`. MAME's type A map has no bank. The only OKI banking in `megasys1.cpp` is on MS1-D, where `m_okibank->set_entry(data & 7)` is driven from an MCU port (l. 1877).
- **MAME returns 0 for the OKI status.** `megasys1_state::machine_reset` sets `m_ignore_oki_status = 1` ("ignore oki status due 'protection'", l. 151). `oki_status_r` then returns 0 instead of the chip's status (l. 717–723). Only `megasys1_typea_hachoo_state` turns the real status back on (l. 206). **The master runs are recorded in MAME, so for sound-CPU RAM parity the port's OKI status read must return 0 too.** The real status (`0xf0` plus one bit per playing voice) can come later behind a flag (ADR 0001). Whether Rod-Land's sound program reads the OKI status at all is for the sound-program ticket to find out.

## YM2151 candidates

### ymfm (Aaron Giles)

- **What MAME uses today.** `ymopm.h` defines `ym2151_device : ymfm_device_base<ymfm::ym2151>` and includes `ymfm/src/ymfm_opm.h`. ymfm's README says its OPM and OPN cores first appeared in MAME 0.230. MAME's `ym2151.cpp` switched from GPL-2.0+ to BSD-3-Clause at 0.230, and became `ymopm.cpp` by 0.232 (checked at those tags).
- **Matches MAME's reference.** The OPM path in MAME's vendored `3rdparty/ymfm` matches upstream HEAD:
  - The `ymfm_opm.cpp` diff only adds one save-state line (`m_lfo_waveform[3]`).
  - The `ymfm_fm.h` and `ymfm_fm.ipp` diffs only touch the OPLL low-precision envelope (`EG_LOW_PRECISION` is false for OPM) and a bounds guard for timer numbers above 1.
  - So for the same register writes, ymfm's output and timers are the same code that produced the master runs.
- **Licence: BSD-3-Clause** (`LICENSE`, "Copyright (c) 2021, Aaron Giles"). It fits a public repo and a shipped binary. Shipped binaries must carry the copyright notice and licence text (clause 2).
- **Language: C++14.** The README says "should compile cleanly in any environment that has C++14 support". It isn't header-only. For the OPM you need these files:
  - `ymfm_opm.cpp`, which includes `ymfm_fm.ipp`;
  - `ymfm_opm.h`, `ymfm_fm.h` and `ymfm.h`;
  - about 3,500 lines in total.

  It uses `<vector>`, `<array>`, `<memory>` and `<string>`. My test build compiled and linked with `-fno-exceptions -fno-rtti`.
- **Pinning: no tags and no releases** (`gh api repos/aaronsgiles/ymfm/tags` returns 0). Pin a commit, as with Musashi. The README warns that the interface "is still a bit in flux", so pinning is required anyway. HEAD on 2026-12-17 was `7c14828549bcfc0fde5347aa32518eb25386d68b`, at `https://github.com/aaronsgiles/ymfm/archive/7c14828549bcfc0fde5347aa32518eb25386d68b.tar.gz` with SHA256 `d7d4d005bbf0b26ee00eae20609db08b5775e9071e1f47e79e1f1d0d53e10460`.
- **Integration.** You drive the chip with `write_address()`, `write_data()`, `read_status()` and `generate()`, one sample per call. Timers and the IRQ go through a `ymfm_interface` subclass. The chip calls `ymfm_set_timer(tnum, duration_in_clocks)`, and the host calls `engine_timer_expired(tnum)` when that time is up (`ymfm.h` l. 477–556; MAME's version is in `ymfm_mame.h`). The busy flag works the same way, through `ymfm_set_busy_end(32 * prescale)` and `ymfm_is_busy()` (`ymfm_opm.cpp` l. 438, 495). For the port that's a small C++ shim with an `extern "C"` API. It counts input clocks per generated sample (64), runs the two timer countdowns, and keeps the busy deadline.
  - **Changed by ADR 0011:** the shim keeps the timers and the busy flag as deadlines in sound-CPU cycles and calls `engine_timer_expired` when the sound clock passes one, so nothing depends on `generate()`. Counted down per generated sample, timer-A expiries would land only on 128-cycle sample boundaries.
- **Accuracy.** ymfm's own README says the goal is "not 100% digital accuracy" but "audibly indistinguishable", and it refers anyone who needs exactness to the Nuked cores.
- **CPU cost, measured.** The benchmark (Apple M2 Pro, clang `-O2`) ran 8 channels keyed at 54,687 samples/s for 10 s of audio. It took 0.084 s of CPU, **about 0.8% of one core**.

### Nuked-OPM (nukeykt)

- **Not what MAME uses**, but MAME's ymfm README points to it as the reference-accurate option. Its README calls it a "Cycle accurate YM2151(OPM) and YM2164(OPP) emulator", and the header credits decaps and die shots of the chip.
- **Licence: LGPL-2.1-or-later** (`LICENSE`, and the `opm.c` header says "version 2.1 of the License, or (at your option) any later version"). It's usable in a public repo and a static binary. But LGPL 2.1 §6 makes the binary's recipients able to relink it against a modified library. A public source repo covers that in practice, as long as the release ships the licence text, a notice, and a pointer to the matching source. That's more to keep right per release than BSD's notice. Any change we make to `opm.c` itself has to stay LGPL.
- **Language: C**, one file: `opm.c` (2,241 lines) and `opm.h` (289 lines). It uses only `<stdint.h>` and `<string.h>`, and `opm.h` has `extern "C"` guards. It fits the project's C99 build with no change in language. Under `-Wall -Wextra -Wpedantic` it gives 14 unused-variable warnings, which the same `-w` treatment as Musashi silences.
- **Pinning: no tags** (`gh api .../tags` is empty). A commit titled "version 1.0" landed on 2026-01-01, and LFO fixes followed in July and August 2026, so the core is still being corrected. HEAD was `f209e6ed3712032b641d53ce8fb24824eae6adc3`, at `https://github.com/nukeykt/Nuked-OPM/archive/f209e6ed3712032b641d53ce8fb24824eae6adc3.tar.gz` with SHA256 `53ff7613711c5e27e663f54e4d677b667ead9ac3e249d387fd71b300f0060ef4`.
- **Integration.**
  - **Clocking.** `OPM_Clock()` advances one internal cycle, and 32 cycles make one output sample. At 3.5 MHz that's 1.75 M calls/s.
  - **Writes.** `OPM_Write()` only latches a byte, and the chip consumes it on later clocks. The caller must clock the chip between the address write and the data write. Writing both back to back overwrites the address, because they share `write_data`. In practice that means a write queue drained between clocks.
  - **Timers and busy.** These are internal and exact, read through `OPM_Read()` and `OPM_ReadIRQ()`.
- **Accuracy.** Closer to the real chip than ymfm, which means it's further from MAME's reference runs: same writes, slightly different output and timer edges.
- **CPU cost, measured.** Same benchmark: 1.75 M clocks/s for 10 s of audio took 1.186 s of CPU, **about 12% of one core**. That's 14 times ymfm's cost, and the share will be several times larger on a low-end laptop.

### MAME's legacy core (Jarek Burczynski), as in libvgm `ym2151.c`

- This was MAME's YM2151 until 0.229 (at `mame0229`: `// license:GPL-2.0+`, "copyright-holders:Jarek Burczynski,Ernesto Corvi"). libvgm still carries a C port with the same GPL-2.0+ header.
- It's C and cheap. But **GPL-2.0+ would make the whole shipped binary GPL**, and it's no longer what MAME runs, so it would sound different from the reference runs. It has no advantage over the other two. Rejected.

I found no other YM2151 core that is both maintained and accurate. libvgm bundles copies of the three above (`emu/cores/nukedopm.c`, `emu/cores/ym2151.c`, `emu/cores/ymfm/`) rather than a fourth.

### Comparison

| | ymfm | Nuked-OPM | legacy MAME (Jarek) |
|---|---|---|---|
| Licence | BSD-3-Clause | LGPL-2.1+ | GPL-2.0+ |
| Fits public repo + shipped binary | yes, notice only | yes, with LGPL relink/source obligations | only if the port is GPL |
| Language | C++14, ~3.5k lines, 1 TU for OPM | C, 1 file, ~2.5k lines | C (libvgm) |
| Pin | commit (no tags) | commit (no tags) | n/a |
| CPU (M2 Pro, 8 ch) | ~0.8% of a core | ~12% of a core | not measured |
| vs. MAME today | identical: it is MAME's core | closer to hardware, differs from MAME | MAME ≤ 0.229 only |

## What a C++ dependency costs in this build

The project is `project(rodland C)` with C99 (`CMakeLists.txt`). Taking ymfm means:

- **CMake.** Add `CXX` to `project()`, or call `enable_language(CXX)`. Build one static library from `ymfm_opm.cpp` plus our shim, with `CXX_STANDARD 14`. Silence its warnings the way Musashi's are silenced. It gives 14 `-Wunused-parameter` warnings under `-Wextra`, all in interface stubs. A static C++ library linked into a C executable makes CMake link with the C++ driver.
- **Runtime.**
  - macOS links the system `libc++.dylib` (confirmed with `otool -L` on the benchmark), which is always present.
  - MSVC uses the same CRT as the C code.
  - On Linux the binary gains a `libstdc++.so.6` dependency. For a portable release, link it with `-static-libstdc++ -static-libgcc`.
  - Building with `-fno-exceptions -fno-rtti` keeps the runtime surface small; I confirmed the OPM core builds that way.
- **Code.** About 60 lines of C++ shim (`extern "C"` create, write, read-status and generate, plus timer and busy bookkeeping), the only C++ in the repo. Everything else stays C.

That's a modest, one-time cost. It doesn't touch the translated sound program, which stays C and calls the shim.

## The OKI M6295

What the chip does, from `okim6295.cpp` and `okiadpcm.cpp` (MAME, BSD-3-Clause; their header comment summarises the OKI manual):

- **Phrase table.** The first 1 KB of the sample ROM holds 128 entries of 8 bytes each: a 3-byte start address and a 3-byte stop address, both masked to 18 bits. Playback runs from start to stop inclusive, two nibbles per byte, high nibble first. That's `count = 2 * (stop - start + 1)` samples.
- **Commands.**
  - `1nnn nnnn` selects phrase `n`.
  - The next byte, `vvvv cccc`, starts the phrase on the voices whose bits are set in the high nibble, at attenuation `cccc`.
  - `0vvv v000` stops the voices whose bits are set.
  - A start on a voice that's still playing is ignored, as is a phrase whose start isn't below its stop.
- **4 voices**, summed into one mono output.
- **Volume.** Nine attenuation steps of about 3 dB (32, 22, 16, 11, 8, 6, 4, 3, 2 out of 32). Values 9–15 are silent.
- **ADPCM decode.** This is OKI/Dialogic 4-bit ADPCM:
  - A 12-bit signal, clamped to −2048..2047.
  - 49 step sizes, `floor(16 * 1.1^step)`.
  - Index adjustments `{-1,-1,-1,-1,2,4,6,8}`.
  - The signal and step reset to 0 at each phrase start.
- **Status.** `0xf0` plus one bit per playing voice. MAME masks it to 0 on Rod-Land (see above).
- **Output rate.** 30,303 Hz at this board's clock and pin 7.

**No library is needed.** The whole behaviour MAME models is about 60 lines of decode plus about 100 lines of chip logic. Our own C model needs:

- the ADPCM state and a precomputed table (about 50 lines);
- the voice and command logic and the status read (about 80 lines);
- an output step that mixes the 4 voices at 30,303 Hz, which the port's mixer then resamples alongside the YM2151's 54,687 Hz (about 30 lines, more if the mixer doesn't exist yet).

That's **roughly 150–200 lines of C** for both chips, as two instances over the `oki1` and `oki2` regions of the romset already in memory. Banking adds nothing for Rod-Land. MAME's source is a direct specification, and copying it into C is fine under BSD-3 with the notice kept. No library offers more than that: libvgm's `okim6295.c` is the same MAME code, with the same BSD header.

## Recommendation

- **YM2151: ymfm**, pinned to a commit with `URL_HASH`.
  - **It is MAME's core.** For the same register writes it produces MAME's samples and MAME's timer behaviour. That matters most for sound-CPU RAM parity, because Rod-Land's music tempo comes from polling the YM2151 timer flags.
  - **It's BSD**, so shipping it needs only a notice.
  - **It costs about 1% of a core.**
  - **The price is C++14**: one compiled file, a small `extern "C"` shim, and static libstdc++ on Linux.

  Nuked-OPM is the right choice only if hardware-exact FM output ever becomes a goal past parity. It could then go behind a flag, at about 14 times the CPU cost and with LGPL obligations.
- **OKI M6295: our own model in C**, about 150–200 lines for both instances, following MAME's `okim6295.cpp` and `okiadpcm.cpp`. There's no banking on Rod-Land. Its status read returns 0, as MAME's driver does, for as long as parity is checked against MAME runs.

The benchmark sources (`nuked.c`, `ymfm.cpp`) were scratch work and aren't committed. They key all 8 channels with a simple patch and time 10 s of chip output.

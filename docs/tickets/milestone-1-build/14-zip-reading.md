# 14: Zip reading

Status: done

**What to build:** Milestone 1's ticket 11, piece 2: the ROM loader also reads the files inside any `.zip` in the folder, matched by SHA-1 as before, through miniz. miniz is in the build from ticket 03 if that's done first; otherwise this ticket brings it, through FetchContent, pinned. Its notice goes in `THIRD-PARTY-NOTICES.txt`.

**Blocked by:** None.

- [x] A folder that holds the ROM only in zips loads.
- [x] A zip with a wrong file is refused with the loader's reason.
- [x] `THIRD-PARTY-NOTICES.txt` has miniz's notice.
- [x] `mise run test` passes.

## Comments

**2026-12-23, implementation:**

- `src/romset.c` lists a zip's files as `<zip>/<name>` next to the loose ones, so matching and refusals work the same for both. Zips are found in subfolders too, and `.ZIP` counts. A zip inside a zip isn't read.
- Beyond the ticket: a zip, or a ROM-sized file in one, that can't be read (cut short, bad CRC, a compression miniz doesn't know) is named in the refusal as "can't be read".
- Tests: `romset` checks the damaged zips and needs no ROM, so it runs in CI. `romset_data` zips the set into two zips, compares the images with the loose files', and expects a flipped byte to be refused by name. It needs `RODLAND_ROMSET` to hold loose files, as the flipped-byte test already did.
- Not yet checked: the MSVC and GCC builds, which CI runs on the next push.

# 14: Zip reading

Status: needs-triage

**What to build:** Milestone 1's ticket 11, piece 2: the ROM loader also reads the files inside any `.zip` in the folder, matched by SHA-1 as before, through miniz. miniz is in the build from ticket 03 if that's done first; otherwise this ticket brings it, through FetchContent, pinned. Its notice goes in `THIRD-PARTY-NOTICES.txt`.

**Blocked by:** None.

- [ ] A folder that holds the ROM only in zips loads.
- [ ] A zip with a wrong file is refused with the loader's reason.
- [ ] `THIRD-PARTY-NOTICES.txt` has miniz's notice.
- [ ] `mise run test` passes.

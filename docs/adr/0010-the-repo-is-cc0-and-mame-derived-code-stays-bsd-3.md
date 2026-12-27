# The repo is CC0, and code derived from MAME stays BSD-3

The repo is dedicated to the public domain under CC0 1.0, the same as the Amiga port. The dedication covers only the repo's own work: the structure, names, tools and docs of the translation. Rod-Land and its program are Jaleco's, and `LICENSE.md` and the README say so in one sentence.

Code ported from MAME can't be relicensed. Each file built on it carries a header naming the MAME source files, their copyright holders and `SPDX-License-Identifier: BSD-3-Clause`. Where the MAME code is a small part of a file, the header names that part, so files that mix our code with MAME's aren't split. `LICENSE.md` makes an exception for any file that states another licence.

Release packages carry `THIRD-PARTY-NOTICES.txt` next to the executable: the BSD-3 notices for MAME's code and for ymfm, and SDL's zlib licence as a courtesy. It's a committed file, kept by hand, because MAME has no licence file per source file to generate it from. Each entry is added with the code it covers. Musashi never ships (ADR 0009), so it needs no entry. The notices are in a file only, with no `--licenses` flag or about screen.

Amended: SDL bundles code under other licences, and some of those do ask for a notice, so `THIRD-PARTY-NOTICES.txt` has them too: yuv2rgb's, and in the Linux build X.Org's, xdg-user-dirs' and Wayland's. An SDL update means checking them again.

We rejected MIT and 0BSD, which change nothing for the port's users, and GPL-3.0, which would make the port differ from the Amiga port for no gain in a repo that can't ship the game's data anyway. A CC0 dedication can't be withdrawn for copies already published, so this is recorded as an ADR.

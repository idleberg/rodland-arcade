# Game state lives in flat emulated memory

Translated C reads and writes game state in byte arrays at the original 68000 addresses (work RAM, scroll and sprite RAM, palette, I/O), through big-endian accessors and named address macros. It doesn't use hand-designed C structs: a struct that "mirrors" RAM drifts quietly, a flat array can't. A parity check against a reference dump becomes a `memcmp` over address ranges, and data tables are used in place in the program image. Real structs can come later, as a refactor, once parity holds (ADR 0001).

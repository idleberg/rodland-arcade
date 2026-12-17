# Parity first, divergence only behind a flag

The port follows the original 68000 routines and RAM layout closely enough to match reference dumps; it isn't an idiomatic rewrite. Parity is the only objective check that a routine was translated correctly. Fixes and enhancements (widescreen, save states, high-score persistence) come only after parity holds, and only behind a flag, so the parity check keeps working.

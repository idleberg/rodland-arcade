# Per-routine differential tests on a headless 68000 core, MAME end to end

The test harness embeds Musashi (MIT), a 68000 core. It runs an original routine from the decrypted program image, and its C translation, on the same memory state, then compares the results. Each translated routine is checked in seconds, without playing the game to that point. The end-to-end check is replaying a MAME input recording and comparing per-frame RAM dumps taken by a MAME Lua script. Musashi is used only in tests; it never ships in the port.

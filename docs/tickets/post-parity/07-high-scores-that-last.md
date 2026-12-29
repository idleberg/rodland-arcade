# 07: High scores that last

Status: done

**What to build:** The high-score table outlives a reset and the program. Today every boot fills it with the ROM's default entries, as the original does, so F3, RESET and quitting all wipe it. After this, a score that got in is there again after any of them, on the attract mode's ranking and as the high score in a game.

- **F3 and the menu's RESET don't wipe it.** The rest of the reset stays as it is: the game boots from the start, and the score of a game that's still being played is lost.
- **The table is a file of its own**, `hiscores.dat`, beside the config: the table's 550 bytes as they are in RAM, 25 entries of 22. The release and dev builds share it, as they share the config.
- **Loading:** at every boot, right after the game has filled the table with its defaults, the saved one goes over it. With no file, the defaults stay. A file of another size is ignored, with a line in the log.
- **Saving:** when the name entry ends, by END, by a full name or by the time running out.
- **Leaving during the name entry**, by F3, RESET or quitting, keeps the score too, with the letters typed so far.
- **A save that fails** is logged and the game goes on. The table still lasts through resets until the program ends. A save that's cut short leaves the previous file whole.
- **Deleting the file** brings the defaults back.

**Only the shell turns it on.** That's the flag ADR 0001 asks for: parity, the differential tests and the release build's test neither load nor save, and boot with the ROM's table as now.

Two traps:

- **The power-on test writes a pattern through the table and the name entry's state**, and F3 works during it. What's there isn't a table until the boot has filled it, so it must not be saved.
- **Line 240 can come while an entry is being put in**, with the others half moved down. The table is whole again once the name entry has gone on to its next step.

**Network games** ([03](03-host-and-join-from-the-command-line.md)) start from the ROM's table on both machines and save nothing. The table is in the RAM they compare, so two different ones would end the session as a desync. Ticket 03 sends no table because the port doesn't keep one, which stops being true here. Whichever of the two comes second makes it fit.

Left out:

- A menu entry that clears the table.
- A switch to play without the file.
- Sending the netplay host's table to the joiner and keeping its scores, as the Amiga port does.

**Blocked by:** None (can start immediately).

- [x] A score with a name is on the ranking after F3, after RESET, and after quitting and starting again.
- [x] It's also the high score shown in the next game, with its name.
- [x] With no file, the table is the ROM's, and nothing is written until a score gets in.
- [x] Leaving during the name entry keeps the score and the letters so far, by F3, RESET and quitting.
- [x] F3 at any frame of the power-on test leaves the file and the table as they were.
- [x] A file that's too short or too long is ignored and logged.
- [x] With a folder that can't be written to, the game goes on, logs it, and a reset still keeps the table.
- [x] A test with the ROM boots the game through the shell's load, changes the table, resets, and finds it again. The tests never touch the player's own file.
- [x] The existing test that a reset boots the game as from power-on passes unchanged.
- [x] Network games use the ROM's table and leave the file alone, or, if there are none yet, ticket 03 says so.
- [x] Parity is untouched: `mise run parity` reports what it did before.
- [x] The README says that high scores are kept, where the file is, and that deleting it brings the defaults back.
- [x] `mise run test` passes.

## Comments

**2026-12-29:** Built. The game has one hook for it, `HiscoresFilled`, which is NULL unless the shell sets it. The rest is in `src/shell.c`.

- `hiscores_data`, new, plays a short game with the ROM through the shell, types a name and ends it with END. It then leaves in each of the ways above, and also covers F3 at every frame of the power-on test, a file of the wrong size and a save that fails. `netplay_data` checks that both machines have the ROM's table, and that the file is left alone.
- By a one-off: the ranking in the attract mode showed the score on top after a restart, and a settings folder without write permission was logged and the table outlasted F3.
- Not tested by themselves: a full name of 8 letters and the time running out. They end the name entry in the same place as END.
- In a build with the slowdown, line 240 can come while an entry is being put in. Leaving at just that frame loses the score, as the table isn't whole then.

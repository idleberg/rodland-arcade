# 20: Audio output

Status: done

**What to build:** Milestone 1's ticket 11, piece 4: dev play is heard. One SDL audio stream per chip, fed from ticket 19's buffers and bound to one device, with MAME's routing and gains for the board, and the exact rates set through `SDL_SetAudioStreamFrequencyRatio`. The audio device paces the game (ADR 0013): at line 240 the shell queues the frame's audio, then waits while more than 3 frames are queued, a config key. With no audio device, SDL's timer paces as before. Volume is a menu setting, added here if ticket 15 is done, and by ticket 15 otherwise.

**Blocked by:** 13 (Dev play and the shell core), 19 (Chip audio).

- [x] By ear, dev play's music and effects match MAME's on `attract` and in play.
- [x] The game holds 56.19 Hz paced by the audio device, and falls back to the timer with no device.
- [x] `mise run test` passes.

## Comments

**2026-12-25, implementation:** the audio is `src/audio.c`, which `src/shell.c` calls at line 240: it queues the frame, shows the picture, then waits for the device.

- **The exact rates need more than `SDL_SetAudioStreamFrequencyRatio`.** SDL 3.4.18 rounds frequency × ratio down to whole Hz. So each frame gets the ratio for the Hz below or above, and they average to the exact rate. Over 20 simulated minutes the YM2151 stays within 0.02 ms of the OKIs, against 10 ms without it.
- **Config keys:** `volume`, 0 to 100 percent, default 100, which is MAME's level; and `audio_frames`, 1 to 10, default 3.
- **Volume** is a row in the main menu. Left and right change it by 10, and it's saved. The level is squared, for even steps by ear.
- **Silence first.** At the start, and whenever the queue has run dry (as while the menu is open), `audio_frames` frames of silence go in ahead of the game's audio. Otherwise a 60 Hz display would take about a second to fill the queue.
- **Short device buffers.** The shell asks for 256 samples at a time. SDL's default of 1,024 is longer than a frame at 48 kHz, so the frames would come unevenly.
- **A device that stops** without being unplugged holds the game for a second. Then the timer paces, without sound, until the device goes on. With no device at launch there's no sound until the next launch.
- **Checked against MAME:** all of `smoke` through the shell's streams to a file, against `-wavwrite` of the same recording. The levels match, left and right are the right way round, and the offset is constant to a sample over 79 seconds. The chips' gains come out as 0.80 and 0.30. `attract`'s first demo matched too. OKI #2 wasn't in either run; `test_shell` checks its level.
- **Pace on this Mac:** 56.190 Hz on the audio device and 56.191 Hz on the timer, over 1,740 frames, and the queue never ran dry. With SDL's simulated 60 Hz VSync it was 56.189 Hz. All of this was without a real window, at volume 0.
- **Still to check by hand:** the music and effects by ear, on `attract` and in play; the volume row; dev play in its real window with VSync on. Not run here: CI on Linux and Windows.

**2026-12-28, checked by hand:** the developer played the dev build in its window through to episode 1's ending, and the sound is fine.

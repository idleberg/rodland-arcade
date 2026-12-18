# 20: Audio output

Status: needs-triage

**What to build:** Milestone 1's ticket 11, piece 4: dev play is heard. One SDL audio stream per chip, fed from ticket 19's buffers and bound to one device, with MAME's routing and gains for the board, and the exact rates set through `SDL_SetAudioStreamFrequencyRatio`. The audio device paces the game (ADR 0013): at line 240 the shell queues the frame's audio, then waits while more than 3 frames are queued, a config key. With no audio device, SDL's timer paces as before. Volume is a menu setting, added here if ticket 15 is done, and by ticket 15 otherwise.

**Blocked by:** 13 (Dev play and the shell core), 19 (Chip audio).

- [ ] By ear, dev play's music and effects match MAME's on `attract` and in play.
- [ ] The game holds 56.19 Hz paced by the audio device, and falls back to the timer with no device.
- [ ] `mise run test` passes.

#ifndef AUDIO_H
#define AUDIO_H

/* The shell's audio (ADR 0013): the chips' frames go to the default audio device, which
   mixes them as the board does, and is the game's clock. */

/* Opens the device, to have so many frames queued ahead of it. With none, the rest does
   nothing. Comes after each SDL_Init. */
void audio_open(int frames);
/* From 0 to 100, in even steps by ear. 100 is the board's own level, 50 a quarter of it. */
void audio_volume(int percent);
/* Queues the frame in ChipsAudio. */
void audio_frame(void);
enum {
    AUDIO_NONE, /* no device, or a stuck one: something else has to pace */
    AUDIO_WAITED,
    AUDIO_LATE /* there was nothing to wait for */
};
/* Waits while too much is queued. Returns one of these. */
int audio_wait(void);

#endif

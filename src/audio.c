/* The shell's audio (ADR 0013), on SDL3. */
#include "audio.h"

#include <SDL3/SDL.h>

#include "chips.h"

#define SOUND_HZ 7000000.0
#define YM_FRAME 973 /* the whole samples in a frame of 124,575 sound cycles */
/* Just short of a frame, and the same time to the cycle on both chips. */
#define YM_SILENCE 924
#define OKI_SILENCE 512
#define YM_BYTES ((int)sizeof ChipsAudio.ym[0])
#define OKI_BYTES ((int)sizeof ChipsAudio.oki[0][0])
#define STUCK_NS SDL_NS_PER_SECOND

enum { YM, OKI1, OKI2, STREAMS };

static const struct {
    int cycles, channels;
    float gain; /* MAME's routes in megasys1.cpp; an OKI goes to both sides */
} Chip[STREAMS] = {
    {CHIPS_YM_CYCLES, 2, 0.80f}, {CHIPS_OKI_CYCLES, 1, 0.30f}, {CHIPS_OKI_CYCLES, 1, 0.30f}};

static SDL_AudioDeviceID Device; /* 0 is none */
static SDL_AudioStream *Stream[STREAMS];
static double Owed[STREAMS]; /* the part of a Hz each stream's rate is behind by */
static int Frames;
static bool Stuck; /* the device has stopped taking audio */

void audio_open(int frames)
{
    Frames = frames;
    Stuck = false;
    /* The queue is only as fine a clock as the device's buffer is short: SDL's default
       is longer than a frame. */
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "256");
    Device = 0;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        Device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    for (int i = 0; Device && i < STREAMS; i++) {
        SDL_AudioSpec spec = {SDL_AUDIO_F32, Chip[i].channels, (int)(SOUND_HZ / Chip[i].cycles)};
        Owed[i] = 0;
        Stream[i] = SDL_CreateAudioStream(&spec, &spec);
        if (!Stream[i] || !SDL_SetAudioStreamGain(Stream[i], Chip[i].gain))
            Device = 0;
    }
    if (!Device)
        SDL_Log("rodland: no sound: %s", SDL_GetError());
}

void audio_volume(int percent)
{
    float v = (float)percent / 100;
    if (Device)
        SDL_SetAudioDeviceGain(Device, v * v); /* squared, for even steps by ear */
}

/* SDL rounds a stream's rate down to whole Hz, even with a frequency ratio. So each frame
   gets the Hz below or above the chip's, which come to the exact rate over time. */
static void set_rates(void)
{
    for (int i = 0; i < STREAMS; i++) {
        double exact = SOUND_HZ / Chip[i].cycles;
        int hz = (int)exact;
        Owed[i] += exact - hz;
        bool up = Owed[i] >= 1;
        Owed[i] -= up;
        /* the half Hz keeps the product from being rounded down to the Hz below */
        SDL_SetAudioStreamFrequencyRatio(Stream[i], (float)((hz + up + 0.5) / hz));
    }
}

/* Starts the streams again, at the same moment, behind Frames frames of silence. */
static void prime(void)
{
    static const float Silence[YM_SILENCE][2];
    SDL_UnbindAudioStreams(Stream, STREAMS);
    for (int i = 0; i < STREAMS; i++) {
        SDL_ClearAudioStream(Stream[i]);
        for (int n = 0; n < Frames; n++)
            SDL_PutAudioStreamData(Stream[i], Silence,
                                   i == YM ? YM_SILENCE * YM_BYTES : OKI_SILENCE * OKI_BYTES);
    }
    SDL_BindAudioStreams(Device, Stream, STREAMS);
}

void audio_frame(void)
{
    if (!Device || Stuck)
        return;
    /* It ran dry, as while the menu's open. The resampler keeps the last few samples. */
    if (SDL_GetAudioStreamQueued(Stream[YM]) < YM_FRAME / 8 * YM_BYTES)
        prime();
    set_rates();
    SDL_PutAudioStreamData(Stream[YM], ChipsAudio.ym, ChipsAudio.ym_len * YM_BYTES);
    for (int i = 0; i < 2; i++)
        SDL_PutAudioStreamData(Stream[OKI1 + i], ChipsAudio.oki[i],
                               ChipsAudio.oki_len[i] * OKI_BYTES);
}

int audio_wait(void)
{
    if (!Device)
        return AUDIO_NONE;
    int how = AUDIO_LATE;
    Uint64 t0 = SDL_GetTicksNS();
    while (SDL_GetAudioStreamQueued(Stream[YM]) > Frames * YM_FRAME * YM_BYTES) {
        if (Stuck || SDL_GetTicksNS() - t0 > STUCK_NS) {
            if (!Stuck)
                SDL_Log(
                    "rodland: the audio device has stopped, so there's no sound until it goes on");
            Stuck = true;
            return AUDIO_NONE;
        }
        SDL_Delay(1);
        how = AUDIO_WAITED;
    }
    Stuck = false;
    return how;
}

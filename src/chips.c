/* The sound chips' audio, frame by frame (ADR 0011). */
#include "chips.h"

#include "oki.h"
#include "ym.h"

chips_audio ChipsAudio;
bool ChipsRender = true;

static int64_t YmAt, OkiAt[2]; /* samples rendered since power-on */
static const uint8_t *Rom[2];
static oki Oki[2];
static bool Ended; /* the frame in ChipsAudio is over */

/* Moves *at up to now. Returns the samples that takes, at most as many as a buffer has
   room for. */
static int advance(int64_t *at, int64_t now, int cycles, int room)
{
    int64_t n = now / cycles - *at;
    if (n <= 0)
        return 0;
    *at += n;
    return n < room ? (int)n : room;
}

/* The first samples of a frame clear the last one's. */
static void begin_frame(void)
{
    if (Ended)
        ChipsAudio.ym_len = ChipsAudio.oki_len[0] = ChipsAudio.oki_len[1] = 0;
    Ended = false;
}

static void ym_to(int64_t now)
{
    if (!ChipsRender)
        return;
    begin_frame();
    int *len = &ChipsAudio.ym_len;
    int n = advance(&YmAt, now, CHIPS_YM_CYCLES, CHIPS_YM_MAX - *len);
    ym_render(ChipsAudio.ym + *len, n);
    *len += n;
}

static void oki_to(unsigned chip, int64_t now)
{
    if (!ChipsRender)
        return;
    begin_frame();
    int *len = &ChipsAudio.oki_len[chip];
    int n = advance(&OkiAt[chip], now, CHIPS_OKI_CYCLES, CHIPS_OKI_MAX - *len);
    oki_render(&Oki[chip], ChipsAudio.oki[chip] + *len, n);
    *len += n;
}

static void reset(void)
{
    ym_reset();
    oki_reset(&Oki[0], Rom[0]);
    oki_reset(&Oki[1], Rom[1]);
}

void chips_power_on(const uint8_t *oki1, const uint8_t *oki2)
{
    Rom[0] = oki1, Rom[1] = oki2;
    YmAt = OkiAt[0] = OkiAt[1] = 0;
    Ended = true;
    begin_frame();
    reset();
}

static void render_to(int64_t now)
{
    ym_to(now);
    oki_to(0, now);
    oki_to(1, now);
}

void chips_reset(int64_t now)
{
    render_to(now);
    reset();
}

void chips_ym_write(unsigned port, uint8_t value, int64_t now)
{
    ym_to(now);
    ym_write(port, value, now);
}

void chips_oki_write(unsigned chip, uint8_t value, int64_t now)
{
    oki_to(chip, now);
    oki_write(&Oki[chip], value);
}

void chips_line240(int64_t now)
{
    render_to(now);
    Ended = true;
}

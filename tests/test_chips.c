/* The sound chips' audio (ADR 0011), driven as the sound program does, with samples
   of our own. No romset needed. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <string.h>

#include "chips.h"

#define SECOND 7000000 /* cycles */
#define OKI_SAMPLE 231
#define YM_SAMPLE 128

static uint8_t Samples[2][0x40000];

/* Phrase n of a chip: bytes of samples at start, two to a byte, the high nibble first. */
static void phrase(unsigned chip, unsigned n, uint32_t start, const uint8_t *bytes, uint32_t len)
{
    uint32_t stop = start + len - 1;
    uint8_t *entry = Samples[chip] + 8 * n;
    for (int i = 0; i < 3; i++) {
        entry[i] = (uint8_t)(start >> (16 - 8 * i));
        entry[3 + i] = (uint8_t)(stop >> (16 - 8 * i));
    }
    memcpy(Samples[chip] + start, bytes, len);
}

/* The two writes that start it. voices has a bit for each. */
static void play(unsigned chip, unsigned n, unsigned voices, unsigned attenuation, int64_t now)
{
    chips_oki_write(chip, (uint8_t)(0x80 | n), now);
    chips_oki_write(chip, (uint8_t)(voices << 4 | attenuation), now);
}

static void ym(uint8_t reg, uint8_t value, int64_t now)
{
    chips_ym_write(0, reg, now);
    chips_ym_write(1, value, now);
}

/* A loud note on channel 0's left, for good, keyed on at now. */
static void note(int64_t now)
{
    ym(0x20, 0x47, 0); /* left, four carriers */
    ym(0x28, 0x4A, 0);
    for (uint8_t op = 0; op < 32; op += 8) {
        ym(0x40 + op, 0x01, 0);
        ym(0x60 + op, 0x00, 0);
        ym(0x80 + op, 0x1F, 0);
        ym(0xE0 + op, 0x0F, 0);
    }
    ym(0x08, 0x78, now);
}

/* How loud the YM2151 gets on side 0 or 1 in samples [from, to). */
static float peak(int side, int from, int to)
{
    float p = 0;
    for (int i = from; i < to; i++)
        p = fmaxf(p, fabsf(ChipsAudio.ym[i][side]));
    return p;
}

/* An OKI's sample i, out of the 2048 of its 12 bits. */
static float level(unsigned chip, int i) { return ChipsAudio.oki[chip][i] * 2048; }

static void power_on(void) { chips_power_on(Samples[0], Samples[1]); }

static void test_frames_add_up_to_each_chips_native_rate(void)
{
    long ym = 0, oki1 = 0, oki2 = 0;
    power_on();
    for (int64_t frame = 1; frame * 124574 <= 2 * SECOND; frame++) {
        chips_line240(frame * 124574);
        ym += ChipsAudio.ym_len;
        oki1 += ChipsAudio.oki_len[0], oki2 += ChipsAudio.oki_len[1];
        assert(ChipsAudio.ym_len == 973 || ChipsAudio.ym_len == 974);
        assert(ChipsAudio.oki_len[0] == 539 || ChipsAudio.oki_len[0] == 540);
    }
    chips_line240(2 * SECOND);
    assert(ym + ChipsAudio.ym_len == 109375);
    assert(oki1 + ChipsAudio.oki_len[0] == 60606);
    assert(oki2 + ChipsAudio.oki_len[1] == 60606);
}

/* A step of s moves the level by s + s/2 + s/4 + s/8 for a 7, down for an F, and
   by s/8 for a 0. The steps start at 16, and 7 or F goes up eight of them: 34, 73, 157... */
static void test_a_phrase_is_decoded_as_the_oki_does(void)
{
    static const float Want[] = {30, 93, 229, 522, 1153, 2047, 2047, -863, -2048, -1854};
    phrase(0, 5, 0x3FF00, (const uint8_t[]){0x77, 0x77, 0x77, 0x7F, 0xF0}, 5);
    power_on();
    play(0, 5, 1, 0, 0);
    chips_line240(20 * OKI_SAMPLE);
    for (int i = 0; i < 10; i++)
        assert(level(0, i) == Want[i]);
    for (int i = 10; i < 20; i++)
        assert(level(0, i) == 0);
}

static void test_a_write_is_heard_from_its_own_sample_on(void)
{
    phrase(0, 1, 0x400, (const uint8_t[]){0x77, 0x77}, 2);
    power_on();
    play(0, 1, 1, 0, 100 * OKI_SAMPLE + 5);
    chips_line240(200 * OKI_SAMPLE);
    assert(level(0, 99) == 0 && level(0, 100) == 30 && level(0, 101) == 93);

    /* across line 240 */
    play(0, 1, 1, 0, 299 * OKI_SAMPLE);
    chips_line240(300 * OKI_SAMPLE);
    assert(level(0, 98) == 0 && level(0, 99) == 30);
    chips_line240(400 * OKI_SAMPLE);
    assert(level(0, 0) == 93 && level(0, 2) == 522 && level(0, 3) == 0);
}

static void test_a_voice_plays_at_its_attenuation(void)
{
    phrase(0, 1, 0x400, (const uint8_t[]){0x77, 0x77}, 2);
    power_on();
    play(0, 1, 1, 2, 0); /* 6 dB down */
    play(0, 1, 2, 9, 0); /* past the last step */
    chips_line240(10 * OKI_SAMPLE);
    assert(level(0, 0) == 15 && level(0, 1) == 46.5f);
}

static void test_voices_add_up_and_stop_one_by_one(void)
{
    phrase(0, 1, 0x400, (const uint8_t[]){0x77, 0x77}, 2);
    power_on();
    play(0, 1, 1, 0, 0);
    play(0, 1, 8, 0, 0);
    chips_oki_write(0, 8 << 3, 2 * OKI_SAMPLE);
    chips_line240(10 * OKI_SAMPLE);
    assert(level(0, 0) == 60 && level(0, 1) == 186 && level(0, 2) == 229);
}

static void test_a_voice_thats_playing_ignores_a_start(void)
{
    phrase(0, 1, 0x400, (const uint8_t[]){0x77, 0x77}, 2);
    power_on();
    play(0, 1, 1, 0, 0);
    play(0, 1, 1, 0, 2 * OKI_SAMPLE);
    chips_line240(10 * OKI_SAMPLE);
    assert(level(0, 2) == 229 && level(0, 3) == 522 && level(0, 4) == 0);
}

static void test_the_two_okis_have_their_own_samples_and_voices(void)
{
    phrase(0, 1, 0x400, (const uint8_t[]){0x77, 0x77}, 2);
    phrase(1, 1, 0x400, (const uint8_t[]){0xFF, 0xFF}, 2);
    power_on();
    play(1, 1, 1, 0, 0);
    chips_line240(10 * OKI_SAMPLE);
    assert(level(0, 0) == 0 && level(1, 0) == -30);
}

static void test_a_ym_note_is_heard_from_its_key_on_and_on_its_side(void)
{
    power_on();
    note(300 * YM_SAMPLE);
    chips_line240(900 * YM_SAMPLE);
    assert(ChipsAudio.ym_len == 900);
    assert(peak(0, 0, 300) == 0);
    assert(peak(0, 300, 900) > 0.1f && peak(0, 300, 900) <= 1);
    assert(peak(1, 0, 900) == 0);
}

static void test_a_reset_silences_every_chip_from_then_on(void)
{
    static const uint8_t Long[64] = {0x77, 0x08, 0x77, 0x08};
    phrase(0, 1, 0x400, Long, sizeof Long);
    power_on();
    note(0);
    play(0, 1, 1, 0, 0);
    chips_reset(20 * OKI_SAMPLE);
    chips_line240(100 * OKI_SAMPLE);
    assert(ChipsAudio.oki_len[0] == 100 && ChipsAudio.ym_len == 100 * OKI_SAMPLE / YM_SAMPLE);
    assert(level(0, 19) != 0 && level(0, 20) == 0 && level(0, 99) == 0);
    assert(peak(0, 0, 36) > 0 && peak(0, 40, ChipsAudio.ym_len) == 0);
}

static void test_power_on_starts_the_clock_and_the_frame_over(void)
{
    power_on();
    note(0);
    chips_line240(500 * YM_SAMPLE);
    note(600 * YM_SAMPLE);
    power_on();
    chips_line240(100 * YM_SAMPLE);
    assert(ChipsAudio.ym_len == 100 && peak(0, 0, 100) == 0);
}

static void test_with_rendering_off_there_is_no_audio(void)
{
    ChipsRender = false;
    power_on();
    note(0);
    play(0, 1, 1, 0, 0);
    chips_line240(500 * YM_SAMPLE);
    assert(!ChipsAudio.ym_len && !ChipsAudio.oki_len[0] && !ChipsAudio.oki_len[1]);
    ChipsRender = true;
}

int main(void)
{
    test_frames_add_up_to_each_chips_native_rate();
    test_a_phrase_is_decoded_as_the_oki_does();
    test_a_write_is_heard_from_its_own_sample_on();
    test_a_voice_plays_at_its_attenuation();
    test_voices_add_up_and_stop_one_by_one();
    test_a_voice_thats_playing_ignores_a_start();
    test_the_two_okis_have_their_own_samples_and_voices();
    test_a_ym_note_is_heard_from_its_key_on_and_on_its_side();
    test_a_reset_silences_every_chip_from_then_on();
    test_power_on_starts_the_clock_and_the_frame_over();
    test_with_rendering_off_there_is_no_audio();
    return 0;
}

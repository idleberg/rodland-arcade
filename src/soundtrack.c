/* The sound program's track engine: one track's timer-A tick, on an FM channel or
   an OKI voice, and the sequence words it plays (docs/research/sound-program.md).
   Charges as in soundprog.c. */
#include "soundprog.h"

#include <stdbool.h>

/* A track's fields. The words that start and stop it are read as such, but cleared
   as longs. */
enum {
    T_STARTED = 0x00, /* its note has been fetched */
    T_LEFT = 0x04,    /* timer-A ticks to the next, a long */
    T_SEQ = 0x08,     /* a long, null when it's idle */
    T_LEVEL = 0x0C,
    T_INSTRUMENT = 0x10, /* or the phrase */
    T_CURVE = 0x14,
    T_TRANSPOSE = 0x18, /* the instrument's */
    T_DETUNE = 0x1C,
    T_OCTAVE = 0x20,
    T_LFO_RESET = 0x24, /* before each note */
    T_DEPTH = 0x28,     /* loops open */
    T_PAN = 0x2C,
    T_KF = 0x3C,
    T_GATE = 0x40, /* timer-A ticks to the key-off */
    T_GATE_RATIO = 0x44,
    T_LOOPS = 0x48,  /* longs: passes left, then the start's address */
    T_RETURN = 0x88, /* longs */
    T_MARK = 0x8C,
    T_ROLLS = 0x90,     /* times the note is still struck again */
    T_ROLL_GATE = 0x94, /* longs, like all of the roll's */
    T_UNREAD_A8 = 0xA8,
    T_KF_SAVED = 0xB8,
    T_OPERATORS = 0xC0, /* that a key-on starts */
    T_UNREAD_C4 = 0xC4,
    T_SWEEP_STEP = 0xC8,
    T_SWEEP = 0xCC,      /* the pitch is moving */
    T_SWEEP_LEFT = 0xD0, /* timer-A ticks to its next step */
    T_TIE = 0xD8,        /* 1, or $101 once a note has been keyed on under it */
    T_GATE_SAVED = 0xDC,
    T_ROLL_TIME = 0xE0,
    T_ROLL_LEFT = 0xE4,
    T_ROLL_GATE_TIME = 0xEC,
    T_NOTE = 0xF0, /* the sequence word */
    T_SWEEP_TIME = 0xF4,
    T_LEVEL_SAVED = 0xFC,
    T_ENDED = 0x100,
    T_PAN_LEFT = 0x104,
    T_PAN_TIME = 0x108,
    T_AUTO_PAN = 0x10C,
    T_PAN_DELAY_LEFT = 0x110,
    T_PAN_DELAY = 0x114,
};

/* A group header's. */
enum { H_DELAY = 0x00, H_RAW = 0x04, H_TEMPO = 0x08, H_FADING = 0x0C };

/* An instrument's words, a track's copy at TRACK_VOICE_OFS: these, then OPERATORS of
   four times OPERATOR_SIZE. */
enum { I_CON = 0x00, I_FB = 0x02, I_PMS = 0x04, I_AMS = 0x06, I_TRANSPOSE = 0x08 };
#define OPERATORS 0x0Au
#define OPERATOR_SIZE 0x18u
#define INSTRUMENT_SIZE 0x6Au
enum { O_LEVEL = 0x0A, O_CURVES = 0x14 };

#define CARRIER_MASKS 0x0021A8u
#define DT1_CODES 0x0021BEu
#define LEVEL_CURVES 0x0021CEu
#define NOTE_PITCHES 0x0022CEu
#define DURATIONS 0x00238Eu
#define INSTRUMENTS 0x002400u

#define LAST_NOTE 0x8100u /* a sequence word above it is an opcode */
#define REST 0x8000u

/* What the original has in A6, A1, A0 and D7. */
typedef struct {
    uint32_t header, at, seq;
    uint16_t channel;
} track;

/* The original adds all of D2 where it has only just set its low word, so a loop's
   count, or a negative detune, ends up in the next roll's length. D1 and D3 are used
   the same way in set_duration and fm_set_pitch, but what comes before clears their
   high words, unless a note lasts 65,536 timer-A ticks, a loop is empty, or a roll of
   one tick plays in group 1 while it's muted. No sequence has the first two, and main
   never sends group 1 a code. */
uint16_t SndD2High;

static uint16_t get(const track *t, uint32_t field) { return snd_rd16(t->at + field); }
static void set(const track *t, uint32_t field, uint16_t v) { snd_wr16(t->at + field, v); }
static uint32_t get32(const track *t, uint32_t field) { return snd_rd32(t->at + field); }
static void set32(const track *t, uint32_t field, uint32_t v) { snd_wr32(t->at + field, v); }

/* A mulu's cycles on top of tools/charges': 2 for each bit set in its source. */
static unsigned mulu_cycles(uint16_t source)
{
    unsigned n = 0;
    for (; source; source &= source - 1u)
        n += 2;
    return n;
}

static uint32_t instrument(uint32_t at) { return at + snd_rd32(TRACK_VOICE_OFS); }

/* The FM side. */

/* $18C4 */
static void fm_key_off(uint16_t channel)
{
    snd_charge(0x0018C4, 38);
    snd_ym_write(0x08, channel & 7, channel);
    snd_charge(0x0018D0, 16);
}

/* $1818: unless group 1 is muted, or the last note is tied to this one. */
static void fm_key_on(const track *t)
{
    snd_charge(0x001818, 26);
    if (!snd_rd16(G1_MUTED)) {
        snd_charge(0x001822, 2 + 22);
        if (get(t, T_TIE)) {
            snd_charge(0x00182A, 2 + 38);
            if (get(t, T_TIE) & 0xFF00) {
                snd_charge(0x001864, 16);
                return;
            }
            snd_charge(0x00183A, 2 + 26);
            snd_charge(0x00184C, 16);
            set(t, T_TIE, 0x101);
        }
        snd_charge(0x001852, 50);
        snd_ym_write(0x08, (t->channel & 7) | get(t, T_OPERATORS), t->channel);
    }
    snd_charge(0x001864, 16);
}

/* Operator n's level to register reg, blocks from blk: its own, the curve's, and on a
   carrier the track's and the group's. d2 is the high word the original adds to its
   table offsets: nonzero, they miss the tables and hit the RAM. */
static void fm_op_level(uint32_t blk, uint32_t at, uint16_t channel, uint32_t op, uint16_t reg,
                        unsigned n, uint16_t d2)
{
    uint32_t high = (uint32_t)d2 << 16;
    uint16_t curve =
        (uint16_t)((snd_rd16(op + O_CURVES) & 7) << 5 | (snd_rd16(at + T_CURVE) & 15) << 1);
    uint16_t level =
        (uint16_t)(0x7F - snd_rd16(op + O_LEVEL) + snd_rd16(LEVEL_CURVES + (high | curve)));
    if (level >= 0x80) {
        snd_charge(blk, 2 + 8);
        level = 0x7F;
    }
    snd_charge(blk + 0x04, 68);
    if (snd_rd16(CARRIER_MASKS + (high | snd_rd16(CUR_CON) * 2u)) >> n & 1) {
        snd_charge(blk + 0x1C, 2 + 28);
        level += snd_rd16(at + T_LEVEL) + snd_rd16(FM_LEVEL_OFS);
    }
    snd_charge(blk + 0x26, 18);
    if (level >= 0x80) {
        snd_charge(blk + 0x2E, 2 + 8);
        level = 0x7F;
    }
    snd_charge(blk + 0x32, 18);
    snd_ym_write(reg, level, channel);
}

/* The registers' offsets of the four operators, in the order the program has them. */
static const uint8_t OpRegs[4] = {0x40, 0x50, 0x48, 0x58};

/* $1F2E */
void snd_fm_set_volume(uint32_t at, uint16_t channel)
{
    snd_charge(0x001F2E, 70);
    uint32_t op = instrument(at);
    uint16_t con = snd_rd16(op + I_CON);
    if (con) {
        snd_charge(0x001F48, 2 + 4);
        con--;
    }
    snd_charge(0x001F4A, 70);
    snd_wr16(CUR_CON, con & 7);
    op += OPERATORS;
    for (unsigned n = 0; n < 4; n++, op += OPERATOR_SIZE) {
        if (n)
            snd_charge(0x001F5C + 8 * n, 26);
        snd_charge(0x001F7E, 178); /* fm_set_op_level */
        SndD2High = 0;
        fm_op_level(0x001FC0, at, channel, op, (uint16_t)(OpRegs[n] + (channel & 7) + 0x20), n, 0);
        snd_charge(0x001FF6, 36);
    }
    snd_charge(0x001F7C, 16);
}

/* Pan, feedback and connection, blocks from blk. */
static void fm_pan_fb_con(uint32_t blk, uint32_t at, uint16_t channel)
{
    uint32_t ins = instrument(at);
    uint16_t con = snd_rd16(ins + I_CON);
    snd_charge(blk, 26);
    if (con) {
        snd_charge(blk + 0x08, 2 + 4);
        con--;
    }
    con &= 7;
    snd_charge(blk + 0x0A, 98);
    snd_wr16(CUR_CON, con);
    snd_ym_write((uint16_t)(0x20 + channel),
                 (uint16_t)(snd_rd16(ins + I_FB) << 3 | con | snd_rd16(at + T_PAN)), channel);
}

/* $17DE */
static void write_pan_fb_con(const track *t)
{
    snd_charge(0x0017DE, 36);
    fm_pan_fb_con(0x0017E8, t->at, t->channel);
    snd_charge(0x001814, 28);
}

/* $16E8 */
static void load_operator(uint32_t at, uint16_t channel, uint32_t op, unsigned n)
{
    uint16_t reg = (uint16_t)(OpRegs[n] + (channel & 7));
    int detune = (int8_t)snd_rd16(op + 0x10);
    snd_charge(0x0016E8, 136);
    SndD2High = detune < 0 ? 0xFFFF : 0;
    snd_ym_write(
        reg,
        (uint16_t)(snd_rd16(op + 0x0C) | (snd_rd16(DT1_CODES + (uint32_t)(detune * 2)) & 7) << 4),
        channel);
    snd_charge(0x001718, 146);
    fm_op_level(0x00174E, at, channel, op, reg + 0x20, n, SndD2High);
    snd_charge(0x001784, 68);
    snd_ym_write(reg + 0x40, (uint16_t)(snd_rd16(op) | snd_rd16(op + 0x12) << 6), channel);
    snd_charge(0x001796, 74);
    snd_ym_write(reg + 0x60, (uint16_t)(snd_rd16(op + 0x02) | snd_rd16(op + 0x16) << 7), channel);
    snd_charge(0x0017AA, 72);
    snd_ym_write(reg + 0x80, (uint16_t)(snd_rd16(op + 0x06) | snd_rd16(op + 0x0E) << 6), channel);
    snd_charge(0x0017BE, 76);
    snd_ym_write(reg + 0xA0, (uint16_t)(snd_rd16(op + 0x08) | (15 - snd_rd16(op + 0x04)) << 4),
                 channel);
    snd_charge(0x0017D6, 32);
}

/* $1676: the track's copy of its instrument, to the chip. */
static void load_registers(uint32_t at, uint16_t channel)
{
    uint32_t ins = instrument(at);
    fm_pan_fb_con(0x001676, at, channel);
    snd_charge(0x0016A2, 68);
    snd_ym_write((uint16_t)(0x38 + channel),
                 (uint16_t)(snd_rd16(ins + I_AMS) | snd_rd16(ins + I_PMS) << 4), channel);
    snd_charge(0x0016B6, 66);
    snd_wr16(at + T_TRANSPOSE, snd_rd16(ins + I_TRANSPOSE));
    for (unsigned n = 0; n < 4; n++) {
        if (n)
            snd_charge(0x0016C4 + 8 * n, 26);
        load_operator(at, channel, ins + OPERATORS + n * OPERATOR_SIZE, n);
    }
    snd_charge(0x0016E4, 28);
}

/* $166C */
static void load_instrument(const track *t)
{
    snd_charge(0x00166C, 36);
    load_registers(t->at, t->channel);
}

/* $165A: another group's track, on the same channel. */
static void restore_instrument(uint32_t at, uint16_t channel)
{
    snd_charge(0x00165A, 52);
    load_registers(at, channel);
}

/* $20B0 */
static void fm_set_kf(const track *t)
{
    snd_charge(0x0020B0, 58);
    snd_ym_write((t->channel & 7) + 0x30, get(t, T_KF) & 0xFF, t->channel);
    snd_charge(0x0020C6, 16);
}

/* $205C */
static void fm_set_pitch(const track *t)
{
    uint32_t pitch = NOTE_PITCHES + 2u * (get(t, T_NOTE) >> 8);
    snd_charge(0x00205C, 98);
    SndD2High = 0;
    if (get(t, T_OCTAVE)) {
        snd_charge(0x00207A, 2 + 54);
        pitch += (uint16_t)(get(t, T_OCTAVE) * 24);
    }
    snd_charge(0x002088, 22);
    if (get(t, T_TRANSPOSE)) {
        snd_charge(0x002090, 2 + 22);
        pitch += (uint32_t)((int16_t)get(t, T_TRANSPOSE) * 2);
    }
    snd_charge(0x002096, 22);
    if (get(t, T_DETUNE)) {
        snd_charge(0x00209E, 2 + 22);
        pitch += (uint32_t)((int16_t)get(t, T_DETUNE) * 2);
    }
    snd_charge(0x0020A4, 38);
    snd_ym_write((uint16_t)(t->channel + 0x28), snd_rd16(pitch), t->channel);
    fm_set_kf(t);
}

/* Both kinds of track. */

/* $218C: a track that has ended stays idle. */
static void store_seq_ptr(const track *t)
{
    snd_charge(0x00218C, 22);
    if (get(t, T_ENDED)) {
        snd_charge(0x00219E, 40);
        set32(t, T_SEQ, 0);
    } else {
        snd_charge(0x002194, 2 + 28);
        set32(t, T_SEQ, t->seq);
        snd_charge(0x0021A6, 16);
    }
}

/* The nearest track that plays on this one's channel in the groups before it, or up,
   after it, blocks from blk; 0 for none. The original tests the high word of the
   sequence's address, so one below $10000 doesn't count. */
static uint32_t find_playing(const track *t, uint32_t blk, bool up)
{
    uint32_t other = t->at;
    for (;;) {
        snd_charge(blk, 46);
        other += up ? snd_rd32(GROUP_SIZE) : 0u - snd_rd32(GROUP_SIZE);
        if (up ? other > G1_TRACKS + 8 * 0x1F4 : other < SND_RAM)
            return 0;
        snd_charge(blk + 0x10, 2 + 22);
        if (snd_rd16(other + T_SEQ)) {
            snd_charge(blk + 0x16, -2 + 38);
            return other;
        }
    }
}

/* $1C5A: stops a track, and gives its channel the instrument of another that plays on
   it, but at this one's volume. */
static void release_track(const track *t)
{
    uint32_t blk = 0x001C62;
    snd_charge(0x001C5A, 48);
    set32(t, T_SEQ, 0);
    set32(t, T_STARTED, 0);
    uint32_t other = find_playing(t, blk, false);
    if (!other) {
        snd_charge(0x001C98, 4);
        blk = 0x001C9A;
        other = find_playing(t, blk, true);
    }
    if (!other)
        snd_charge(0x001CCA, 12);
    else if (snd_rd16(RESTORE_PENDING)) {
        snd_charge(0x001CD0, 38);
        snd_wr16(RESTORE_PENDING, 0);
        restore_instrument(other, t->channel);
        snd_charge(0x001CDA, 18);
        snd_fm_set_volume(t->at, t->channel);
        snd_charge(0x001CDE, 12);
    } else {
        snd_charge(blk + 0x24, 2 + 20);
        restore_instrument(other, t->channel);
        snd_charge(blk + 0x2A, 20);
        snd_fm_set_volume(t->at, t->channel);
        snd_charge(blk + 0x30, 12);
    }
    snd_charge(0x001F26, 12);
    store_seq_ptr(t);
}

/* From a command, which gives the track its next sequence itself. */
void snd_release_track(uint32_t at, uint16_t channel)
{
    track t = {0, at, 0, channel};
    release_track(&t);
}

/* seq_opcode's opcodes, each with the block that tests for it, in that order. */
static const struct {
    uint8_t op;
    uint16_t test;
} Opcodes[] = {
    {0xA3, 0x193E}, {0xF6, 0x195E}, {0xF7, 0x198C}, {0xB3, 0x19D2}, {0xB0, 0x1A08}, {0xB1, 0x1A2E},
    {0xE0, 0x1A44}, {0xE1, 0x1A5E}, {0xE2, 0x1A78}, {0xE3, 0x1A92}, {0xE4, 0x1AAC}, {0xE5, 0x1AC2},
    {0xB5, 0x1AE4}, {0xF2, 0x1B00}, {0xB2, 0x1B1A}, {0xF4, 0x1B30}, {0xB4, 0x1B4C}, {0xF0, 0x1B68},
    {0x19, 0x1B7C}, /* no opcode is below $81 */
    {0xBA, 0x1B94}, {0xBC, 0x1BAC}, {0xA4, 0x1BC6}, {0xB7, 0x1BE8}, {0xB8, 0x1C02}, {0xF8, 0x1C1A},
    {0xF9, 0x1C30}, {0xF5, 0x1C44}, {0xB9, 0x1CEA}, {0xE6, 0x1D36}, {0xA7, 0x1D9A}, {0xE7, 0x1DB0},
    {0xE8, 0x1DF8}, {0xE9, 0x1E10}, {0xEA, 0x1E2A}, {0xEB, 0x1E44}, {0xB6, 0x1E5E}, {0xBD, 0x1E74},
    {0xEC, 0x1E96}, {0xED, 0x1EAC}, {0xEE, 0x1EC0},
};
enum { OPCODES = sizeof Opcodes / sizeof *Opcodes, OPCODE_F5 = 26 };

/* An opcode that sets a field, and one that writes a register. */
static void op_set(const track *t, uint32_t blk, unsigned cycles, uint32_t field, uint16_t v)
{
    snd_charge(blk, 2 + cycles);
    set(t, field, v);
}

static void op_ym_write(const track *t, uint32_t blk, uint16_t reg, uint16_t v)
{
    snd_charge(blk, 2 + 34);
    snd_ym_write(reg, v, t->channel);
    snd_charge(blk + 0x0C, 12);
}

/* A4 and BD: a level offset for a whole kind of track. 0 also restores the track's
   level. */
static void op_level_offset(const track *t, uint32_t blk, uint32_t offset, uint16_t v)
{
    snd_charge(blk, 2 + 18);
    if (!v) {
        snd_charge(blk + 0x08, 2 + 20);
        set(t, T_LEVEL, get(t, T_LEVEL_SAVED));
    }
    snd_charge(blk + 0x0E, 28);
    snd_wr16(offset, v);
}

/* B3: takes instrument n. */
static void op_instrument(const track *t, uint16_t n)
{
    uint32_t from = INSTRUMENTS + n * INSTRUMENT_SIZE, to = instrument(t->at);
    snd_charge(0x0019DA, 2 + 124 + mulu_cycles(INSTRUMENT_SIZE));
    set(t, T_INSTRUMENT, n);
    for (uint32_t i = 0; i < INSTRUMENT_SIZE; i += 2) {
        snd_charge(0x0019FC, 28);
        snd_wr16(to + i, snd_rd16(from + i));
    }
    snd_charge(0x001A02, -2 + 12);
}

/* E6: the carriers' levels. */
static void op_carrier_levels(const track *t, uint16_t v)
{
    uint32_t ins = instrument(t->at);
    uint16_t con = snd_rd16(ins + I_CON);
    snd_charge(0x001D3E, 2 + 58);
    if (con) {
        snd_charge(0x001D52, 2 + 4);
        con--;
    }
    snd_charge(0x001D54, 68);
    for (unsigned n = 0; n < 4; n++) {
        if (n)
            snd_charge(0x001D64 + 0x0C * n, 20);
        if (snd_rd16(CARRIER_MASKS + 2u * (con & 7)) >> n & 1) {
            snd_charge(0x001D6C + 0x0C * n, 2 + 12);
            snd_wr16(ins + 0x12 + n * OPERATOR_SIZE, v);
        }
    }
    snd_charge(0x001D94, 12);
}

/* E7: any word of operator n, from 1. */
static void op_operator_field(track *t, uint16_t n)
{
    snd_charge(0x001DB8, 2 + 130 + mulu_cycles(OPERATOR_SIZE));
    t->seq += 2;
    uint16_t v = snd_rd16(t->seq);
    snd_charge(0x001DD8, 42);
    snd_charge(0x001DD4, 10);
    snd_charge(0x001DE2, 60);
    snd_wr16(instrument(t->at) + OPERATORS + (uint16_t)(n - 1) * OPERATOR_SIZE + 2u * (v >> 8),
             v & 0xFF);
}

/* E8 to EB: one of the instrument's first four words. */
static void op_instrument_field(const track *t, uint32_t blk, uint32_t field, uint16_t n)
{
    snd_charge(blk, 2 + 30);
    snd_charge(0x001DD8, 42);
    snd_charge(blk + 0x08, field ? 24 : 20);
    snd_wr16(instrument(t->at) + field, (uint16_t)(n - 1));
}

/* B9: the pitch starts to move, or goes back and stays. */
static void op_sweep(track *t)
{
    snd_charge(0x001CF2, 2 + 30);
    t->seq += 2;
    uint16_t v = snd_rd16(t->seq);
    if (!v) {
        snd_charge(0x001CFC, 2 + 48);
        set(t, T_KF, get(t, T_KF_SAVED));
        set(t, T_SWEEP, 0);
        return;
    }
    snd_charge(0x001D0C, 130);
    set(t, T_KF_SAVED, get(t, T_KF));
    set(t, T_SWEEP, v & 0xFF);
    set(t, T_UNREAD_C4, v & 0xFF);
    set(t, T_SWEEP_STEP, v & 0xFF);
    set(t, T_SWEEP_LEFT, v >> 8);
    set(t, T_SWEEP_TIME, v >> 8);
}

/* EE: the pan starts to swing after a delay, or stops. True if it stops. */
static bool op_auto_pan(track *t, uint16_t delay)
{
    snd_charge(0x001EC8, 2 + 68);
    set(t, T_PAN_DELAY_LEFT, delay);
    set(t, T_PAN_DELAY, delay);
    set(t, T_PAN, 0xC0);
    load_instrument(t);
    snd_charge(0x001EE0, 30);
    t->seq += 2;
    uint16_t v = snd_rd16(t->seq);
    if (v) {
        snd_charge(0x001EEA, 2 + 48);
        set(t, T_PAN_LEFT, v);
        set(t, T_PAN_TIME, v);
        set(t, T_AUTO_PAN, v);
        return false;
    }
    snd_charge(0x001EFC, 44);
    set(t, T_PAN, 0xC0);
    set(t, T_AUTO_PAN, 0);
    return true;
}

/* F7: back to the loop's start, or on after its last pass. True if it goes back. */
static bool op_loop_end(track *t)
{
    uint32_t slot = t->at + T_LOOPS + (uint32_t)(int16_t)((get(t, T_DEPTH) - 1) * 4);
    uint32_t left = (snd_rd32(slot) & 0xFF000000u) - 0x01000000u;
    snd_charge(0x001994, 2 + 86);
    if (!left) {
        snd_charge(0x0019B0, 2 + 28);
        set(t, T_DEPTH, get(t, T_DEPTH) - 1);
        return false;
    }
    snd_charge(0x0019BA, 76);
    t->seq = snd_rd32(slot) & 0xFFFFFF;
    snd_wr32(slot, t->seq | left);
    SndD2High = (uint16_t)((t->seq | left) >> 16);
    return true;
}

/* $193E: runs word, tested for from Opcodes[first] on, and moves on to the next. */
static void seq_opcode(track *t, uint16_t word, unsigned first)
{
    enum { JUMPED, NEXT, RELOAD } then = NEXT; /* RELOAD: the instrument has changed */
    uint16_t v = word & 0xFF, op = word >> 8;
    for (unsigned i = first; i < OPCODES; i++) {
        snd_charge(Opcodes[i].test, i ? 18 : 30);
        if (Opcodes[i].op == op)
            break;
    }
    switch (op) {
    case 0xA3:
        snd_charge(0x00194C, 2 + 48);
        t->seq += 2;
        snd_wr16(t->header + H_TEMPO, snd_rd16(t->seq));
        break;
    case 0xA4:
        op_level_offset(t, 0x001BCE, FM_LEVEL_OFS, v);
        break;
    case 0xA7:
        op_set(t, 0x001DA2, 32, T_OPERATORS, v);
        break;
    case 0xB0:
        snd_charge(0x001A10, 2 + 30);
        if (snd_rd16(t->header + H_FADING))
            break;
        snd_charge(0x001A1C, 2 + 42);
        set(t, T_LEVEL, v & 0x7F);
        set(t, T_LEVEL_SAVED, v & 0x7F);
        snd_fm_set_volume(t->at, t->channel);
        snd_charge(0x001A28, 12);
        break;
    case 0xB1:
        op_set(t, 0x001A36, 32, T_OCTAVE, v & 7);
        break;
    case 0xB2:
        op_set(t, 0x001B22, 32, T_GATE_RATIO, v & 15);
        break;
    case 0xB3:
        op_instrument(t, v);
        then = RELOAD;
        break;
    case 0xB4:
        op_set(t, 0x001B54, 40, T_PAN, v);
        write_pan_fb_con(t);
        snd_charge(0x001B62, 12);
        break;
    case 0xB5:
        op_set(t, 0x001AEC, 56, T_KF, (uint16_t)(v << 3));
        set(t, T_KF_SAVED, (uint16_t)(v << 3));
        break;
    case 0xB6:
        op_set(t, 0x001E66, 32, T_DETUNE, v);
        break;
    case 0xB7:
        op_set(t, 0x001BF0, 48, T_TIE, 1);
        set(t, T_GATE_SAVED, get(t, T_GATE_RATIO));
        break;
    case 0xB8:
        op_set(t, 0x001C0A, 56, T_GATE_RATIO, get(t, T_GATE_SAVED));
        set32(t, T_TIE, 0);
        break;
    case 0xB9:
        op_sweep(t);
        break;
    case 0xBA:
        op_set(t, 0x001B9C, 44, T_UNREAD_A8, (uint16_t)(v << 3));
        break;
    case 0xBC:
        op_set(t, 0x001BB4, 38, T_CURVE, v & 15);
        snd_fm_set_volume(t->at, t->channel);
        snd_charge(0x001BC0, 12);
        break;
    case 0xBD:
        op_level_offset(t, 0x001E7C, OKI_LEVEL_OFS, v);
        break;
    case 0xE0:
        op_ym_write(t, 0x001A4C, 0x18, v);
        break;
    case 0xE1:
        op_ym_write(t, 0x001A66, 0x1B, v & 3);
        break;
    case 0xE2:
        op_ym_write(t, 0x001A80, 0x19, v & 0x7F);
        break;
    case 0xE3:
        op_ym_write(t, 0x001A9A, 0x19, word | 0x80);
        break;
    case 0xE4:
        op_set(t, 0x001AB4, 32, T_LFO_RESET, v);
        break;
    case 0xE5:
        snd_charge(0x001ACA, 2 + 42);
        snd_ym_write(0x0F, (v & 0x9F) | 0x80, t->channel);
        snd_charge(0x001ADA, 18);
        load_instrument(t);
        snd_charge(0x001ADE, 12);
        break;
    case 0xE6:
        op_carrier_levels(t, v);
        then = RELOAD;
        break;
    case 0xE7:
        op_operator_field(t, v);
        then = RELOAD;
        break;
    case 0xE8:
        op_instrument_field(t, 0x001E00, I_CON, v & 15);
        then = RELOAD;
        break;
    case 0xE9:
        op_instrument_field(t, 0x001E18, I_FB, v & 15);
        then = RELOAD;
        break;
    case 0xEA:
        op_instrument_field(t, 0x001E32, I_PMS, v & 15);
        then = RELOAD;
        break;
    case 0xEB:
        op_instrument_field(t, 0x001E4C, I_AMS, v & 15);
        then = RELOAD;
        break;
    case 0xEC:
        snd_charge(0x001E9E, 2 + 36);
        snd_wr32(t->header + H_RAW, 1);
        break;
    case 0xED:
        snd_charge(0x001EB4, 2 + 32);
        snd_wr32(t->header + H_DELAY, 1);
        break;
    case 0xEE:
        if (op_auto_pan(t, v))
            then = RELOAD;
        break;
    case 0xF0:
        snd_charge(0x001B70, 2 + 36);
        t->seq = snd_rd32(t->seq + 2);
        then = JUMPED;
        break;
    case 0xF2:
        snd_charge(0x001B08, 2 + 56);
        set32(t, T_RETURN, t->seq + 2);
        t->seq = snd_rd32(t->seq + 2);
        then = JUMPED;
        break;
    case 0xF4:
        snd_charge(0x001B38, 2 + 56);
        t->seq = get32(t, T_RETURN) & 0xFFFFFF;
        SndD2High = (uint16_t)(t->seq >> 16);
        t->seq += 4;
        then = JUMPED;
        break;
    case 0xF5:
        snd_charge(0x001C4C, 2 + 36);
        snd_wr16(RESTORE_PENDING, 1);
        set(t, T_ENDED, 1);
        release_track(t);
        return;
    case 0xF6:
        snd_charge(0x001966, 2 + 172);
        set(t, T_DEPTH, get(t, T_DEPTH) + 1);
        t->seq += 2;
        snd_wr32(t->at + T_LOOPS + (uint32_t)(int16_t)((get(t, T_DEPTH) - 1) * 4),
                 t->seq | (uint32_t)v << 24);
        then = JUMPED;
        break;
    case 0xF7:
        if (op_loop_end(t))
            then = JUMPED;
        break;
    case 0xF8:
        snd_charge(0x001C22, 2 + 40);
        t->seq += 2;
        set32(t, T_MARK, t->seq);
        then = JUMPED;
        break;
    case 0xF9:
        snd_charge(0x001C38, 2 + 32);
        t->seq = get32(t, T_MARK);
        then = JUMPED;
        break;
    default:
        snd_charge(0x001F0E, 20);
        t->seq += 2;
        then = JUMPED;
        break;
    }
    if (then == RELOAD) {
        snd_charge(0x001F16, 18);
        load_instrument(t);
    }
    if (then != JUMPED) {
        snd_charge(0x001F1A, 26); /* tests CMD_NONZERO, which timer_tick has set */
        snd_charge(0x001F24, 2 + 8);
        t->seq += 2;
    }
    snd_charge(0x001F26, 12);
    store_seq_ptr(t);
}

/* $20C8: how long the note just fetched lasts, in timer-A ticks. */
static void set_duration(const track *t)
{
    uint16_t d = get(t, T_NOTE) & 0xFF, tempo = snd_rd16(t->header + H_TEMPO);
    snd_charge(0x0020C8, 62);
    set(t, T_ROLLS, 0);
    if (!snd_rd32(t->header + H_RAW)) {
        snd_charge(0x0020DE, 2 + 18);
        if (d >= 0x0C) {
            snd_charge(0x0020E6, 2 + 16);
            set(t, T_ROLLS, 3);
        }
        snd_charge(0x0020EC, 36);
        d = snd_rd16(DURATIONS + 2u * d);
    }
    snd_charge(0x0020F8, 78 + mulu_cycles(tempo));
    set32(t, T_LEFT, (uint32_t)d * tempo);
}

/* $18D2, after set_duration: when the note is keyed off, and for one that rolls,
   when it's struck again. */
static void set_gate(const track *t)
{
    uint16_t ratio = get(t, T_GATE_RATIO);
    snd_charge(0x0018D2, 22);
    if (get(t, T_ROLLS)) {
        uint16_t tempo = snd_rd16(t->header + H_TEMPO);
        uint32_t time = snd_rd16(DURATIONS + 2u * (get(t, T_NOTE) & 0xFF) + 0x0C) * (uint32_t)tempo;
        time += (uint32_t)SndD2High << 16 | tempo >> 1;
        SndD2High = (uint16_t)(time >> 16);
        snd_charge(0x0018DA, 2 + 158 + mulu_cycles(tempo));
        set32(t, T_ROLL_TIME, time);
        set32(t, T_ROLL_LEFT, time);
        uint16_t sixteenth = (uint16_t)time >> 4;
        if (!sixteenth) {
            snd_charge(0x0018FE, 2 + 8);
            sixteenth = 1;
        }
        snd_charge(0x001902, 22);
        uint32_t gate = time & 0xFFFF0000u;
        if (ratio) {
            snd_charge(0x00190A, 2 + 38 + mulu_cycles(sixteenth));
            gate = (uint32_t)sixteenth * ratio;
        }
        snd_charge(0x00190C, 44);
        set32(t, T_ROLL_GATE, gate);
        set32(t, T_ROLL_GATE_TIME, gate);
        snd_charge(0x00193C, 16);
        return;
    }
    uint16_t gate = get(t, T_LEFT + 2);
    snd_charge(0x00191A, 42);
    if (ratio) {
        snd_charge(0x001928, 2 + 24);
        gate >>= 4;
        if (gate) {
            snd_charge(0x00192E, 2 + 50 + mulu_cycles(ratio));
            gate = (uint16_t)(gate * ratio);
        } else {
            snd_charge(0x001936, 4);
            gate = ratio;
        }
    }
    snd_charge(0x001938, 28);
    set(t, T_GATE, gate);
}

/* The FM tracks. */

/* $12DA: runs the sequence up to its next note or rest, and starts it. */
static void fm_fetch(track *t)
{
    uint16_t word;
    for (;;) {
        snd_charge(0x0012DA, 26);
        if (get32(t, T_ENDED)) {
            snd_charge(0x0012E2, 2 + 26);
            if (!get32(t, T_SEQ)) { /* not in a roll that starts as the track ends */
                snd_charge(0x0012EA, 2 + 16);
                return;
            }
        }
        snd_charge(0x0012EC, 58);
        word = snd_rd16(t->seq);
        set(t, T_NOTE, word);
        set32(t, T_SEQ, t->seq);
        if (word <= LAST_NOTE)
            break;
        snd_charge(0x001300, 2 + 20);
        seq_opcode(t, word, 0);
        snd_charge(0x001306, 12);
    }
    snd_charge(0x00130C, 44);
    if ((word & 0xFF00) != REST) {
        snd_charge(0x00131E, 2 + 22);
        if (get(t, T_LFO_RESET)) {
            snd_charge(0x001326, 2 + 38);
            snd_ym_write(0x01, 2, t->channel);
            snd_charge(0x001334, 22);
            snd_ym_write(0x01, 0, t->channel);
            snd_charge(0x00133A, 24);
        }
        snd_charge(0x001344, 18);
        snd_fm_set_volume(t->at, t->channel);
        snd_charge(0x001348, 18);
        fm_set_pitch(t);
        snd_charge(0x00134C, 18);
        fm_key_on(t);
        snd_charge(0x001350, 10);
    } else {
        snd_charge(0x001354, 22);
        if (get(t, T_ROLLS)) {
            snd_charge(0x001376, 16);
            return;
        }
        snd_charge(0x00135C, 2 + 18);
        set_duration(t);
        snd_charge(0x001360, 18);
        fm_key_off(t->channel);
        snd_charge(0x001364, 12);
    }
    snd_charge(0x00136A, 26); /* tests T_SEQ, set above */
    snd_charge(0x001372, 2 + 16);
    set32(t, T_SEQ, t->seq);
    snd_charge(0x001376, 16);
}

/* $2102: the note's key-offs, and striking it again. */
static void fm_roll_step(track *t)
{
    snd_charge(0x002102, 26);
    if (get32(t, T_ROLL_GATE)) {
        snd_charge(0x00210A, 2 + 34);
        set32(t, T_ROLL_GATE, get32(t, T_ROLL_GATE) - 1);
        if (!get32(t, T_ROLL_GATE)) {
            snd_charge(0x002112, 2 + 18);
            fm_key_off(t->channel);
        }
    }
    snd_charge(0x002116, 34);
    set32(t, T_ROLL_LEFT, get32(t, T_ROLL_LEFT) - 1);
    if (!get32(t, T_ROLL_LEFT)) {
        snd_charge(0x00211E, 2 + 26);
        set(t, T_ROLLS, get(t, T_ROLLS) - 1);
        if (get(t, T_ROLLS)) {
            snd_charge(0x002126, 2 + 100);
            set32(t, T_ROLL_GATE, get32(t, T_ROLL_GATE_TIME));
            set32(t, T_ROLL_LEFT, get32(t, T_ROLL_TIME));
            set32(t, T_SEQ, t->seq);
            t->seq += 2;
            fm_fetch(t);
        }
    }
    snd_charge(0x00213E, 32);
    set32(t, T_SEQ, t->seq);
}

/* $1234: a step of the pitch, up by the low byte or, from $80 on, down. */
static void fm_pitch_sweep(const track *t)
{
    snd_charge(0x001234, 26);
    set(t, T_SWEEP_LEFT, get(t, T_SWEEP_LEFT) - 1);
    if (!get(t, T_SWEEP_LEFT)) {
        uint16_t step = get(t, T_SWEEP_STEP), kf = (uint16_t)(step + get(t, T_KF));
        snd_charge(0x00123C, 2 + 62);
        set(t, T_SWEEP_LEFT, get(t, T_SWEEP_TIME));
        if (step < 0x80) {
            snd_charge(0x001252, 2 + 22);
            if (kf < 0x40) {
                snd_charge(0x00125C, 2 + 30);
                set(t, T_KF, kf);
                fm_set_kf(t);
                snd_charge(0x001264, 12);
            } else { /* the next semitone, up to $5F */
                uint16_t note = (uint16_t)(get(t, T_NOTE) + 0x100);
                snd_charge(0x00126A, 58);
                set(t, T_KF, kf - 0x3F);
                if (note > 0x5F00) {
                    snd_charge(0x001282, 2 + 8);
                    note = 0x5F00;
                }
                snd_charge(0x001286, 30);
                set(t, T_NOTE, note);
                fm_set_pitch(t);
                snd_charge(0x00128E, 12);
            }
        } else {
            snd_charge(0x001294, 30);
            kf &= 0xFF;
            if (kf <= 0x3F) {
                snd_charge(0x0012A2, 2 + 30);
                set(t, T_KF, kf);
                fm_set_kf(t);
                snd_charge(0x0012AA, 12);
            } else { /* and the one below, which below 0 is $FF */
                snd_charge(0x0012B0, 58);
                set(t, T_KF, kf + 0x40);
                snd_charge(0x0012CC, 30);
                set(t, T_NOTE, get(t, T_NOTE) - 0x100);
                fm_set_pitch(t);
            }
        }
    }
    snd_charge(0x0012D4, 32);
    set32(t, T_SEQ, t->seq);
}

/* A quieter step of the fade, each time FADE_TIMER runs out. Past 100, the fade is
   over: the original means to end the track, but it jumps past the start of
   seq_opcode, where the last register written isn't $F5, so the track skips a word
   instead. */
static void fm_fade_step(track *t)
{
    snd_charge(0x0010E6, 2 + 36);
    set(t, T_LEVEL, get(t, T_LEVEL) + 1);
    snd_fm_set_volume(t->at, t->channel);
    snd_charge(0x0010F0, 26);
    if (get(t, T_LEVEL) <= 100)
        return;
    snd_charge(0x0010FA, 2 + 20);
    seq_opcode(t, 0, OPCODE_F5);
    snd_charge(0x001100, 40);
    snd_wr16(G0_CODE, 0);
    snd_wr16(MUSIC_FADING, 0);
}

/* The auto-pan: after its delay, from one side to the other. */
static void fm_auto_pan(const track *t)
{
    unsigned ran_out = 0; /* the delay, just now: its branch falls through */
    snd_charge(0x001118, 2 + 22);
    if (get(t, T_PAN_DELAY_LEFT)) {
        snd_charge(0x001120, 2 + 26);
        set(t, T_PAN_DELAY_LEFT, get(t, T_PAN_DELAY_LEFT) - 1);
        if (get(t, T_PAN_DELAY_LEFT))
            return;
        ran_out = 2;
    }
    snd_charge(0x001128, ran_out + 26);
    set(t, T_PAN_LEFT, get(t, T_PAN_LEFT) - 1);
    if (get(t, T_PAN_LEFT))
        return;
    snd_charge(0x001130, 2 + 46);
    set(t, T_PAN_LEFT, get(t, T_PAN_TIME));
    if (get(t, T_PAN) == 0x40) {
        snd_charge(0x001140, 2 + 36);
        set(t, T_PAN, 0x80);
        load_instrument(t);
        snd_charge(0x00114C, 12);
    } else {
        snd_charge(0x001152, 36);
        set(t, T_PAN, 0x40);
        load_instrument(t);
    }
}

/* The end of the note: the next timer-A tick fetches the one after it. */
static void fm_note_end(track *t)
{
    snd_charge(0x0011F4, 62);
    set(t, T_PAN_LEFT, get(t, T_PAN_TIME));
    set(t, T_PAN_DELAY_LEFT, get(t, T_PAN_DELAY));
    if (!get(t, T_TIE)) {
        snd_charge(0x001208, 2 + 18);
        fm_key_off(t->channel);
    }
    snd_charge(0x00120C, 34);
    t->seq += 2;
    if (get32(t, T_SEQ)) {
        snd_charge(0x001216, 2 + 22);
        if (get(t, T_ENDED)) {
            snd_charge(0x001228, 24);
            set32(t, T_SEQ, 0);
        } else {
            snd_charge(0x00121E, 2 + 28);
            set32(t, T_SEQ, t->seq);
        }
    }
    snd_charge(0x001230, 36);
    set32(t, T_STARTED, 0);
}

/* $10C0 */
void snd_fm_track_tick(uint32_t header, uint32_t at, uint16_t channel)
{
    track t = {header, at, snd_rd32(at + T_SEQ), channel};
    snd_charge(0x0010C0, 26);
    if (!get32(&t, T_ENDED))
        snd_charge(0x0010C8, 2 + 26);
    if (get32(&t, T_ENDED) || !t.seq) {
        snd_charge(0x001376, 16);
        return;
    }
    snd_charge(0x0010D0, 2 + 38);
    if (snd_rd16(header + H_FADING)) {
        snd_charge(0x0010DC, 2 + 26);
        if (!snd_rd16(FADE_TIMER))
            fm_fade_step(&t);
    }
    snd_charge(0x001110, 22);
    if (get(&t, T_AUTO_PAN))
        fm_auto_pan(&t);
    snd_charge(0x00115E, 18);
    if (!get(&t, T_STARTED)) {
        snd_charge(0x001164, 2 + 18);
        fm_fetch(&t);
        snd_charge(0x001168, 18);
        set_duration(&t);
        snd_charge(0x00116C, 18);
        set_gate(&t);
        snd_charge(0x001170, 12);
        set(&t, T_STARTED, 1);
    }
    snd_charge(0x001174, 22);
    if (get(&t, T_ROLLS)) {
        snd_charge(0x00117C, 2 + 20);
        fm_roll_step(&t);
        snd_charge(0x001182, 12);
    } else {
        snd_charge(0x001188, 22);
        if (get(&t, T_TIE))
            snd_charge(0x001190, 2 + 12);
        else {
            snd_charge(0x001196, 22);
            if (get(&t, T_SWEEP)) {
                snd_charge(0x00119E, 2 + 18);
                fm_pitch_sweep(&t);
            }
            snd_charge(0x0011A2, 22);
            if (get(&t, T_GATE)) {
                snd_charge(0x0011AA, 2 + 26);
                set(&t, T_GATE, get(&t, T_GATE) - 1);
                if (!get(&t, T_GATE)) {
                    snd_charge(0x0011B2, 2 + 18);
                    fm_key_off(channel);
                }
            }
        }
    }
    snd_charge(0x0011B6, 34);
    set32(&t, T_LEFT, get32(&t, T_LEFT) - 1);
    if (!get32(&t, T_LEFT)) {
        fm_note_end(&t);
        return;
    }
    snd_charge(0x0011BE, 2 + 76);
    snd_wr16(FM_CLAIMED + 2u * channel, 1);
    if (!get32(&t, T_SEQ)) {
        snd_charge(0x001230, 36);
        set32(&t, T_STARTED, 0);
        return;
    }
    snd_charge(0x0011D8, 2 + 22);
    if (get(&t, T_ENDED)) {
        snd_charge(0x0011EA, 40);
        set32(&t, T_SEQ, 0);
    } else {
        snd_charge(0x0011E0, 2 + 28);
        set32(&t, T_SEQ, t.seq);
        snd_charge(0x0011F2, 16);
    }
}

/* The OKI tracks. A chip's routines are the other's a few bytes on: the blocks here
   are the first one's, and these are what the second adds. */
static const struct {
    uint32_t chip, claimed, tick, fetch, wait, roll;
} Okis[2] = {{OKI1, OKI1_CLAIMED, 0, 0, 0, 0}, {OKI2, OKI2_CLAIMED, 0x78, 0xE4, 0x24, 0x24}};

/* The claim for a voice's bit. */
static uint32_t oki_claim(unsigned oki, uint16_t voice)
{
    return Okis[oki].claimed + (voice == 8 ? 6 : voice & ~1u);
}

/* $2000 */
static void oki_delay(const track *t)
{
    snd_charge(0x002000, 24);
    uint16_t n = (uint16_t)(0x36 + snd_rd16(t->header + H_DELAY));
    do
        snd_charge(0x00200A, 14);
    while (--n);
    snd_charge(0x00200E, -2 + 24);
}

/* $2014, $2038: polls until the voice is silent. For voice 8 it asks after a bit
   that's never set. */
static void oki_wait_voice(unsigned oki, uint16_t voice)
{
    uint32_t blk = 0x002014 + Okis[oki].wait;
    unsigned bit = (voice & 15u) >> 1;
    snd_charge(blk, 34);
    if (bit == 4)
        snd_charge(blk + 0x0E, 2 + 8);
    snd_charge(blk + 0x12, 4);
    do
        snd_charge(blk + 0x14, 40);
    while ((snd_read(Okis[oki].chip, 40) & 15) >> bit & 1);
    snd_charge(blk + 0x22, -2 + 16);
}

/* Starts the phrase on the track's voice: a stop, the phrase, the start and its
   attenuation. The second chip's leaves out two of the delays, and works out the level
   offset without using it. */
static void oki_start(unsigned oki, const track *t, uint16_t phrase)
{
    static const struct {
        uint32_t stop, select, level, start;
    } Blocks[2] = {{0x001502, 0x001522, 0x001536, 0x001566},
                   {0x0015E4, 0x001604, 0x001614, 0x001644}};
    uint32_t stop = Blocks[oki].stop, select = Blocks[oki].select, level = Blocks[oki].level,
             start = Blocks[oki].start, chip = Okis[oki].chip;
    snd_charge(stop, (oki ? -2 : 2) + 36);
    snd_wr16(oki_claim(oki, t->channel), 1);
    snd_charge(stop + 0x0C, 46);
    snd_write(chip, (uint16_t)(t->channel << 3), 46);
    oki_wait_voice(oki, t->channel);
    snd_charge(stop + 0x1C, 18);
    oki_delay(t);

    snd_charge(select, 12);
    snd_charge(select + 0x06, 34);
    snd_write(chip, phrase | 0x80, 34);
    oki_wait_voice(oki, t->channel);
    if (!oki) {
        snd_charge(select + 0x10, 18);
        oki_delay(t);
    }

    uint16_t attenuation = snd_rd16(OKI_LEVEL_OFS);
    snd_charge(level, 26);
    if (attenuation) {
        snd_charge(level + 0x0A, 2 + 30);
        attenuation += get(t, T_LEVEL);
        if (attenuation < 8)
            snd_charge(level + 0x20, 18);
        else {
            snd_charge(level + 0x16, 2 + 20);
            attenuation = 8;
        }
    } else {
        snd_charge(level + 0x2C, 12);
        attenuation = get(t, T_LEVEL);
    }
    if (oki)
        attenuation = get(t, T_LEVEL);
    snd_charge(start, oki ? 30 : 22);
    snd_charge(start + (oki ? 0x08 : 0x06), 38);
    snd_write(chip + 2, (uint16_t)(t->channel << 4 | attenuation), 38);
    oki_wait_voice(oki, t->channel);
    if (!oki) {
        snd_charge(0x001578, 18);
        oki_delay(t);
    }
}

/* $149A, $157E: as fm_fetch, but a rest is a phrase too. It starts unless an earlier
   group has the voice, or group 1 is muted. */
static void oki_fetch(unsigned oki, track *t)
{
    uint32_t blk = Okis[oki].fetch, rts = oki ? 0x001658 : 0x00157C;
    uint16_t word;
    for (;;) {
        snd_charge(blk + 0x00149A, 26);
        if (get32(t, T_ENDED)) {
            snd_charge(blk + 0x0014A2, 2 + 26); /* tests T_SEQ, null by now */
            snd_charge(blk + 0x0014AA, 2 + 16);
            return;
        }
        snd_charge(blk + 0x0014AC, 32);
        word = snd_rd16(t->seq);
        if (word <= LAST_NOTE)
            break;
        snd_charge(blk + 0x0014B8, 2 + 18);
        seq_opcode(t, word, 0);
        snd_charge(blk + 0x0014BC, 12);
    }
    snd_charge(blk + 0x0014C2, 98);
    set(t, T_NOTE, word);
    set(t, T_INSTRUMENT, word >> 8);
    if (t->channel == 8)
        snd_charge(blk + 0x0014E4, 2 + 4);
    snd_charge(blk + 0x0014E6, 46);
    if (snd_rd16(oki_claim(oki, t->channel)))
        snd_charge(blk + 0x0014F2, 2 + 12);
    else {
        snd_charge(blk + 0x0014F8, 26);
        if (snd_rd16(G1_MUTED))
            rts = 0x00157C; /* the second's too */
        else
            oki_start(oki, t, word >> 8);
    }
    snd_charge(rts, 16);
}

/* $2144, $2168 */
static void oki_roll_step(unsigned oki, track *t)
{
    uint32_t blk = 0x002144 + Okis[oki].roll;
    snd_charge(blk, 34);
    set32(t, T_ROLL_LEFT, get32(t, T_ROLL_LEFT) - 1);
    if (!get32(t, T_ROLL_LEFT)) {
        snd_charge(blk + 0x08, 2 + 26);
        set(t, T_ROLLS, get(t, T_ROLLS) - 1);
        if (get(t, T_ROLLS)) {
            snd_charge(blk + 0x10, 2 + 56);
            set32(t, T_ROLL_LEFT, get32(t, T_ROLL_TIME));
            t->seq += 2;
            oki_fetch(oki, t);
        }
    }
    snd_charge(blk + 0x1E, 32);
    set32(t, T_SEQ, t->seq);
}

/* $1378, $1422 */
void snd_oki_track_tick(unsigned oki, uint32_t header, uint32_t at, uint16_t voice)
{
    uint32_t blk = Okis[oki].tick;
    track t = {header, at, snd_rd32(at + T_SEQ), voice};
    snd_charge(oki ? 0x001422 : 0x001378, 22);
    if (!get(&t, T_ENDED))
        snd_charge(oki ? 0x00142A : 0x001380, 2 + 26);
    if (get(&t, T_ENDED) || !t.seq) {
        snd_charge(blk + 0x001420, 16);
        return;
    }
    if (oki)
        snd_charge(0x001432, 2 + 16);
    else {
        snd_charge(0x001388, 2 + 38);
        if (snd_rd16(header + H_FADING)) { /* the music's voices stand still in a fade */
            snd_charge(0x001394, 2 + 12);
            snd_charge(0x001420, 16);
            return;
        }
    }
    snd_charge(blk + 0x0013BE, 18);
    if (!get(&t, T_STARTED)) {
        snd_charge(blk + 0x0013C4, 2 + 18);
        oki_fetch(oki, &t);
        snd_charge(blk + 0x0013C8, 18);
        set_duration(&t);
        snd_charge(blk + 0x0013CC, 18);
        set_gate(&t);
        snd_charge(blk + 0x0013D0, 12);
        set(&t, T_STARTED, 1);
    }
    snd_charge(blk + 0x0013D4, 22);
    if (get(&t, T_ROLLS)) {
        snd_charge(blk + 0x0013DC, 2 + 20);
        oki_roll_step(oki, &t);
    }
    snd_charge(blk + 0x0013E2, 34);
    set32(&t, T_LEFT, get32(&t, T_LEFT) - 1);
    if (get32(&t, T_LEFT)) {
        snd_charge(blk + 0x0013EA, 2 + 44);
        if (voice == 8)
            snd_charge(blk + 0x0013FE, 2 + 4);
        snd_charge(blk + 0x001400, 72);
        snd_wr16(oki_claim(oki, voice), 1);
        set32(&t, T_SEQ, t.seq);
        return;
    }
    snd_charge(blk + 0x001410, 34);
    if (get32(&t, T_SEQ)) {
        snd_charge(blk + 0x00141A, 2 + 36);
        set32(&t, T_SEQ, t.seq + 2);
        set32(&t, T_STARTED, 0);
    }
    snd_charge(blk + 0x001420, 16);
}

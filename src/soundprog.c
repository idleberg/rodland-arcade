/* The sound program: from reset to its main loop, main's commands, and the
   timer-A tick down to the groups (docs/research/sound-program.md). Charges as
   in game.c, but where a register access isn't its block's first instruction,
   the block is split there, so that the sound side can stop before it. */
#include "soundprog.h"

#include <stdbool.h>

uint8_t snd_mem[SND_MEM_SIZE];

#define YM_BUSY 0x80
#define YM_TIMER_A 0x01

#define SEQ_TABLE 0x009000u /* per code, 16 tracks' sequences, null for none */

/* By a command's high byte: where the group's code is, its header, the first
   track it uses and which of the 16 that is, and the block that tests for it. */
static const struct {
    uint32_t code, header, tracks;
    uint16_t channel;
    uint32_t blk;
} Groups[6] = {
    {G0_CODE, 0x0EBC34, 0x0E7D00, 0, 0},         {0x0EBBCC, 0x0EBC44, G1_TRACKS, 0, 0x000542},
    {0x0EBBD0, 0x0EBBE4, 0x0E0FA0, 8, 0x000596}, {0x0EBBD4, 0x0EBBF4, 0x0E2AF8, 6, 0x0005E6},
    {0x0EBBD8, 0x0EBC04, 0x0E3E80, 0, 0x00063A}, {0x0EBBDC, 0x0EBC14, 0x0E5DC0, 0, 0x00068E},
};

/* $18B6: polls until the chip has taken the last write. */
static void ym_wait_busy(void)
{
    do
        snd_charge(0x0018B6, 36);
    while (snd_read(YM2151_DATA, 36) & YM_BUSY);
    snd_charge(0x0018C2, -2 + 16);
}

/* $1866: value to the chip's register reg, for channel's sake: dropped while an
   earlier group has the channel, or for group 1 while the music plays. */
void snd_ym_write(uint16_t reg, uint16_t value, uint16_t channel)
{
    snd_charge(0x001866, 26);
    if (!snd_rd16(G1_MUTED)) {
        snd_charge(0x001870, 2 + 56);
        if (snd_rd16(FM_CLAIMED + 2u * channel))
            snd_charge(0x001884, 2 + 12);
        else {
            snd_charge(0x00188A, 34);
            snd_write(YM2151, reg, 34);
            ym_wait_busy();
            snd_charge(0x001894, 34);
            snd_write(YM2151_DATA, value, 34);
            ym_wait_busy();
        }
    }
    snd_charge(0x00189E, 16);
}

/* $18A0: the same, whoever has the channels. */
static void ym_write_raw(uint16_t reg, uint16_t value)
{
    snd_charge(0x0018A0, 34);
    snd_write(YM2151, reg, 34);
    ym_wait_busy();
    snd_charge(0x0018AA, 34);
    snd_write(YM2151_DATA, value, 34);
    ym_wait_busy();
    snd_charge(0x0018B4, 16);
}

/* $6E8 and $714, blocks from blk: takes a group's FM tracks, count of them from
   channel on, off their channels, which go back to the groups under it. */
static void release_tracks(uint32_t blk, unsigned entry_c, uint32_t track, uint16_t channel,
                           uint16_t count)
{
    uint16_t d2 = SndD2High; /* the original saves its registers */
    snd_charge(blk - (channel ? 0x10 : 0x0E), entry_c);
    snd_wr16(LOOP_COUNT, count);
    do {
        snd_charge(blk, 18);
        snd_release_track(track, channel);
        snd_charge(blk + 4, 18);
        snd_fm_set_volume(track, channel);
        snd_charge(blk + 8, 56);
        channel++;
        track += snd_rd32(TRACK_SIZE);
        snd_wr16(LOOP_COUNT, snd_rd16(LOOP_COUNT) - 1);
    } while (snd_rd16(LOOP_COUNT));
    snd_charge(blk + 0x18, -2 + 148);
    SndD2High = d2;
}

/* What a new code sets in a track; $10, the instrument, stays. */
static const uint16_t TrackZeros[] = {
    /* longs */
    0x00, 0x0C, 0x18, 0x1C, 0x20, 0x24, 0x28, 0xA8, 0xB0, 0xA0, 0xA4,  0x30,  0x34,  0x38,  0x3C,
    0x90, 0x94, 0xEC, 0xCC, 0xC4, 0xC8, 0xD0, 0xF4, 0xB8, 0xFC, 0x100, 0x104, 0x110, 0x114, 0x10C};
static const uint16_t TrackWords[][2] = {{0xB4, 1}, {0x14, 8}, {0x2C, 0xC0},
                                         {0x40, 1}, {0x44, 8}, {0xC0, 0x78}};

/* Both, blocks from blk; keyoff is where the FM channels' key-off is. */
static void track_init(uint32_t blk, uint32_t keyoff, unsigned init_c, uint32_t seq, uint32_t track,
                       uint16_t channel, uint16_t code)
{
    snd_charge(blk, 70);
    snd_wr32(track + 0x08, snd_rd32(seq));
    snd_wr16(TMP_CODE, code);
    if (!snd_rd16(CMD_NONZERO))
        snd_charge(blk + 0x16, 2 + 16); /* reads TMP_CODE back */
    snd_charge(blk + 0x1C, init_c);
    snd_wr16(track + 0x98, code);
    for (unsigned i = 0; i < sizeof TrackZeros / sizeof *TrackZeros; i++)
        snd_wr32(track + TrackZeros[i], 0);
    snd_wr32(track + 0x04, 1);
    for (unsigned i = 0; i < sizeof TrackWords / sizeof *TrackWords; i++)
        snd_wr16(track + TrackWords[i][0], TrackWords[i][1]);
    snd_wr32(OKI_LEVEL_OFS, 0);
    snd_wr32(FM_LEVEL_OFS, 0);
    if (channel < 8) {
        snd_charge(keyoff, 2 + 38);
        snd_ym_write(0x08, channel, channel);
    }
    snd_charge(keyoff + 0x0E, 42);
}

/* $828: seq is the track's entry in SEQ_TABLE. */
void snd_track_init(uint32_t seq, uint32_t track, uint16_t channel, uint16_t code)
{
    track_init(0x000828, 0x000904, 688, seq, track, channel, code);
    snd_wr32(track + 0xD8, 0);
}

/* $9C8, groups 2 and 3's: it leaves the tie as it was. */
void snd_track_init_b(uint32_t seq, uint32_t track, uint16_t channel, uint16_t code)
{
    track_init(0x0009C8, 0x000AA0, 672, seq, track, channel, code);
}

/* $766, $91C, $AB8, from entry: the code's sequences on a group's tracks. first is
   the first bsr of the run of them. */
static void start_code(uint32_t entry, uint32_t first, unsigned entry_c, unsigned group,
                       uint16_t code)
{
    uint16_t channel = Groups[group].channel;
    uint32_t seq = SEQ_TABLE + 4u * channel + 0x40u * code, track = Groups[group].tracks,
             blk = first;
    snd_charge(entry, entry_c);
    snd_wr32(Groups[group].header + 0x04, 0);
    snd_wr32(Groups[group].header + 0x0C, 0);
    for (uint16_t ch = channel; ch < 16; ch++, seq += 4, blk += 4) {
        if (ch != channel)
            snd_charge(blk, 18);
        (channel ? snd_track_init_b : snd_track_init)(seq, track, ch, code);
        track += snd_rd32(TRACK_SIZE);
    }
    snd_charge(blk, 12);
}

/* $742, command $00FF: the music starts to fade, unless it's fading. */
static void cmd_fade_out(void)
{
    snd_charge(0x000742, 154);
    if (!snd_rd16(MUSIC_FADING)) {
        snd_charge(0x000750, 2 + 40);
        snd_wr16(MUSIC_FADING, 1);
        snd_wr16(FADE_TIMER, 80);
    }
    snd_charge(0x000760, 148);
}

/* tick_group0 to tick_group5, blocks from blk: a step of each of a group's tracks. The
   music's also counts down to the next step of its fade. */
static void tick_group(unsigned group, uint32_t blk)
{
    uint32_t header = Groups[group].header, track = Groups[group].tracks;
    unsigned entry_c = 50;
    if (!group) {
        snd_charge(blk, 34);
        if (snd_rd16(MUSIC_FADING)) {
            snd_charge(blk + 0x0E, 2 + 20);
            snd_wr16(FADE_TIMER, snd_rd16(FADE_TIMER) - 1);
        }
        entry_c = 38;
        blk += 0x14;
    }
    for (uint16_t i = Groups[group].channel; i < 16; i++, track += 0x1F4) {
        snd_charge(blk, entry_c);
        blk += entry_c == 50 ? 0x14 : 0x0E;
        entry_c = 38;
        if (i < 8)
            snd_fm_track_tick(header, track, i);
        else
            snd_oki_track_tick(i >= 12, header, track, (uint16_t)(1 << (i & 3)));
    }
    if (!group) {
        snd_charge(blk, 26);
        if (!snd_rd16(FADE_TIMER)) {
            snd_charge(blk + 0x0A, 2 + 20);
            snd_wr16(FADE_TIMER, 96);
        }
        blk += 0x12;
    }
    snd_charge(blk, 16);
}

/* $AF6: one step of every group with a code. An earlier group's tracks claim
   their channels from the later ones, and the music mutes group 1. */
static void timer_tick(void)
{
    static const struct {
        unsigned group;
        uint32_t call, tick; /* the bsr's block, tick_group2 and so on */
    } Order[6] = {{2, 0x000B32, 0x000BF4}, {3, 0x000B40, 0x000C6C}, {4, 0x000B4E, 0x000D00},
                  {5, 0x000B5C, 0x000DE8}, {0, 0x000B6A, 0x000ED0}, {1, 0x000B80, 0x000FD8}};
    snd_charge(0x000AF6, 178);
    snd_wr16(CMD_NONZERO, 1);
    for (unsigned i = 0; i < 6; i++)
        snd_wr16(ACTIVE_CODES + 2 * i, snd_rd16(Groups[Order[i].group].code));
    for (unsigned i = 0; i < 6; i++) {
        if (i)
            snd_charge(Order[i].call - 0x0A, 26);
        if (!snd_rd16(ACTIVE_CODES + 2 * i))
            continue;
        snd_charge(Order[i].call, 2 + 18);
        tick_group(Order[i].group, Order[i].tick);
        if (!Order[i].group) {
            snd_charge(0x000B6E, 20);
            snd_wr16(G1_MUTED, 1);
        }
    }
    snd_charge(0x000B84, 292);
    snd_wr16(G1_MUTED, 0);
    for (uint32_t a = FM_CLAIMED; a < OKI2_CLAIMED + 8; a += 2)
        snd_wr16(a, 0);
}

/* A group's new code, blocks from blk: 0 stops what it plays, any other takes
   its place. */
static void take_code(uint32_t blk, unsigned group, uint16_t code)
{
    snd_charge(blk, 2 + 14);
    if (code)
        snd_charge(blk + 0x12, 20);
    else
        snd_charge(blk + 0x06, 2 + 32);
    snd_wr16(CMD_NONZERO, code != 0);
    snd_charge(blk + 0x1A, group == 2 ? 56 : 62);
    snd_wr16(Groups[group].code, code);
    if (group == 2) {
        start_code(0x000AB8, 0x000AD0, 118, group, code);
        return;
    }
    if (group == 3)
        release_tracks(0x000724, 156, Groups[group].tracks, 6, 2);
    else
        release_tracks(0x0006F6, 154, Groups[group].tracks, 0, 8);
    snd_charge(blk + 0x32, 12);
    if (group == 3)
        start_code(0x00091C, 0x000934, 118, group, code);
    else
        start_code(0x000766, 0x00077C, 116, group, code);
}

/* $4C2: one timer-A tick, from main's command to the jump back to main_loop. The
   command is echoed, its group takes its code if that's new, and every group
   plays on. A high byte above 5 skips all that. */
void snd_command_read(void)
{
    snd_charge(0x0004C2, 16);
    uint16_t command = snd_read(LATCH_IN, 16);
    snd_charge(0x0004C8, 42);
    snd_write(LATCH_OUT, command, 42);
    unsigned group = command >> 8;
    uint16_t code = command & 0xFF;
    uint32_t blk = 0x00050A;
    if (!group) {
        snd_charge(0x0004DA, 2 + 18);
        if (!code)
            snd_charge(0x0004E2, 2 + 4);
        snd_charge(0x0004E4, 18);
        if (code == 0xFF) {
            snd_charge(0x0004EC, 2 + 20);
            cmd_fade_out();
            snd_charge(0x0004F2, 12);
            timer_tick();
            return;
        }
        snd_charge(0x0004F8, 46);
        snd_wr16(MUSIC_FADING, 0);
    } else {
        for (unsigned g = 1; g < 6 && g <= group; g++)
            snd_charge(Groups[g].blk, 18);
        if (group > 5) {
            snd_charge(0x0006E2, 12);
            return;
        }
        blk = Groups[group].blk;
        snd_charge(blk + 0x08, 2 + 18);
        if (!code)
            snd_charge(blk + 0x10, 2 + 4);
        snd_charge(blk + 0x12, 26);
        blk += 0x1C;
    }
    if (code != snd_rd16(Groups[group].code))
        take_code(blk, group, code);
    timer_tick();
}

/* $4A6: waits for each timer-A expiry, clears its flag, and ticks. */
static void main_loop(void)
{
    for (;;) {
        snd_charge(0x0004A6, 20);
        /* The beq is charged apart, once it's known which way it goes: whether
           line 240 comes in the poll or past it decides if the frame is settled. */
        for (bool expired = false; !expired;) {
            snd_charge(0x0004AA, 26);
            expired = snd_read(YM2151_DATA, 26) & YM_TIMER_A;
            snd_charge(0x0004B4, expired ? 8 : 10);
        }
        snd_charge(0x0004B6, 34);
        ym_write_raw(0x14, 0x15);
        snd_command_read();
    }
}

/* $400, the reset vector's, and sound_init: clears the RAM and starts timer A,
   10,240 cycles a period. */
void snd_reset(void)
{
    snd_charge(0x000400, 32);
    snd_charge(0x000412, 64);
    for (uint32_t a = SND_RAM; a < SND_RAM + SND_RAM_SIZE; a += 2) {
        snd_charge(0x00042C, 24);
        snd_wr16(a, 0);
    }
    snd_charge(0x000432, -2 + 190);
    snd_wr32(TRACK_SIZE, 0x1F4);
    snd_wr32(TRACK_VOICE_OFS, 0x120);
    snd_wr32(GROUP_SIZE, 0x1F40);
    ym_write_raw(0x14, 0x14);
    snd_charge(0x00047A, 34);
    ym_write_raw(0x10, 0xEC);
    snd_charge(0x000486, 34);
    ym_write_raw(0x11, 0x00);
    snd_charge(0x000492, 34);
    ym_write_raw(0x14, 0x05);
    snd_charge(0x00049E, 20);
    snd_wr16(CMD_NONZERO, 1);
    main_loop();
}

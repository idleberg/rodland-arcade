/* Differential tests of the sound program (ADR 0005), as test_diff's are of
   main's: Musashi runs the original on one copy of sound RAM, the C runs on
   another, and the test compares the RAM but the dead stack, every register
   access with its cycle, and the cycles. Both have a real YM2151 behind ym.h, so
   the busy waits are the program's own. Needs the romset: 77 (skip) without it. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "cover.h"
#include "m68k.h"
#include "romset.h"
#include "soundprog.h"
#include "timing.h"
#include "ym.h"

#define SENTINEL 0xFFFFF0u /* return address past the bus: never real code */
#define STACK_TOP 0x0F0000u
#define STACK_DEAD 0x0EFE00u
#define MAX_STEPS 10000000L
#define MAX_LOG 100000

#define TIMER_POLL 0x0004AAu
#define MAIN_LOOP 0x0004A6u
#define COMMAND_READ 0x0004C2u

typedef struct {
    int64_t cycle;
    uint32_t addr;
    uint16_t value;
} access;

/* One side of a test: the original's or the port's. */
typedef struct {
    int64_t clock;
    access log[MAX_LOG]; /* writes, and reads of the command */
    int n;
} side;

static romset Rs;
static uint8_t Orig[SND_MEM_SIZE];
static side Sides[2]; /* the original's, the port's */
static bool Port;     /* the port's turn */
static uint16_t Command;
static bool OkiBusy;  /* the OKIs' voices come and go, where the board's never play */
static uint32_t Stop; /* both sides stop here, */
static int Visits;    /* on this arrival */
static int Seen;
static jmp_buf Out;
static bool Ran[SND_MEM_SIZE / 2]; /* where the original has been, */
static uint32_t Stray;             /* and a block the port charged where it hasn't */

static void logged(uint32_t a, unsigned v, int64_t cycle)
{
    side *s = &Sides[Port];
    if (s->n == MAX_LOG) {
        fputs("sound: too many register accesses\n", stderr);
        exit(1);
    }
    s->log[s->n++] = (access){cycle, a, (uint16_t)v};
}

static unsigned io_read(uint32_t a, int64_t cycle)
{
    if (a == LATCH_IN) {
        logged(a, Command, cycle);
        return Command;
    }
    if (a == OKI1 || a == OKI2)
        return OkiBusy && cycle % 512 < 256 ? 0xFF : 0;
    return a == YM2151_DATA ? ym_status(cycle) : 0;
}

static void io_write(uint32_t a, unsigned v, int64_t cycle)
{
    logged(a, v, cycle);
    if (a == YM2151 || a == YM2151_DATA)
        ym_write(a == YM2151_DATA, (uint8_t)v, cycle);
}

static unsigned read(unsigned a, int n)
{
    a &= SND_MEM_SIZE - 1;
    if (a >= LATCH_IN && a < SND_RAM)
        return io_read(a, Sides[0].clock);
    unsigned v = 0;
    for (int i = 0; i < n; i++)
        v = v << 8 | Orig[snd_addr(a + (unsigned)i)];
    return v;
}

static void write(unsigned a, unsigned v, int n)
{
    a &= SND_MEM_SIZE - 1;
    if (a < SND_RAM) {
        io_write(a, v, Sides[0].clock);
        return;
    }
    for (int i = n; i--; v >>= 8)
        Orig[snd_addr(a + (unsigned)i)] = (uint8_t)v;
}

unsigned int m68k_read_memory_8(unsigned int a) { return read(a, 1); }
unsigned int m68k_read_memory_16(unsigned int a) { return read(a, 2); }
unsigned int m68k_read_memory_32(unsigned int a) { return read(a, 4); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { write(a, v, 1); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { write(a, v, 2); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { write(a, v, 4); }

static unsigned reg(int r) { return m68k_get_reg(NULL, (m68k_register_t)r); }
static void set_reg(int r, unsigned v) { m68k_set_reg((m68k_register_t)r, v); }

/* The port's host. */
void snd_charge(uint32_t block, unsigned cycles)
{
    if (block == Stop && ++Seen == Visits)
        longjmp(Out, 1);
    if (!Ran[block / 2])
        Stray = block;
    cover(COVER_SOUND, block);
    Sides[1].clock += cycles;
}
uint16_t snd_read(uint32_t a, unsigned after)
{
    return (uint16_t)io_read(a, Sides[1].clock - after);
}
void snd_write(uint32_t a, uint16_t v, unsigned after) { io_write(a, v, Sides[1].clock - after); }

/* Musashi from entry until it returns, or stops. Where it's to stop at main_loop, it
   goes straight on to the next timer-A tick until then. */
static void original(uint32_t entry)
{
    write(STACK_TOP - 4, SENTINEL, 4);
    set_reg(M68K_REG_A7, STACK_TOP - 4);
    set_reg(M68K_REG_PC, entry);
    for (long n = 0; reg(M68K_REG_PC) != SENTINEL; n++) {
        if (reg(M68K_REG_PC) == Stop) {
            if (++Seen == Visits)
                return;
            if (Stop == MAIN_LOOP)
                set_reg(M68K_REG_PC, COMMAND_READ);
        }
        if (n == MAX_STEPS) {
            fprintf(stderr, "sound: $%06X doesn't return, pc $%06X\n", entry, reg(M68K_REG_PC));
            exit(1);
        }
        Ran[reg(M68K_REG_PC) / 2] = true;
        Sides[0].clock += timing_step();
    }
}

/* What a routine takes: the original's in its registers, the port's from here. */
static uint32_t D0, D1, D2, D7, A0, A1, A6;

static void registers(void)
{
    m68k_pulse_reset();
    m68k_execute(1); /* only takes the reset exception's cycles */
    for (int r = 0; r < 15; r++)
        set_reg(M68K_REG_D0 + r, 0);
    set_reg(M68K_REG_D0, D0), set_reg(M68K_REG_D1, D1), set_reg(M68K_REG_D2, D2);
    set_reg(M68K_REG_D7, D7), set_reg(M68K_REG_A0, A0), set_reg(M68K_REG_A1, A1);
    set_reg(M68K_REG_A6, A6);
    SndD2High = (uint16_t)(D2 >> 16);
}

static bool same(const char *name)
{
    const side *o = &Sides[0], *p = &Sides[1];
    for (int i = 0; i < o->n || i < p->n; i++) {
        access a = i < o->n ? o->log[i] : (access){0}, b = i < p->n ? p->log[i] : (access){0};
        if (a.cycle != b.cycle || a.addr != b.addr || a.value != b.value) {
            fprintf(
                stderr,
                "sound: %s: access %d: original $%06X $%04X at %lld, port $%06X $%04X at %lld\n",
                name, i, a.addr, a.value, (long long)a.cycle, b.addr, b.value, (long long)b.cycle);
            return false;
        }
    }
    for (uint32_t a = memcmp(Orig, snd_mem, STACK_DEAD) ? 0 : STACK_DEAD; a < STACK_DEAD; a++)
        if (Orig[a] != snd_mem[a]) {
            fprintf(stderr, "sound: %s: $%06X: original $%02X, port $%02X\n", name, a, Orig[a],
                    snd_mem[a]);
            return false;
        }
    if (Stray) {
        fprintf(stderr, "sound: %s: the original never runs $%06X\n", name, Stray);
        return false;
    }
    if (o->clock != p->clock)
        fprintf(stderr, "sound: %s: original %lld cycles, port %lld\n", name, (long long)o->clock,
                (long long)p->clock);
    return o->clock == p->clock;
}

/* Runs the original at entry and the port's fn on the memory the test set up,
   until they return or arrive at stop for the visits-th time, and compares. */
static bool run(const char *name, uint32_t entry, void (*fn)(void), uint32_t stop, int visits)
{
    memcpy(Orig, snd_mem, SND_MEM_SIZE);
    memset(Ran, 0, sizeof Ran);
    Stray = 0;
    Stop = stop, Visits = visits;
    for (int p = 0; p < 2; p++) {
        Port = p;
        Sides[p].clock = Sides[p].n = Seen = 0;
        ym_reset();
        registers();
        if (!p)
            original(entry);
        else if (!setjmp(Out))
            fn();
    }
    return same(name);
}

/* The next of a fixed run of noise, below n. */
static uint32_t Noise = 1;
static uint16_t any(uint32_t n)
{
    Noise ^= Noise << 13, Noise ^= Noise >> 17, Noise ^= Noise << 5;
    return (uint16_t)((Noise >> 8) % n);
}

static void constants(void)
{
    snd_wr32(TRACK_SIZE, 0x1F4);
    snd_wr32(TRACK_VOICE_OFS, 0x120);
    snd_wr32(GROUP_SIZE, 0x1F40);
}

/* The program under noise, so that a missed write shows. */
static void setup(void)
{
    Noise = 1;
    for (uint32_t a = 0; a < SND_MEM_SIZE; a++)
        snd_mem[a] = (uint8_t)any(256);
    memcpy(snd_mem, Rs.sound, sizeof Rs.sound);
    constants();
    snd_wr16(G1_MUTED, 0);
    for (uint32_t ch = 0; ch < 16; ch++)
        snd_wr16(FM_CLAIMED + 2 * ch, 0);
    D0 = D1 = D2 = D7 = A0 = A1 = A6 = 0;
}

static void port_ym_write(void) { snd_ym_write((uint16_t)D0, (uint16_t)D1, (uint16_t)D7); }

/* Free, claimed by an earlier group, or muted. */
static bool test_a_register_write_waits_for_the_chip_unless_its_channel_is_taken(void)
{
    bool ok = true;
    for (int i = 0; i < 4; i++) {
        setup();
        D0 = 0x2B, D1 = 0xC7, D7 = 3;
        snd_wr16(FM_CLAIMED + 2 * D7, i & 1);
        snd_wr16(G1_MUTED, i >> 1);
        ok &= run("ym_write", 0x001866, port_ym_write, 0, 0);
    }
    return ok;
}

static void port_track_init(void) { snd_track_init(A0, A1, (uint16_t)D7, (uint16_t)D2); }
static void port_track_init_b(void) { snd_track_init_b(A0, A1, (uint16_t)D7, (uint16_t)D2); }

/* On an FM channel, keyed off, and on an OKI voice; for a code, and for code 0. */
static bool test_a_track_starts_from_known_state_whatever_played_on_it(void)
{
    bool ok = true;
    for (int i = 0; i < 4; i++) {
        setup();
        snd_wr16(CMD_NONZERO, i & 1);
        A0 = 0x9040, A1 = 0x0E7D00, D7 = i & 2 ? 8 : 5, D2 = 0x14 * (i & 1);
        ok &= run("track_init", 0x000828, port_track_init, 0, 0);
        A0 = 0x9058, A1 = 0x0E2AF8;
        ok &= run("track_init_b", 0x0009C8, port_track_init_b, 0, 0);
    }
    return ok;
}

/* Through the RAM clear and the timer setup, and past the first timer-A tick. */
static bool test_reset_clears_the_ram_and_ticks_with_timer_a(void)
{
    setup();
    Command = 0;
    return run("reset", 0x000400, snd_reset, COMMAND_READ, 3);
}

static void silence(void)
{
    memset(snd_mem + SND_RAM, 0, SND_RAM_SIZE);
    constants();
}

/* Main's commands one after the other on the same RAM, a timer-A tick each, so
   that each finds the others' tracks as they left them: every group started,
   sent again, changed and stopped, with the music underneath, faded or not. */
static bool test_every_kind_of_command_is_taken_as_the_original_takes_it(void)
{
    static const uint16_t Commands[] = {
        0x0000, 0x0001, 0x0001, 0x0001, 0x032A, 0x032A, 0x001A, 0x041F, 0x041F, 0x0414,
        0x001A, 0x0216, 0x0216, 0x0300, 0x0400, 0x0333, 0x0225, 0x0200, 0x0114, 0x0114,
        0x0501, 0x0501, 0x0100, 0x0500, 0x00FF, 0x00FF, 0x0014, 0x001B, 0x0043, 0x0600,
        0xFF01, 0x0000, 0x0101, 0x0102, 0x0502, 0x0503, 0x0205, 0x032B, 0x032C, 0x0000,
    };
    bool ok = true;
    setup();
    silence();
    for (size_t i = 0; i < sizeof Commands / sizeof *Commands && ok; i++) {
        char name[32];
        Command = Commands[i];
        snprintf(name, sizeof name, "command %d, $%04X", (int)i, Command);
        ok &= run(name, COMMAND_READ, snd_command_read, MAIN_LOOP, 1);
    }
    return ok;
}

#define HEADER 0x0EBC04u /* group 4's, with groups before and after it */
#define FM_TRACK 0x0E3E80u
#define OKI_TRACK 0x0E4E20u
#define SEQ 0x020000u /* past the program, for sequences of the tests' own */
#define SEQ_AWAY (SEQ + 0x40)

static void port_fm_tick(void) { snd_fm_track_tick(A6, A1, (uint16_t)D7); }
static void port_oki1_tick(void) { snd_oki_track_tick(0, A6, A1, (uint16_t)D7); }
static void port_oki2_tick(void) { snd_oki_track_tick(1, A6, A1, (uint16_t)D7); }

/* fm_track_tick, oki1_track_tick, oki2_track_tick */
static const struct {
    const char *name;
    uint32_t entry, track;
    void (*fn)(void);
} Kinds[3] = {{"fm", 0x0010C0, FM_TRACK, port_fm_tick},
              {"oki1", 0x001378, OKI_TRACK, port_oki1_tick},
              {"oki2", 0x001422, OKI_TRACK + 4 * 0x1F4, port_oki2_tick}};

/* A track of kind k at SEQ in noise, with what has to make sense set to one of the
   values it takes. Some of it is about to run out. */
static void any_track(int k)
{
    static const uint16_t Ties[] = {0, 0, 0, 1, 0x101}, Pans[] = {0x40, 0x80, 0xC0};
    uint16_t n = any(k ? 4 : 8);
    uint32_t t = Kinds[k].track + n * 0x1F4u;
    D7 = k ? 1u << n : n, A1 = t, A6 = HEADER;
    D2 = (uint32_t)any(3) << 16; /* a loop's leftovers */
    for (uint32_t a = 0; a < 0x1F4; a++)
        snd_mem[t + a] = (uint8_t)any(256);
    snd_wr16(HEADER + 0x00, any(2));
    snd_wr32(HEADER + 0x04, !any(4));
    snd_wr16(HEADER + 0x08, 1 + any(50));
    snd_wr16(HEADER + 0x0C, !any(4));
    snd_wr16(FADE_TIMER, any(2));
    snd_wr16(G1_MUTED, !any(6));
    snd_wr16(CMD_NONZERO, 1);
    snd_wr16(RESTORE_PENDING, any(2));
    snd_wr16(FM_LEVEL_OFS, any(8));
    snd_wr16(OKI_LEVEL_OFS, any(3));
    for (uint32_t i = 0; i < 16; i++)
        snd_wr16(FM_CLAIMED + 2 * i, !any(6));
    for (uint32_t g = 0; g < 6; g++) /* who else has the channel */
        snd_wr32(SND_RAM + g * 0x1F40 + (t - SND_RAM) % 0x1F40 + 0x08, any(3) ? 0 : SEQ);
    snd_wr32(t + 0x00, any(2) ? 0x10000 : 0);
    snd_wr32(t + 0x04, 1 + any(3));
    snd_wr32(t + 0x08, any(20) ? SEQ : 0);
    snd_wr16(t + 0x0C, k ? any(10) : 95 + any(10));
    snd_wr16(t + 0x18, any(24) - 12);
    snd_wr16(t + 0x1C, any(3) - 1);
    snd_wr16(t + 0x20, any(8));
    snd_wr16(t + 0x24, any(2));
    snd_wr16(t + 0x28, 1 + any(3));
    for (uint32_t i = 0; i < 4; i++)
        snd_wr32(t + 0x48 + 4 * i, (uint32_t)any(3) << 24 | SEQ_AWAY);
    snd_wr16(t + 0x2C, Pans[any(3)]);
    snd_wr16(t + 0x3C, any(0x40));
    snd_wr16(t + 0x40, any(3));
    snd_wr16(t + 0x44, any(16));
    snd_wr32(t + 0x88, SEQ_AWAY - 4);
    snd_wr32(t + 0x8C, SEQ_AWAY);
    snd_wr16(t + 0x90, any(4));
    snd_wr32(t + 0x94, any(3));
    snd_wr16(t + 0xCC, any(2));
    snd_wr16(t + 0xD0, 1 + any(2));
    snd_wr16(t + 0xD8, Ties[any(5)]);
    snd_wr16(t + 0xDC, any(16));
    snd_wr32(t + 0xE4, 1 + any(2));
    snd_wr16(t + 0xF0, any(2) ? any(0x6000) : 0x5F00);
    snd_wr32(t + 0x100, any(20) ? 0 : 0x10000);
    snd_wr16(t + 0x104, 1 + any(2));
    snd_wr16(t + 0x10C, any(2));
    snd_wr16(t + 0x110, any(3));
}

/* A note or a rest, plain or rolling, or the end. */
static uint16_t any_note(void)
{
    static const uint16_t Rests[] = {0x8000, 0x8100, 0xF500};
    return any(3) ? (uint16_t)(any(0x60) << 8 | any(24)) : Rests[any(3)] | any(24) * !any(2);
}

static bool tick(int k, const char *what, unsigned n)
{
    char name[48];
    snprintf(name, sizeof name, "%s track, %s %02X", Kinds[k].name, what, n);
    return run(name, Kinds[k].entry, Kinds[k].fn, 0, 0);
}

/* Every kind of track in every state, the group fading, muted or with its channel
   taken or not, for two timer-A ticks. */
static bool test_a_track_ticks_as_the_original_does_whatever_its_state(void)
{
    bool ok = true;
    setup();
    for (unsigned i = 0; i < 3000 && ok; i++) {
        int k = i % 3;
        any_track(k);
        OkiBusy = any(2);
        for (uint32_t a = SEQ; a < SEQ + 0x80; a += 2)
            snd_wr16(a, any_note());
        ok &= tick(k, "state", i) && tick(k, "state, again", i);
    }
    OkiBusy = false;
    return ok;
}

/* $A3 to $F9 and the bytes around them that are no opcode, with arguments of every size,
   and on through the note after it. */
static bool test_every_sequence_opcode_does_what_the_original_does(void)
{
    static const uint8_t Values[] = {0x00, 0x01, 0x02, 0x03, 0x06, 0x4B, 0x85, 0xFF};
    static const uint16_t Args[] = {0x0000, 0x0102, 0x0205, 0x0285, 0x0A07};
    bool ok = true;
    setup();
    for (unsigned op = 0x82; op < 0x100 && ok; op++)
        for (unsigned i = 0; i < 3 * sizeof Values && ok; i++) {
            int k = i % 3;
            any_track(k);
            snd_wr32(A1 + 0x00, 0);
            snd_wr32(A1 + 0x08, SEQ);
            snd_wr32(A1 + 0x100, 0);
            snd_wr16(A1 + 0x120, i & 1 ? 1 + i / 3 : 0); /* each FM connection, or none */
            snd_wr16(HEADER + 0x0C, i & 1);
            if (op == 0xF5) { /* on a note of one timer-A tick */
                snd_wr32(HEADER + 0x04, 0);
                snd_wr16(HEADER + 0x08, 1);
                snd_wr16(A1 + 0xF0, 0x2406);
            }
            for (uint32_t a = SEQ; a < SEQ + 0x80; a += 2)
                snd_wr16(a, any_note());
            /* E7 takes an operator from 1 to 4, and a loop has a note in it */
            unsigned v = Values[i / 3];
            if (op == 0xE7)
                v = 1 + v % 4;
            snd_wr16(SEQ, (uint16_t)(op << 8 | v));
            snd_wr16(SEQ + 2, op == 0xF6 ? 0x2405 : Args[any(5)]);
            if (op == 0xF0 || op == 0xF2)
                snd_wr32(SEQ + 2, SEQ_AWAY);
            ok &= tick(k, "opcode", op << 8 | v) && tick(k, "after opcode", op << 8 | v);
        }
    return ok;
}

static void port_release_track(void) { snd_release_track(A1, (uint16_t)D7); }
static void port_fm_set_volume(void) { snd_fm_set_volume(A1, (uint16_t)D7); }

/* Its channel goes back to whichever group's track plays under it, if any does. */
static bool test_a_released_channel_goes_back_to_the_track_under_it(void)
{
    bool ok = true;
    setup();
    for (unsigned i = 0; i < 300 && ok; i++) {
        any_track(0);
        ok &= run("fm_set_volume", 0x001F2E, port_fm_set_volume, 0, 0);
        A0 = 0; /* what the port leaves for the command to set */
        ok &= run("release_track", 0x001C5A, port_release_track, 0, 0);
    }
    return ok;
}

#define TICKS 256 /* a run's, at most */
static void port_play(void)
{
    for (int i = 0; i < Visits; i++)
        snd_command_read();
}

static bool play(uint16_t command, int ticks)
{
    char name[32];
    Command = command;
    snprintf(name, sizeof name, "playing $%04X", command);
    return run(name, COMMAND_READ, port_play, MAIN_LOOP, ticks);
}

static bool playing(void)
{
    for (uint32_t t = SND_RAM; t < SND_RAM + 6 * 0x1F40; t += 0x1F4)
        if (snd_rd32(t + 0x08))
            return true;
    return false;
}

/* Each of the 68 codes in each group, on its own: main sends some of them, to some of
   the groups. Its first 1,024 timer-A ticks, 10,240 as music, or to its end, and stopped
   again. */
static bool test_every_code_plays_in_every_group(void)
{
    bool ok = true;
    setup();
    for (unsigned group = 0; group < 6; group++)
        for (unsigned code = 1; code < 68 && ok; code++) {
            silence();
            uint16_t command = (uint16_t)(group << 8 | code);
            for (int i = 0; i < (group ? 4 : 40) && ok && (!i || playing()); i++)
                ok &= play(command, TICKS);
            ok &= play(command & 0xFF00, 2);
        }
    return ok;
}

int main(void)
{
    const char *dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir) {
        puts("sound: skipped, no romset (RODLAND_ROMSET)");
        return 77;
    }
    char err[1024];
    if (!romset_load(dir, &Rs, err, sizeof err)) {
        fprintf(stderr, "sound: %s\n", err);
        return 1;
    }
    timing_init();
    bool ok = true;
    ok &= test_a_register_write_waits_for_the_chip_unless_its_channel_is_taken();
    ok &= test_a_track_starts_from_known_state_whatever_played_on_it();
    ok &= test_reset_clears_the_ram_and_ticks_with_timer_a();
    ok &= test_every_kind_of_command_is_taken_as_the_original_takes_it();
    ok &= test_a_track_ticks_as_the_original_does_whatever_its_state();
    ok &= test_every_sequence_opcode_does_what_the_original_does();
    ok &= test_a_released_channel_goes_back_to_the_track_under_it();
    ok &= test_every_code_plays_in_every_group();
    return ok ? 0 : 1;
}

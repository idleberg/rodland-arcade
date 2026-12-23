/* parity [--untrapped] <log> <refdir>: replays an input log on the hybrid from
   reset and compares it with the reference that `mise run capture` wrote, at
   each settled frame's line 240 (ADR 0007). Sync takes where each frame ends
   from the reference's trace.txt, and the frames where it had to override
   the model are reported as model misses (ADR 0008). Stops at the first
   difference outside the parity mask, which is 512 bytes below each stack
   pointer, the user stack between the port's and the original's, and
   VBLANK_FLAG where MAME dumped in the middle of wait_vblank's clr. At each
   SHOT frame in the log it draws the port's frame and compares it with MAME's
   shot_<n>.png, pixel for pixel; one that differs is saved as port_<n>.png. It
   prints the C frontier. --untrapped runs every routine on Musashi. Run from
   the repo root, for re/symbols.txt. Never shipped.

   Exits 0 on parity, 1 on a difference, 77 (skip) without the romset or the
   reference. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "game.h"
#include "hybrid.h"
#include "m68k.h"
#include "mem.h"
#include "ref.h"
#include "romset.h"
#include "timing.h"
#include "video.h"

#define DUMP_SIZE 0x1E800L
#define STACK_DEAD 0x200u
#define MAX_FRAMES 1000000L
#define MAX_SYMBOLS 4096

/* The dump's ranges, back to back (tools/capture.lua). */
static const uint32_t Ranges[][2] = {
    {0x088000, 0x088800}, {0x08E000, 0x090000}, {0x090000, 0x09C000}, {0x0F0000, 0x100000}};

typedef struct {
    uint16_t in[3]; /* SYSTEM, P1, P2 */
    uint32_t pc;    /* where IRQ 2 interrupted the original after line 240, 0 if none */
    uint32_t usp;
    uint32_t irq_cycle;  /* its flag write, in cycles from line 240, 0 if none */
    uint32_t wait_cycle; /* the wait_vblank entry after it, likewise */
    size_t echo;         /* this frame's $80008 reads, in Echo */
    size_t echo_len;
    bool shot; /* a SHOT line: compare the picture too */
} frame;

static frame *Frames; /* [1..Last] */
static long Last, LogFrames, TraceFrames, Compared, Missed, LastShot, Shots;
static uint16_t *Echo;
static size_t EchoLen, EchoCap;
static romset Rs;
static const char *RefDir;
static ref_reader *Ram;
static const uint8_t *Dump;
static struct {
    uint32_t addr;
    char name[64];
    bool code;
} Sym[MAX_SYMBOLS];
static int Syms;

static void die(const char *msg, const char *arg)
{
    fprintf(stderr, "parity: %s%s\n", msg, arg);
    exit(1);
}

static frame *at(long n)
{
    if (n < 1 || n > MAX_FRAMES)
        die("too many frames", "");
    return &Frames[n];
}

static void read_log(const char *path, uint16_t *dsw)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die("can't read ", path);
    char line[256];
    unsigned a, b, c;
    long n;
    bool have_dsw = false;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "dsw %x", &a) == 1)
            *dsw = (uint16_t)a, have_dsw = true;
        else if (sscanf(line, "SHOT %ld", &n) == 1) {
            at(n)->shot = true;
            if (n > LastShot)
                LastShot = n;
        } else if (sscanf(line, "%4x %4x %4x", &a, &b, &c) == 3) {
            frame *fr = at(++LogFrames);
            fr->in[0] = (uint16_t)a, fr->in[1] = (uint16_t)b, fr->in[2] = (uint16_t)c;
        }
    }
    fclose(f);
    if (!have_dsw)
        die("no dsw line in ", path);
}

static void read_trace(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die("can't read ", path);
    char line[1 << 16];
    while (fgets(line, sizeof line, f)) {
        long n;
        char pc[16], usp[16], cyc[16], wait[16];
        int len;
        if (line[0] == '#' ||
            sscanf(line, "%ld %15s %15s %15s %15s %*s%n", &n, pc, usp, cyc, wait, &len) < 5)
            continue;
        frame *fr = at(n);
        TraceFrames = n;
        fr->pc = pc[0] == '-' ? 0 : (uint32_t)strtoul(pc, NULL, 16);
        fr->usp = usp[0] == '-' ? 0 : (uint32_t)strtoul(usp, NULL, 16);
        fr->irq_cycle = cyc[0] == '-' ? 0 : (uint32_t)strtoul(cyc, NULL, 10);
        fr->wait_cycle = wait[0] == '-' ? 0 : (uint32_t)strtoul(wait, NULL, 10);
        fr->echo = EchoLen;
        unsigned v, count;
        int used;
        for (char *p = line + len; sscanf(p, " %x*%u%n", &v, &count, &used) == 2; p += used)
            while (count--) {
                if (EchoLen == EchoCap &&
                    !(Echo = realloc(Echo, (EchoCap = EchoCap * 2 + 4096) * 2)))
                    die("out of memory", "");
                Echo[EchoLen++] = (uint16_t)v;
            }
        fr->echo_len = EchoLen - fr->echo;
    }
    fclose(f);
}

static void read_symbols(void)
{
    FILE *f = fopen("re/symbols.txt", "r");
    if (!f)
        die("can't read re/symbols.txt; run from the repo root", "");
    char line[256], kind[16];
    unsigned a;
    while (fgets(line, sizeof line, f) && Syms < MAX_SYMBOLS)
        if (line[0] != '#' && sscanf(line, "%x %63s %15s", &a, Sym[Syms].name, kind) == 3) {
            Sym[Syms].addr = a;
            Sym[Syms++].code = !strcmp(kind, "code");
        }
    fclose(f);
}

/* The last symbol at or below a; the file is sorted. */
static int symbol(uint32_t a)
{
    int i = -1;
    while (i + 1 < Syms && Sym[i + 1].addr <= a)
        i++;
    return i;
}

static bool settled(const frame *fr) { return fr->pc >= WAIT_SPIN && fr->pc <= WAIT_END; }

/* The block holding pc, or 0 if it's in no routine re/symbols.txt names. Each
   routine is swept once, when it's first asked for. */
static uint32_t block_of(uint32_t pc)
{
    static bool leader[0x60000 / 2], swept[MAX_SYMBOLS];
    int s = symbol(pc);
    if (s < 0 || !Sym[s].code || s + 1 >= Syms || Sym[s + 1].addr > 0x60000)
        return 0;
    if (!swept[s])
        timing_leaders(Sym[s].addr, Sym[s + 1].addr, leader + Sym[s].addr / 2);
    swept[s] = true;
    for (pc &= ~1u; !leader[pc / 2]; pc -= 2)
        ;
    return pc;
}

/* Sync for the line 240 that ends frame n. In C, IRQ 2 comes at the charge of
   the block holding the original's PC, and on Musashi at the PC itself. */
static void sync_for(long n)
{
    const frame *fr = &Frames[n];
    Sync.kind = !fr->pc ? SYNC_NONE : settled(fr) ? SYNC_SETTLED : SYNC_OVERRUN;
    Sync.pc = fr->pc, Sync.usp = fr->usp;
    Sync.block = Sync.kind == SYNC_OVERRUN && Traps ? block_of(fr->pc) : 0;
}

/* True if mem matches dump n, in Dump, outside the dead stacks; else names
   the first difference. The user stack between the port's pointer and the
   original's is masked too: it holds the frames of callers running in C,
   which keeps none. */
static bool compare(long n)
{
    uint32_t usp = m68k_get_reg(NULL, M68K_REG_USP), isp = m68k_get_reg(NULL, M68K_REG_ISP);
    uint32_t top = usp;
    if (Frames[n].usp && Frames[n].usp < usp)
        usp = Frames[n].usp; /* the original's, in wait_vblank */
    /* wait_vblank entered across line 240: MAME dumped before its clr of the flag
       had finished, and took IRQ 2 after it */
    bool clearing = Frames[n].pc == WAIT_SPIN;
    const uint8_t *d = Dump;
    for (size_t r = 0; r < sizeof Ranges / sizeof *Ranges; r++)
        for (uint32_t a = Ranges[r][0]; a < Ranges[r][1]; a++, d++) {
            if (mem[a] == *d || (clearing && (a & ~1u) == VBLANK_FLAG && *d == 0xFF) ||
                (a < top && a >= usp - STACK_DEAD) || (a < isp && a >= isp - STACK_DEAD))
                continue;
            int s = symbol(a);
            printf("parity: frame %ld: $%06X (%s+$%X) differs: reference $%02X, port $%02X\n", n, a,
                   s >= 0 ? Sym[s].name : "?", s >= 0 ? a - Sym[s].addr : a, *d, mem[a]);
            return false;
        }
    return true;
}

/* Draws frame n, and at a SHOT compares it with MAME's screenshot. Every
   frame goes through video_frame: the sprites it shows are from earlier ones. */
static void picture(long n)
{
    static uint32_t px[SCREEN_H][SCREEN_W];
    if (!Frames[n].shot) {
        video_frame(&Rs, NULL);
        return;
    }
    video_frame(&Rs, px);
    char path[4096];
    snprintf(path, sizeof path, "%s/shot_%ld.png", RefDir, n);
    SDL_Surface *png = SDL_LoadPNG(path);
    SDL_Surface *shot = SDL_ConvertSurface(png, SDL_PIXELFORMAT_XRGB8888);
    if (!shot)
        die("can't read a SHOT frame's screenshot; `mise run capture` writes it: ", path);
    if (shot->w != SCREEN_W || shot->h != SCREEN_H)
        die("not 256x224: ", path);
    long bad = 0;
    int bx = 0, by = 0;
    uint32_t want = 0;
    for (int y = SCREEN_H; y--;)
        for (int x = SCREEN_W; x--;) {
            uint32_t p =
                ((const uint32_t *)((const uint8_t *)shot->pixels + y * shot->pitch))[x] & 0xFFFFFF;
            if (p != px[y][x])
                bad++, bx = x, by = y, want = p;
        }
    SDL_DestroySurface(shot);
    SDL_DestroySurface(png);
    if (bad) {
        printf("parity: frame %ld: %ld pixels differ from %s, first at %d,%d: reference #%06X, "
               "port #%06X\n",
               n, bad, path, bx, by, want, px[by][bx]);
        snprintf(path, sizeof path, "%s/port_%ld.png", RefDir, n);
        SDL_Surface *port =
            SDL_CreateSurfaceFrom(SCREEN_W, SCREEN_H, SDL_PIXELFORMAT_XRGB8888, px, sizeof px[0]);
        if (SDL_SavePNG(port, path))
            printf("parity: the port's is %s\n", path);
        exit(1);
    }
    Shots++;
}

/* The frontend, at line 240 of frame Frame. */
static void frontend(void)
{
    long n = Frame;
    frame *fr = &Frames[n];
    /* every frame's, in order: the stream is packed */
    if (!(Dump = ref_next(Ram)))
        die("ram.bin ends before this frame's dump, or is damaged", "");
    if (Misses > Missed) {
        printf("parity: model miss by frame %ld's line 240\n", n);
        Missed = Misses;
    }
    if (settled(fr)) {
        if (!compare(n))
            exit(1);
        Compared++;
    }
    picture(n);
    for (int i = 0; i < 3; i++)
        wr16(0x080000 + 2u * (unsigned)i, fr->in[i]);
    /* The clock re-anchors only on a settled frame's IRQ 2: the spin is all waiting,
       so snapping it loses no work. An overrun match in a loop can be an earlier
       iteration than the reference's, and snapping there would lose the difference. */
    Sync.echo = Echo + fr->echo, Sync.echo_len = fr->echo_len,
    Sync.irq_cycle = settled(fr) ? fr->irq_cycle : 0, Sync.wait_cycle = fr->wait_cycle;
    if (n < Last)
        sync_for(n + 1);
}

int main(int argc, char **argv)
{
    Traps = !(argc == 4 && !strcmp(argv[1], "--untrapped"));
    if (argc != 3 + !Traps) {
        fputs("usage: parity [--untrapped] <log> <refdir>\n", stderr);
        return 2;
    }
    const char *log = argv[argc - 2], *ref = RefDir = argv[argc - 1];
    const char *dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir) {
        puts("parity: skipped, no romset (RODLAND_ROMSET)");
        return 77;
    }
    char path[4096];
    snprintf(path, sizeof path, "%s/ram.bin", ref);
    if (!(Ram = ref_open(path, DUMP_SIZE))) {
        printf("parity: skipped, no reference %s; `mise run capture` writes it\n", path);
        return 77;
    }
    char err[1024];
    if (!romset_load(dir, &Rs, err, sizeof err))
        die(err, "");
    if (!(Frames = calloc(MAX_FRAMES + 1, sizeof *Frames)))
        die("out of memory", "");
    uint16_t dsw = 0;
    read_log(log, &dsw);
    snprintf(path, sizeof path, "%s/trace.txt", ref);
    read_trace(path);
    read_symbols();
    Last = LogFrames < TraceFrames ? LogFrames : TraceFrames;
    if (Last < 1)
        die("no frames in ", log);
    if (LastShot > Last)
        die("a SHOT past the last frame of ", log);

    hybrid_init(Rs.main, sizeof Rs.main, dsw);
    for (int i = 0; i < 3; i++)
        wr16(0x080000 + 2u * (unsigned)i, Frames[1].in[i]);
    sync_for(1);
    Frontend = frontend;
    uint64_t t0 = SDL_GetTicksNS();
    hybrid_run(Last);
    double s = (double)(SDL_GetTicksNS() - t0) / 1e9;

    printf("parity: frames 1-%ld match in all %ld settled frames%s (%.1f s)\n", Last, Compared,
           Traps ? "" : ", untrapped", s);
    printf("parity: %ld screenshots match\n", Shots);
    printf("parity: model misses: %ld; the bar is 1 in 10,000 ticks%s\n", Misses,
           Misses * 10000 > Compared ? ", and this run is over it" : "");
    if (Frontier > 0)
        printf("parity: C frontier: frame %ld\n", Frontier < Last ? Frontier : Last);
    else
        puts("parity: C frontier: none");
    return 0;
}

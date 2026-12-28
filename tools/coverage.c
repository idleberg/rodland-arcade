/* coverage <allowlist> <file>...: what milestone 1 still lacks, for the main and the sound
   program. Files that end in .c are the port's sources. The others say what ran in a master
   run or a differential test (src/cover.h). Prints four lists:

   1. untranslated: the calls into Musashi in the sources, and the blocks of main that the C
      goes on to and Musashi ran in its place. Not what those blocks go on to in turn. The
      sound program is all in C, with no way into Musashi.
   2. unverified: the other blocks that never ran though the original can go on to them from
      one that did, so each is a side of a branch, or a call, that nothing has tried. Also any
      that a charge() in the sources names in full.
   3. dead: those the allowlist has as ones no input can reach, each with the reason.
   4. left out: what would be in list 1, but milestone 1 does without (tickets 09 and 42 to 44).
      It's a block whose reason starts with "left out:", or a call with a comment that does,
      on its line or the one before.

   ponytail: a routine that only a table leads to, and that only charges blocks it works out,
   is in no list if it never ran. A build with the compiler's line coverage showed that there
   are none (ticket 27). If one could come in, follow the tables here too.

   Run from the repo root, for out/ and re/symbols*.txt. Exits 1 if either of the first two
   has anything in it, or if the allowlist has a block that did run or that nothing leads to.
   Never shipped. */
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m68k.h"
#include "timing.h"

#define MEM 0x100000u
#define CODE_END 0x60000u

typedef struct {
    const char *name, *image, *symbols, *charge;
    uint8_t mem[MEM];
    bool ran[CODE_END / 2];      /* each instruction of the blocks the C charged */
    bool original[CODE_END / 2]; /* ...and each that Musashi ran in the C's place */
    uint32_t from[CODE_END / 2]; /* what leads to a gap: an instruction, or 1 for a charge() */
    char *reason[CODE_END / 2];  /* the allowlist's */
    char *label[CODE_END / 2];
} program;

static program Main = {
    .name = "main", .image = "out/main.bin", .symbols = "re/symbols.txt", .charge = "charge("};
static program Sound = {.name = "sound",
                        .image = "out/sound.bin",
                        .symbols = "re/symbols-sound.txt",
                        .charge = "snd_charge("};
static program *At = &Main;

static unsigned r8(unsigned a) { return a < MEM ? At->mem[a] : 0; }
unsigned int m68k_read_memory_8(unsigned int a) { return r8(a); }
unsigned int m68k_read_memory_16(unsigned int a) { return r8(a) << 8 | r8(a + 1); }
unsigned int m68k_read_memory_32(unsigned int a)
{
    return m68k_read_memory_16(a) << 16 | m68k_read_memory_16(a + 2);
}
void m68k_write_memory_8(unsigned int a, unsigned int v) { (void)a, (void)v; }
void m68k_write_memory_16(unsigned int a, unsigned int v) { (void)a, (void)v; }
void m68k_write_memory_32(unsigned int a, unsigned int v) { (void)a, (void)v; }

static FILE *open_file(const char *path, const char *mode)
{
    FILE *f = fopen(path, mode);
    if (!f) {
        fprintf(stderr, "coverage: can't read %s\n", path);
        exit(2);
    }
    return f;
}

static program *program_named(const char *name)
{
    return !strcmp(name, "main") ? &Main : !strcmp(name, "sound") ? &Sound : NULL;
}

static void load(program *p)
{
    FILE *f = open_file(p->image, "rb");
    fread(p->mem, 1, MEM, f);
    fclose(f);
    f = open_file(p->symbols, "r");
    char line[256], name[200];
    unsigned a;
    while (fgets(line, sizeof line, f))
        if (line[0] != '#' && sscanf(line, "%x %199s", &a, name) == 2 && a < CODE_END)
            p->label[a / 2] = strdup(name);
    fclose(f);
}

/* The instructions of the block at a: up to a branch, a jump, a call or a return. */
static void block_ran(program *p, uint32_t a)
{
    At = p;
    for (timing_insn in = {0}; !in.ends && a < CODE_END; a += in.len) {
        p->ran[a / 2] = true;
        in = timing_count(a);
    }
}

static void read_blocks(const char *path)
{
    FILE *f = open_file(path, "r");
    char line[64], name[16];
    unsigned a;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%15s %x", name, &a) == 2 && a < CODE_END) {
            if (!strcmp(name, "original"))
                Main.original[a / 2] = true;
            else if (program_named(name))
                block_ran(program_named(name), a);
        }
    fclose(f);
}

/* Lines of a program, its blocks and, after a colon, why nothing reaches them. */
static void read_allowlist(const char *path)
{
    FILE *f = open_file(path, "r");
    char line[512], name[16];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == '#' || !line[0])
            continue;
        const char *reason = strstr(line, ": ");
        unsigned a;
        int n;
        bool ok = reason && reason[2] && sscanf(line, "%15s%n", name, &n) == 1;
        program *p = ok ? program_named(name) : NULL;
        ok = p;
        for (const char *at = line + (ok ? n : 0); ok && at < reason; at += n) {
            ok = sscanf(at, " $%x%n", &a, &n) == 1 && a < CODE_END && !(a & 1) && !p->reason[a / 2];
            if (ok)
                p->reason[a / 2] = strdup(reason + 2);
        }
        if (!ok) {
            fprintf(stderr, "coverage: %s: not a program, blocks (each once) and a reason: %s\n",
                    path, line);
            exit(2);
        }
    }
    fclose(f);
}

static void leads_to(program *p, uint32_t from, uint32_t to)
{
    if (to < CODE_END && !(to & 1) && !p->ran[to / 2] && !p->from[to / 2])
        p->from[to / 2] = from;
}

/* The blocks named in full in the first argument of each charge() on a line. */
static void read_charges(program *p, const char *line)
{
    for (const char *c = line; (c = strstr(c, p->charge)); c++) {
        if (c > line && (isalnum((unsigned char)c[-1]) || c[-1] == '_'))
            continue; /* snd_charge( isn't charge( */
        const char *end = c + strcspn(c, ",");
        if (memchr(c, '+', (size_t)(end - c)))
            continue; /* only where the blocks are counted from */
        for (const char *h = c; (h = strstr(h, "0x")) && h < end; h += 2)
            if (strspn(h + 2, "0123456789ABCDEFabcdef") == 6)
                leads_to(p, 1, (uint32_t)strtoul(h, NULL, 16));
    }
}

/* Prints the calls into Musashi in a source, those left out or the others, and returns how
   many. */
static int read_source(const char *path, bool left_out)
{
    static const char *const Calls[] = {"call_original", "jump_original"};
    FILE *f = open_file(path, "r");
    char line[512];
    int found = 0;
    bool noted = false, before;
    for (int n = 1; fgets(line, sizeof line, f); n++) {
        before = noted, noted = strstr(line, "/* left out:");
        read_charges(&Main, line);
        read_charges(&Sound, line);
        const char *note = strstr(line, "/*");
        for (int i = 0; line[0] == ' ' && i < 2; i++) { /* not where they're defined */
            const char *call = strstr(line, Calls[i]);
            if (call && !(note && note < call) && (noted || before) == left_out) {
                printf("  %s:%d: %s", path, n, line + strspn(line, " "));
                found++;
            }
        }
    }
    fclose(f);
    return found;
}

/* A jump or call to a fixed address, which timing_count leaves out: or 0. */
static uint32_t jump_target(uint32_t a)
{
    switch (m68k_read_memory_16(a)) {
    case 0x4EB9:
    case 0x4EF9:
        return m68k_read_memory_32(a + 2);
    case 0x4EB8:
    case 0x4EF8:
        return (uint32_t)(int16_t)m68k_read_memory_16(a + 2);
    case 0x4EBA:
    case 0x4EFA:
        return a + 2 + (uint32_t)(int16_t)m68k_read_memory_16(a + 2);
    default:
        return 0;
    }
}

/* Where the original can go on to from each instruction that ran. */
static void find_gaps(program *p)
{
    At = p;
    for (uint32_t a = 0; a < CODE_END; a += 2) {
        if (!p->ran[a / 2])
            continue;
        timing_insn in = timing_count(a);
        unsigned op = m68k_read_memory_16(a);
        uint32_t target = in.target ? in.target : jump_target(a);
        bool call = (op & 0xFF00) == 0x6100 || (op & 0xFFC0) == 0x4E80;
        if (target)
            leads_to(p, a, target);
        if (!in.ends || in.cond || call)
            leads_to(p, a, a + in.len);
    }
}

enum list { UNTRANSLATED, UNVERIFIED, DEAD, LEFT_OUT, NONE };

static bool is_left_out(const char *reason) { return reason && !strncmp(reason, "left out:", 9); }

static enum list list_of(const program *p, uint32_t a)
{
    const char *reason = p->reason[a / 2];
    if (!p->from[a / 2])
        return NONE;
    if (is_left_out(reason))
        return LEFT_OUT;
    if (p->original[a / 2])
        return UNTRANSLATED;
    return reason ? DEAD : UNVERIFIED;
}

static void print_block(const program *p, uint32_t a)
{
    uint32_t s = a;
    while (s && !p->label[s / 2])
        s -= 2;
    printf("  %s $%06X", p->name, a);
    if (p->label[s / 2])
        printf(" (%s+$%X)", p->label[s / 2], a - s);
    if (p->from[a / 2] > 1)
        printf(" from $%06X", p->from[a / 2]);
    if (p->reason[a / 2])
        printf(": %s", p->reason[a / 2]);
    putchar('\n');
}

/* Prints a list's blocks, and returns how many. */
static int print_list(enum list list)
{
    const program *const Both[2] = {&Main, &Sound};
    int n = 0;
    for (int i = 0; i < 2; i++)
        for (uint32_t a = 0; a < CODE_END; a += 2)
            if (list_of(Both[i], a) == list)
                print_block(Both[i], a), n++;
    return n;
}

/* Entries of the allowlist that are no gap, or that aren't dead. */
static int wrong_entries(const program *p)
{
    int n = 0;
    for (uint32_t a = 0; a < CODE_END; a += 2) {
        const char *reason = p->reason[a / 2];
        bool ran = p->ran[a / 2] || (p->original[a / 2] && !is_left_out(reason));
        if (reason && (!p->from[a / 2] || ran)) {
            printf("coverage: the allowlist has %s $%06X, but %s\n", p->name, a,
                   ran ? "it ran" : "nothing that ran leads to it");
            n++;
        }
    }
    return n;
}

static bool is_source(const char *path)
{
    size_t n = strlen(path);
    return n > 2 && !strcmp(path + n - 2, ".c");
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fputs("usage: coverage <allowlist> <source.c or what ran>...\n", stderr);
        return 2;
    }
    timing_init();
    load(&Main);
    load(&Sound);
    read_allowlist(argv[1]);
    for (int i = 2; i < argc; i++)
        if (!is_source(argv[i]))
            read_blocks(argv[i]);
    find_gaps(&Main);
    find_gaps(&Sound);

    int untranslated = 0, left_out = 0;
    puts("untranslated:");
    for (int i = 2; i < argc; i++)
        if (is_source(argv[i]))
            untranslated += read_source(argv[i], false);
    untranslated += print_list(UNTRANSLATED);
    puts("unverified:");
    int unverified = print_list(UNVERIFIED);
    puts("dead:");
    int dead = print_list(DEAD);
    puts("left out:");
    for (int i = 2; i < argc; i++)
        if (is_source(argv[i]))
            left_out += read_source(argv[i], true);
    left_out += print_list(LEFT_OUT);
    int wrong = wrong_entries(&Main) + wrong_entries(&Sound);
    printf("coverage: %d untranslated, %d unverified, %d dead, %d left out\n", untranslated,
           unverified, dead, left_out);
    return untranslated || unverified || wrong;
}

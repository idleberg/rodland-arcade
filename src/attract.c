/* Attract: the loop and its states. Charges as in game.c.

   main sets $F0D7A to 1 and $F3012, $F3014 and $F3016 to 0, and nothing else
   writes them. Where the original tests them, only the way it goes is here:
   the other is another version's. */
#include "game.h"
#include "mem.h"

#define ATTRACT_STATE 0x0F2FE6u
#define ATTRACT_TICKS 0x0F2FE8u /* the state's ticks left; 0 on its first tick */
#define ATTRACT_DEMO 0x0F2FEAu  /* which of three demos is next */
#define P1_HELD WORK_RAM        /* its first word */
#define P2_HELD 0x0F0006u
#define DEMO_INPUT 0x0F4120u  /* the next of the demo's inputs */
#define DEMO_INPUTS 0x0F9000u /* where they're loaded, a tick's two words after another */

/* The three layers at 0, 0 with these flags, and layer 3's tile size on top. */
static void scroll_home(uint16_t flags)
{
    static const uint32_t Layer[3][3] = {/* x, y, flags */
                                         {0x0F0018, 0x0F001C, 0x0F0012},
                                         {0x0F0020, 0x0F0024, 0x0F0014},
                                         {0x0F0028, 0x0F002C, 0x0F0016}};
    for (int i = 0; i < 3; i++) {
        wr16(Layer[i][0], 0);
        wr16(Layer[i][1], 0);
        wr16(Layer[i][2], i == 2 ? flags | 0x10 : flags);
    }
}

/* cols columns of rows words from src, down each column in turn, into tile
   RAM at dst, whose rows are pitch bytes apart. The inner loop's block is blk,
   and the outer's is next. */
static void columns(uint32_t blk, unsigned blk_c, uint32_t next, unsigned next_c, uint32_t dst,
                    unsigned cols, unsigned rows, unsigned pitch, uint32_t src)
{
    for (unsigned c = 0; c < cols; c++) {
        for (unsigned r = 0; r < rows; r++, src += 2) {
            charge(blk, blk_c);
            wr16(dst + 2 * c + pitch * r, rd16(src));
        }
        charge(next, 4 + next_c);
    }
}

/* Spaces over cols columns of 32 rows from dst in layer 3, the row pairs'
   loop at blk and the columns' at next. */
void blank_text(uint32_t blk, uint32_t next, uint32_t dst, unsigned cols)
{
    for (unsigned c = 0; c < cols; c++) {
        for (unsigned r = 0; r < 32; r += 2) {
            charge(blk, 46);
            wr16(dst + 2 * c + 0x40 * r, 0x20);
            wr16(dst + 2 * c + 0x40 * r + 0x40, 0x20);
        }
        charge(next, 4 + 30);
    }
}

/* $E49E, $E5AA: a player's state to 0, their sprite off, and out of
   PLAYERS_ON. */
static void player_clear(uint32_t entry, uint32_t sprite, uint32_t state, uint16_t keep)
{
    charge(entry, 228);
    for (uint32_t i = 0; i < 16; i += 2)
        wr16(sprite + i, rd16(0x0105CA + i));
    for (uint32_t i = 0; i < 0x80; i += 2) {
        charge(entry + 0x46, 22);
        wr16(state + i, 0);
    }
    charge(entry + 0x4C, 4 + 76);
    wr16(PLAYERS_ON, rd16(PLAYERS_ON) & keep);
}

void player1_clear(void) { player_clear(0x00E49E, 0x0F8440, 0x0F4124, 0xFFFE); }
void player2_clear(void) { player_clear(0x00E5AA, 0x0F8450, 0x0F41A4, 0xFFFD); }

/* The text scenes, through the table at $217F2: pages of text, typed a character at
   a time over a picture. Scene 0 is attract's story, 1 and 6 start a game, in episode
   1 and 2, 5 and 12 are their endings, and those before each come between its rounds. If the
   episode was chosen with the code, 13 comes before the last special round, and 14 after it. */
#define STORY_SCENE 0x0F6382u /* the scene's offset in the tables */
#define STORY_PAGES 0x0F6384u
#define STORY_TICKS 0x0F6386u /* on this page */
#define STORY_PAGE 0x0F6388u
#define STORY_DRAWN 0x0F638Au  /* this page's picture is up */
#define STORY_MOUTH 0x0F638Cu  /* the picture is animated */
#define STORY_BUTTON 0x0F638Eu /* ticks button 1 has been down */
#define STORY_HOLD 0x0F6390u   /* ticks left before the next page */
#define STORY_ON 0x0F6392u
#define STORY_WAIT 0x0F6394u      /* ticks left before button 1 counts */
#define STORY_TYPE_MASK 0x0F6396u /* a character every mask + 1 ticks... */
#define STORY_TYPE_SHIFT 0x0F6398u
#define STORY_ANIM_MASK 0x0F639Au
#define STORY_ANIM_SHIFT 0x0F639Cu
#define ROLL_ON 0x0F639Eu /* the staff roll, in place of scene 14's last page */
#define ROLL_TICKS 0x0F63A0u

static const struct {
    uint32_t entry, colours;
    uint8_t pages;
} Story[15] = {
    {0x021832, 0x023AD2, 4}, {0x02185C, 0x023AD2, 3}, {0x021886, 0x023AD2, 1},
    {0x0218B0, 0x023CD2, 3}, {0x0218EC, 0x023CD2, 2}, {0x021916, 0x023CD2, 4},
    {0x02196E, 0x023ED2, 4}, {0x021998, 0x023ED2, 1}, {0x0219C2, 0x023ED2, 2},
    {0x0219EC, 0x023ED2, 6}, {0x021A16, 0x023ED2, 2}, {0x021A40, 0x0240D2, 4},
    {0x021A94, 0x0240D2, 6}, {0x021AEC, 0x0240D2, 4}, {0x021B40, 0x0240D2, 4},
};

/* The scene's and page's entry in the table of tables at table. */
static uint32_t story_entry(uint32_t table)
{
    return rd32(rd32(table + rd16(STORY_SCENE)) + 4u * rd16(STORY_PAGE));
}

/* $2204A, the end of $2201C: queues the page's palette and draws its picture on
   layer 2, if it has one. The original also allows for one ending at $25B56, which
   no page has.
   extra: falling through to its first block. */
static void story_picture(unsigned extra, uint32_t colours)
{
    charge(0x02204A, extra + 118);
    queue_palette(1, colours);
    wr16(STORY_DRAWN, 1);
    charge(0x022076, -2 + 12);
    charge(0x02207C, 76);
    uint32_t src = story_entry(0x022432);
    if (!src) {
        charge(0x022102, 16);
        return;
    }
    charge(0x022092, 2 + 32);
    columns(0x0220A2, 30, 0x0220AC, 26, 0x094046, 6, 12, 0x20, src);
    charge(0x0220B8, 4 + 24);
    charge(0x0220C0, -2 + 16);
}

/* The animated picture's step through the table at $21E42: one frame of it,
   the page's own picture, or neither. */
static void story_animate(uint32_t blk, unsigned blk_c, uint32_t colours)
{
    unsigned shift = rd16(STORY_ANIM_SHIFT) & 63;
    charge(blk, blk_c + 2 * shift);
    switch ((uint16_t)((rd16(STORY_TICKS) & rd16(STORY_ANIM_MASK)) << shift)) {
    case 0: /* $22104 */
        charge(0x022104, 40);
        columns(0x022118, 30, 0x022122, 26, 0x094046, 6, 12, 0x20, 0x025BE6);
        charge(0x02212E, 4 + 36);
        wr16(STORY_MOUTH, 0);
        break;
    case 8:
        story_picture(0, colours);
        break;
    default:
        charge(0x021E40, 16);
    }
}

/* The first $200 bytes of a layer to 0. */
static void story_clear(uint32_t blk, uint32_t layer)
{
    for (uint32_t i = 0; i < 0x200; i += 4) {
        if (i % 16 == 0)
            charge(blk, 64);
        wr32(layer + i, 0);
    }
}

/* Where a page starts: how long button 1 doesn't count for. */
void page_starts(void) { wr16(STORY_WAIT, 60); }

/* $21E52: a tick of button 1, either player's, on a page. Once it counts, it skips the page after
   being held for 4 ticks: true then. The EXTRA bonus's picture has it too, and its words use
   STORY_HOLD, so clearing that is left to the story. */
bool page_skip_step(void)
{
    charge(0x021E52, 26);
    bool down = false;
    if (rd16(STORY_WAIT)) {
        charge(0x021E5A, -2 + 30);
        wr16(STORY_WAIT, (uint16_t)(rd16(STORY_WAIT) - 1));
    } else {
        charge(0x021E64, 70);
        down = (~rd16(IO_P1) | ~rd16(IO_P2)) & 0x10;
    }
    if (down) {
        charge(0x021E80, -2 + 50);
        wr16(STORY_BUTTON, (uint16_t)(rd16(STORY_BUTTON) + 1));
        if (rd16(STORY_BUTTON) >= 4) {
            charge(0x021E90, -2 + 50);
            wr16(STORY_BUTTON, 0);
            return true;
        }
    } else {
        charge(0x021EA0, 20);
        wr16(STORY_BUTTON, 0);
    }
    return false;
}

/* $21FB4: the text off, and the next page. True after the last. */
static bool story_next_page(void)
{
    charge(0x021FB4, 28);
    blank_text(0x021FC2, 0x021FD4, 0x098008, 27);
    charge(0x021FE2, 4 + 122);
    wr16(STORY_DRAWN, 0);
    wr16(STORY_TICKS, 0);
    page_starts();
    uint16_t page = (uint16_t)(rd16(STORY_PAGE) + 1);
    wr16(STORY_PAGE, page);
    bool done = page >= rd16(STORY_PAGES);
    if (done) {
        charge(0x02200A, -2 + 48);
        wr16(STORY_PAGE, 0);
        wr16(STORY_ON, 0);
    }
    charge(0x02201A, 16);
    return done;
}

/* The rest of $21916 and $21A94, the two endings: the last page is left out if the episode was
   chosen with the code, as the game goes on then. Under that page's picture, the code that chooses
   the other episode comes up after a while, if this build has that. Returns the page's colours. */
static uint32_t story_ending(bool one)
{
    uint16_t last = one ? 3 : 5;
    if (rd16(OTHER_EPISODE)) {
        charge(one ? 0x02192E : 0x021AC2, -2 + 20);
        wr16(STORY_PAGES, last);
    }
    charge(one ? 0x021936 : 0x021ACA, one ? 82 : 30);
    if (rd16(STORY_PAGE) != last)
        return Story[one ? 5 : 12].colours;
    charge(one ? 0x021958 : 0x021AD6, 2 + 42);
    if (rd16(STORY_HOLD) == 0x140) {
        charge(0x022136, 42);
        charge(0x022146, -2 + 8);
        charge(0x02214A, 80);
        uint32_t src = rd32(0x02384A + 4u * (rd16(EPISODE) - 1u));
        for (uint32_t c = 0; c < 5; c++) {
            for (uint32_t r = 0; r < 16; r++, src += 2) {
                if (r % 4 == 0)
                    charge(0x022168, 90);
                if (HasEpisode2)
                    wr16(0x094014 + 2 * c + 0x20 * r, rd16(src));
            }
            charge(0x022184, 4 + 26);
        }
        charge(0x022190, 4 + 10);
    } else
        charge(one ? 0x02196A : 0x021AE8, 2 + 10);
    return 0x0242D2;
}

/* The picture beside the names: 10 columns of 6 rows on layer 1. */
static void roll_picture(uint32_t blk, uint32_t src)
{
    for (uint32_t c = 0; c < 10; c++) {
        charge(blk, 142);
        for (uint32_t r = 0; r < 6; r++, src += 2)
            wr16(SCROLL1_RAM + 0x26 + 2 * c + 0x20 * r, rd16(src));
    }
}

/* All of the names on layer 3, below the screen: a list for each column, with how far down it
   starts and then its tiles. */
static void roll_names(void)
{
    uint32_t col = 0x099400, src;
    for (uint32_t list = 0x027E12;; list += 4) {
        charge(0x022276, 36);
        src = rd32(list);
        if (src == 0xFFFFFFFF)
            return;
        charge(0x022280, -2 + 40);
        col += 2;
        if (col == 0x099440) {
            charge(0x02228E, -2 + 12);
            col = 0x09A400;
        }
        charge(0x022294, 12);
        uint32_t dst = col + (uint32_t)(int16_t)rd16(src);
        for (;; dst += 0x40) {
            charge(0x022298, 26);
            src += 2;
            if (rd16(src) == 0xFFFF)
                break;
            charge(0x0222A0, -2 + 26);
            wr16(dst, rd16(src));
        }
    }
}

/* $22194: a tick of the staff roll. The names go up a line every other tick, past four pictures,
   and once they're through, the rest of the page's hold runs out. */
static void staff_roll(void)
{
    unsigned extra = 0;
    charge(0x022194, 30);
    if (!rd16(ROLL_ON)) {
        charge(0x0221A0, 2 + 44);
        wr16(ROLL_ON, 1);
        for (uint32_t i = 0; i < 0x200; i += 4) {
            charge(0x0221B4, 22);
            wr32(SCROLL2_RAM + i, 0);
        }
        charge(0x0221BA, 4 + 88);
        queue_palette(0, 0x0244D2);
        uint32_t src = 0x024AB2;
        for (uint32_t c = 0; c < 16; c++) {
            for (uint32_t r = 0; r < 16; r++, src += 2) {
                if (r % 4 == 0)
                    charge(0x0221E0, 90);
                wr16(SCROLL1_RAM + 2 * c + 0x20 * r, rd16(src));
            }
            charge(0x0221FC, 4 + 26);
        }
        charge(0x022208, 4 + 36);
        roll_picture(0x02221A, 0x0248D2);
        charge(0x022248, 4 + 116);
        wr16(ROLL_TICKS, 0);
        queue_palette(2, 0x0246D2);
        wr16(0x0F0016, 0x13); /* layer 3's flags, as in scroll_home */
        roll_names();
    }
    charge(0x0222A8, 62);
    add16(ROLL_TICKS, 1);
    uint16_t ticks = rd16(ROLL_TICKS);
    if (!(ticks & 1)) {
        charge(0x0222BE, -2 + 50);
        add16(0x0F002C, 1); /* and its y */
        if (rd16(0x0F002C) >= 0x240) {
            charge(0x02232A, 20);
            add16(STORY_HOLD, 0xFFFF);
            charge(0x022330, 16);
            return;
        }
        extra = 2;
    }
    charge(0x0222D0, extra + 18);
    bool shows = ticks & 0x1FF;
    if (shows) {
        charge(0x0222D8, 2 + 36);
        shows = ticks < 0x400;
    }
    if (!shows) {
        charge(0x022330, 16);
        return;
    }
    charge(0x0222E0, -2 + 62);
    roll_picture(0x0222FA, rd32(0x022332 + (ticks >> 6 & 0xC)));
    charge(0x022328, 4 + 16);
}

/* The page has an animated picture. */
static void story_animated(uint32_t blk, uint16_t mask, uint16_t shift)
{
    charge(blk, 2 + 90);
    wr16(STORY_DRAWN, 0);
    wr16(STORY_MOUTH, 1);
    wr16(STORY_ANIM_MASK, mask);
    wr16(STORY_ANIM_SHIFT, shift);
}

/* $217DC for scene 0, and each of the others where the original has it: starts scene
   n, or runs one tick of it. True once it's over. The original takes start and returns
   the end in D7. */
bool story_step(unsigned n, bool start)
{
    if (!n)
        charge(0x0217DC, 64);
    bool one = n == 5, tests_page = n == 3 || n == 11 || n > 12;
    charge(Story[n].entry, one ? 66 : n == 12 ? 118 : tests_page ? 122 : 102);
    wr16(STORY_SCENE, (uint16_t)(4 * n));
    wr16(STORY_PAGES, Story[n].pages);
    wr16(STORY_TYPE_MASK, one ? 15 : 7);
    wr16(STORY_TYPE_SHIFT, one ? 3 : 2);
    uint32_t colours = one || n == 12 ? story_ending(one) : Story[n].colours;
    uint16_t page = rd16(STORY_PAGE);
    if (n == 3 && page == 1) {
        charge(0x0218E2, 2 + 22);
        colours = 0x023AD2;
    } else if (n == 11 && page == 1)
        story_animated(0x021A72, 6, 1);
    else if (n == 13 && page < 3)
        story_animated(0x021B1E, 0xC, 0);
    else if (n == 14 && page < 2) {
        charge(0x021B92, 70);
        wr16(ROLL_ON, 0);
        wr16(STORY_ANIM_MASK, 0xC); /* no page of this scene is animated */
        wr16(STORY_ANIM_SHIFT, 0);
    } else if (n == 14) {
        charge(0x021B70, -2 + 30);
        if (page >= 3) {
            charge(0x021B7C, 2 + 42);
            colours = 0x0242D2;
            if (rd16(STORY_HOLD) == 0xC0) {
                staff_roll();
                return false;
            }
            charge(0x021B8E, 2 + 10);
        }
    }
    charge(0x021BAC, 26);
    charge(0x021BB6, 2 + 30);
    charge(0x021BC0, -2 + 26);
    charge(0x021BCA, 2 + 14);
    if (start) {
        charge(0x021BD0, 2 + 198);
        wr16(STORY_ON, 1);
        wr16(STORY_TICKS, 0);
        wr16(STORY_PAGE, 0);
        wr16(STORY_DRAWN, 0); /* twice: STORY_MOUTH may have been meant */
        wr16(0x0F0020, 0);
        wr16(0x0F0024, 0);
        wr16(STORY_BUTTON, 0);
        wr16(STORY_HOLD, 0);
        page_starts();
        if (n) {
            charge(0x021C1A, -2 + 28);
            story_clear(0x021C28, SCROLL1_RAM);
        }
        charge(0x021C34, (n ? -2 : 0) + 28);
        story_clear(0x021C42, SCROLL2_RAM);
    }
    charge(0x021C4E, (start ? -2 : 0) + 34);

    if (page_skip_step()) {
        wr16(STORY_HOLD, 0);
        return story_next_page();
    }

    charge(0x021EA6, 26);
    uint16_t hold = rd16(STORY_HOLD);
    if (hold) {
        charge(0x021EAE, -2 + 30);
        wr16(STORY_HOLD, --hold);
        if (!hold)
            return story_next_page();
        charge(0x021EB8, 2 + 26);
        if (rd16(STORY_MOUTH)) {
            wr16(STORY_TICKS, (uint16_t)(rd16(STORY_TICKS) + 1));
            story_animate(0x021EC2, 2 + 120, colours);
            charge(0x021EE8, 16);
        } else
            charge(0x02201A, 16);
        return false;
    }

    charge(0x021EEA, 46);
    uint16_t ticks = (uint16_t)(rd16(STORY_TICKS) + 1);
    wr16(STORY_TICKS, ticks);
    if (!rd16(STORY_DRAWN)) {
        charge(0x021EF8, -2 + 26);
        if (!rd16(STORY_MOUTH)) {
            charge(0x02201C, 28);
            blank_text(0x02202A, 0x02203C, 0x098014, 18);
            story_picture(4, colours);
            return false;
        }
        story_animate(0x021F02, 2 + 100, colours);
    }
    charge(0x021F22, 46);
    if (ticks & rd16(STORY_TYPE_MASK)) {
        charge(0x02201A, 16);
        return false;
    }
    /* the page's characters, and their places in tile RAM, up to a 0 */
    unsigned shift = rd16(STORY_TYPE_SHIFT) & 63;
    charge(0x021F34, 2 + 204 + 2 * shift);
    uint32_t i = (uint32_t)(int16_t)((ticks >> shift) - 2);
    uint16_t c = rd16(story_entry(0x02246E) + i);
    if (c) {
        charge(0x021F74, -2 + 64);
        wr16(SCROLL3_RAM + (uint32_t)(int16_t)rd16(story_entry(0x0224AA) + i), c | 0x3000);
    } else {
        charge(0x021F88, 146);
        wr16(STORY_HOLD, rd16(story_entry(0x0224E6)));
    }
    return false;
}

/* $2576, state 0: the story over its frame. */
void attract_story(void)
{
    charge(0x002576, 26);
    if (!rd16(ATTRACT_TICKS)) {
        charge(0x002580, 2 + 274);
        wr16(SOUND_REQUEST, 0);
        scroll_home(3);
        queue_palette(0, 0x01DEE6);
        charge(0x0025EA, -2 + 80);
        draw_map16(0x04A9BA, SCROLL1_RAM, 0xC00);
        charge(0x002602, 16);
        charge(0x002608, 28);
        story_step(0, true);
    }
    charge(0x002612, 44);
    wr16(ATTRACT_TICKS, 300);
    bool done = story_step(0, false);
    charge(0x002622, 14);
    if (done) {
        charge(0x002626, -2 + 20);
        wr16(ATTRACT_TICKS, 1);
    }
    charge(0x00262E, 16);
}

/* $2B00: steps INPUT_CODE_STEP on for each player whose newly pressed inputs
   are the code's next word, and back to 0 when they're anything else. */
void match_input_code(uint32_t code)
{
    static const uint32_t Blk[2][4] = {{0x002B00, 0x002B0E, 0x002B24, 0x002B2E},
                                       {0x002B34, 0x002B3E, 0x002B54, 0x002B5E}};
    for (int p = 0; p < 2; p++) {
        charge(Blk[p][0], p ? 26 : 58);
        uint16_t pressed = rd16(p ? P2_PRESSED : P1_PRESSED);
        if (!pressed)
            continue;
        charge(Blk[p][1], 2 + 60);
        uint16_t step = rd16(INPUT_CODE_STEP);
        if (rd16(code + (uint32_t)(int16_t)(2 * step)) == pressed) {
            charge(Blk[p][3], 20);
            wr16(INPUT_CODE_STEP, (uint16_t)(step + 1));
        } else {
            charge(Blk[p][2], 2 + 30);
            wr16(INPUT_CODE_STEP, 0);
        }
    }
    charge(0x002B64, 52);
}

/* $2990: ten inputs on the title screen bring up the bookkeeping. */
void title_code(void)
{
    charge(0x002990, 30);
    match_input_code(0x002B6A);
    charge(0x00299A, 34);
    if (rd16(INPUT_CODE_STEP) >= 10) {
        charge(0x0029A8, 2 + 44);
        bookkeeping_call(8);
        charge(0x0029B6, 80);
        wr16(VREG_ACTIVE_LAYERS, 0xF);
        wr16(INPUT_CODE_STEP, 0);
        wr16(ATTRACT_TICKS, 1);
    }
    charge(0x0029D0, 16);
}

/* $2630, state 1: the title, with the episode's number. */
void attract_title(void)
{
    charge(0x002630, 26);
    if (!rd16(ATTRACT_TICKS)) {
        charge(0x00263A, 2 + 318);
        wr16(SOUND_REQUEST, 0x1A);
        scroll_home(3);
        queue_palette(0, 0x01DEE6);
        wr16(PALETTE_CYCLE, 1);
        bool one = rd16(EPISODE) == 1;
        charge(one ? 0x0026B6 : 0x0026DE, (one ? -2 : 0) + 26);
        charge(one ? 0x0026BE : 0x0026E6, -2 + 80);
        draw_map16(one ? 0x04A1BA : 0x04A3BA, SCROLL1_RAM, 0xC00);
        charge(one ? 0x0026D6 : 0x0026FE, 16);
        if (one)
            charge(0x0026DC, 10);
        charge(0x002704, 70);
        charge(0x002722, 26);
        charge(0x00272A, -2 + 30);
        charge(0x002738, 20);
        draw_map32(0x0491BA, SCROLL3_RAM, 0);
        charge(0x00273E, 46);
        uint32_t blk = one ? 0x00274E : 0x0027AE;
        charge(blk, (one ? -2 : 0) + 102);
        charge(blk + 0x1A, -2 + 50);
        charge(blk + 0x2E, -2 + 24);
        charge(blk + 0x3A, 8);
        /* columns, with a block at the top of each */
        uint32_t src = one ? 0x002910 : 0x002950;
        for (uint32_t c = 0; c < 2; c++, src += 32) {
            charge(blk + 0x3E, 12);
            columns(blk + 0x44, 38, blk + 0x50, 26, 0x09821A + 2 * c, 1, 16, 0x40, src);
        }
        charge(blk + 0x5A, 4 + (one ? 62 : 52));
        charge(0x00280C, 26);
        charge(0x002842, 30);
        charge(0x00284C, -2 + 26);
        charge(0x002854, -2 + 60);
        for (uint32_t c = 0; c < 3; c++) {
            charge(0x002862, 12);
            for (uint32_t r = 0; r < 12; r++) {
                charge(0x002868, 38);
                wr16(0x098284 + 2 * c + 0x40 * r, 0);
            }
            charge(0x002874, 4 + 26);
        }
        charge(0x00287E, 4 + 44);
        charge(0x002882, 20);
        wr16(ATTRACT_TICKS, 300);
    }
    charge(0x00288A, 18);
    title_code();
    charge(0x00288E, 16);
}

/* The high-score screen: the table scrolls up, then holds, while two groups
   of three sprites act out a script. */
#define HISCORE_HOLD 0x0F60ACu
#define HISCORE_STATE 0x0F60AEu   /* 0 scrolling, 1 there, 2 holding */
#define HISCORE_ACTORS 0x0F60B0u  /* 2 of 14 bytes */
#define HISCORE_SPRITES 0x0F60CCu /* 2 groups of 3, 8 bytes each */

/* $1F4A0: characters down the screen from dst, to a 0. The original also
   places $9E apart, which only the other version's text has. */
static uint32_t hiscore_text(uint32_t src, uint32_t dst)
{
    for (;;) {
        charge(0x01F4A0, 18);
        uint16_t c = rd16(src);
        src += 2;
        if (!c)
            break;
        charge(0x01F4A6, 2 + 26);
        charge(0x01F4B2, 2 + 30);
        wr16(dst, c);
        dst += 0x40;
    }
    charge(0x01F4C0, 16);
    return src;
}

/* n BCD digits from the top of v, leading zeros but the last as spaces, down
   the screen from dst. Blocks from blk, the bits' shift bit_c each. */
static uint32_t hiscore_digits(uint32_t blk, unsigned bit_c, uint32_t v, unsigned n, uint32_t dst)
{
    bool shown = false;
    while (n--) {
        charge(blk, 8);
        for (int i = 0; i < 4; i++)
            charge(blk + 0x04, bit_c);
        unsigned d = v >> 28, extra = 0;
        v <<= 4;
        charge(blk + 0x0C, 4 + 14);
        if (n) {
            charge(blk + 0x12, 2 + 14);
            shown |= d != 0;
            extra = 2;
        }
        if (shown || !n) {
            charge(blk + 0x18, extra + 26);
            wr16(dst, (uint16_t)(d | 0x30));
        } else {
            charge(blk + 0x24, 8);
            wr16(dst, 0x20);
        }
        charge(blk + 0x28, 38);
        dst += 0x40;
    }
    return dst;
}

/* $1EE44: draws the table on layer 3, below the screen, and resets the script. */
void hiscore_screen_init(void)
{
    charge(0x01EE44, 72);
    wr16(0x0F0018, 0);
    wr16(0x0F001C, 0);
    for (uint32_t i = 0; i < 0x200; i += 4) {
        charge(0x01EE64, 34);
        wr32(0x094200 + i, 0);
        wr32(0x094400 + i, 0);
    }
    charge(0x01EE6C, 4 + 24);
    for (uint32_t r = 0; r < 17; r++) {
        charge(0x01EE78, 4);
        for (uint32_t c = 0; c < 4; c++) {
            charge(0x01EE7A, 18);
            wr16(0x094200 + 0x20 * r + 2 * c, 1);
        }
        charge(0x01EE80, 4 + 22);
    }
    charge(0x01EE88, 4 + 88);
    wr16(0x0F0020, 0x200);
    wr16(0x0F0024, 0);
    for (uint32_t i = 0; i < 0x800; i += 4) {
        charge(0x01EEB0, 46);
        wr32(0x099000 + i, 0);
        wr32(0x09A000 + i, 0);
        wr32(0x09B000 + i, 0);
    }
    charge(0x01EEBA, 4 + 54);
    charge(0x01EED2, 2 + 12);
    /* the heading, then each place's rank, at the tile addresses in $1F4C2 */
    uint32_t place = 0x01F4C2, text = 0x01F698;
    do {
        charge(0x01EED8, 30);
        text = hiscore_text(text, rd32(place));
        place += 4;
        charge(0x01EEDE, 22);
    } while (rd16(place) != 0xFFFF);
    charge(0x01EEE4, -2 + 28);
    place = 0x01F4C6;
    for (uint32_t rec = HISCORE_TABLE; rec < HISCORE_TABLE + 25 * 22; rec += 22, place += 4) {
        charge(0x01EEF2, 44);
        uint32_t a = hiscore_digits(0x01EEFE, 28, rd32(rec), 8, rd32(place) + 0x1C0);
        charge(0x01EF34, 4 + 42);
        charge(0x01EF46, 2 + 12);
        charge(0x01EF4C, 44);
        wr16(a, 0x1E0);
        wr16(a + 0x40, 0x1E1);
        a += 0xC0;
        for (uint32_t i = 0; i < 16; i += 2, a += 0x40) {
            charge(0x01EF5C, 46);
            wr16(a, rd16(rec + 4 + i));
        }
        charge(0x01EF6C, 4 + 28);
        hiscore_digits(0x01EF76, 26, (uint32_t)mem[rec + 21] << 24, 2, a + 0x80);
        charge(0x01EFAC, 4 + 22);
    }
    charge(0x01EFB4, 4 + 60);
    wr16(0x0F0028, 0);
    wr16(0x0F002C, 0x300);
    clear_sprites();
    charge(0x01EFCA, 238);
    for (uint32_t i = 0; i < 28; i += 2)
        wr16(HISCORE_ACTORS + i, i == 14 ? 0x40 : 0);
    uint32_t src = 0x01F026;
    if (rd16(EPISODE) != 1) {
        charge(0x01F00A, 2 + 12);
        src = 0x01F056;
    }
    for (uint32_t i = 0; i < 48; i += 8) {
        charge(0x01F010, 58);
        for (uint32_t w = 0; w < 8; w += 2)
            wr16(HISCORE_SPRITES + i + w, rd16(src + i + w));
    }
    charge(0x01F01C, 4 + 40);
    wr16(HISCORE_STATE, 0);
}

/* $1F0D4: each actor's script: records of ticks, speed in x, animation, its
   rate, and the sprites to start with, if any. */
void hiscore_actors_step(void)
{
    charge(0x01F0D4, 82);
    uint32_t scripts = 0x01F1BC, anims = 0x01F2FC;
    if (rd16(EPISODE) != 1) {
        charge(0x01F0FA, 2 + 24);
        scripts = 0x01F1E4, anims = 0x01F3A4;
    }
    for (uint32_t n = 0; n < 2; n++, scripts += 20, anims += 12) {
        uint32_t a = HISCORE_ACTORS + 14 * n, s = HISCORE_SPRITES + 24 * n;
        charge(0x01F106, 18);
        if (!rd16(a)) {
            charge(0x01F10C, 2 + 122);
            uint32_t rec = rd32(scripts + (uint32_t)(int16_t)(rd16(a + 4) << 2));
            wr16(a, rd16(rec));
            wr16(a + 2, rd16(rec + 2));
            wr16(a + 12, rd16(rec + 4));
            wr16(a + 8, rd16(rec + 6));
            uint32_t src = rd32(rec + 8);
            if (src) {
                charge(0x01F12A, 2 + 12);
                for (uint32_t i = 0; i < 24; i += 8) {
                    charge(0x01F130, 86);
                    for (uint32_t w = 0; w < 8; w += 2)
                        wr16(s + i + w, rd16(src + i + w));
                }
            }
            charge(0x01F146, (src ? 4 : 0) + 26);
            wr16(a + 4, (uint16_t)(rd16(a + 4) + 1));
        } else {
            charge(0x01F14E, 82);
            for (uint32_t i = 2; i < 24; i += 8)
                wr16(s + i, (uint16_t)(rd16(s + i) + rd16(a + 2)));
            uint16_t anim = rd16(a + 12);
            if (anim) {
                charge(0x01F166, 2 + 66);
                uint32_t tiles = rd32(anims + (uint32_t)(int16_t)((anim - 1) << 2));
                if ((int16_t)rd16(a + 6) >= (int16_t)rd16(a + 8)) {
                    charge(0x01F17A, 2 + 138);
                    uint16_t step = (rd16(a + 10) + 1) & 3;
                    wr16(a + 10, step);
                    for (uint32_t i = 0; i < 3; i++)
                        wr16(s + 6 + 8 * i, rd16(tiles + 8 * i + 2u * step));
                    wr16(a + 6, 0);
                }
            }
            charge(0x01F1A0, 28);
            wr16(a, (uint16_t)(rd16(a) - 1));
            wr16(a + 6, (uint16_t)(rd16(a + 6) + 1));
        }
        charge(0x01F1A6, 58);
    }
    charge(0x01F1BA, 4 + 16);
}

/* $1F44C: the actors' sprites into the sprite table. */
void hiscore_actors_draw(void)
{
    static const uint32_t Dst[6] = {0x0F8448, 0x0F83A8, 0x0F83B8, 0x0F8458, 0x0F83C8, 0x0F83D8};
    charge(0x01F44C, 88);
    for (uint32_t i = 0; i < 6; i++) {
        if (i == 3)
            charge(0x01F478, 4 + 76);
        else if (i)
            charge(i < 3 ? 0x01F468 : 0x01F48E, 70);
        for (uint32_t w = 0; w < 8; w += 2)
            wr16(Dst[i] + w, rd16(HISCORE_SPRITES + 8 * i + w));
    }
    charge(0x01F49E, 4 + 16);
}

/* $1F086 and on, through the table at $1EE38 by HISCORE_STATE. True when the screen has been held
   long enough. */
static bool hiscore_scroll(void)
{
    bool done = false;
    switch (rd16(HISCORE_STATE)) {
    case 0:
        charge(0x01F086, 30);
        if (rd16(0x0F002C) > 0x100) {
            charge(0x01F09E, 20);
            wr16(0x0F002C, (uint16_t)(rd16(0x0F002C) - 1));
        } else {
            charge(0x01F092, 2 + 30);
            wr16(HISCORE_STATE, 1);
        }
        charge(0x01F0A4, 20);
        break;
    case 1:
        charge(0x01F0A8, 60);
        wr16(HISCORE_STATE, 2);
        wr16(HISCORE_HOLD, 0);
        break;
    default:
        charge(0x01F0BA, 58);
        wr16(HISCORE_HOLD, (uint16_t)(rd16(HISCORE_HOLD) + 1));
        done = rd16(HISCORE_HOLD) >= 0x22C;
        if (done)
            charge(0x01F0D0, 2 + 4);
        charge(0x01F0D2, 16);
    }
    return done;
}

/* $1EE04: starts the high-score screen, or runs one tick of it. True once
   it's over. The original takes start and returns the end in D7. */
bool hiscore_screen_step(bool start)
{
    bool done = false;
    charge(0x01EE04, 134);
    if (start) {
        charge(0x01EE0E, 2 + 18);
        hiscore_screen_init();
        charge(0x01EE12, 10);
    } else {
        charge(0x01EE16, 72);
        done = hiscore_scroll();
        charge(0x01EE2A, 18);
        hiscore_actors_step();
    }
    charge(0x01EE2E, 18);
    hiscore_actors_draw();
    charge(0x01EE32, 140);
    return done;
}

/* $2B8A, state 3: the high scores. */
void attract_hiscores(void)
{
    charge(0x002B8A, 26);
    if (!rd16(ATTRACT_TICKS)) {
        charge(0x002B94, 2 + 274);
        wr16(SOUND_REQUEST, 0);
        scroll_home(3);
        queue_palette(0, 0x01DEE6);
        charge(0x002BFE, -2 + 70);
        charge(0x002C1C, 20);
        charge(0x002C22, 20);
        draw_map16(0x04A7BA, SCROLL1_RAM, 0xC00);
        charge(0x002C28, 16);
        charge(0x002C2E, 28);
        hiscore_screen_step(true);
    }
    charge(0x002C38, 48);
    wr16(ATTRACT_TICKS, 300);
    bool done = hiscore_screen_step(false);
    charge(0x002C4A, 14);
    if (done) {
        charge(0x002C4E, -2 + 20);
        wr16(ATTRACT_TICKS, 1);
    }
    charge(0x002C56, 16);
}

/* $2E36: INSERT COIN, blinking, or INSERT COINS where a credit takes more. */
void insert_coin_text(void)
{
    charge(0x002E36, 70);
    if (!(rd16(ATTRACT_TICKS) & 0x10)) {
        charge(0x002E76, 68);
        draw_text_at(0x002EC2);
    } else {
        charge(0x002E44, -2 + 30);
        if (rd16(COIN_A_COINS) == 1) {
            charge(0x002E4E, -2 + 68);
            draw_text_at(0x002E8E);
            charge(0x002E60, 10);
        } else {
            charge(0x002E62, 68);
            draw_text_at(0x002EA8);
            charge(0x002E74, 10);
        }
    }
    charge(0x002E88, 60);
}

/* $8350: this demo's recorded inputs into RAM. */
void demo_load(void)
{
    charge(0x008350, 152);
    uint32_t src = rd32(rd32(0x008388 + 4u * rd16(EPISODE)) + 4u * rd16(ATTRACT_DEMO));
    for (uint32_t i = 0; i < 0x1000; i += 2) {
        charge(0x00837C, 22);
        wr16(DEMO_INPUTS + i, rd16(src + i));
    }
    charge(0x008382, 4 + 52);
}

/* $82F8: a tick's recorded inputs as what the players hold. */
void demo_input(void)
{
    charge(0x0082F8, 132);
    uint32_t src = rd32(DEMO_INPUT);
    wr16(P1_HELD, rd16(src));
    wr16(P2_HELD, rd16(src + 2));
    wr32(DEMO_INPUT, src + 4);
}

/* The demo's first tick: its round set up as game_session does, over a frame. */
static void demo_start(void)
{
    charge(0x002C80, 2 + 200);
    scroll_home(2);
    objects_init();
    charge(0x002CCE, 182);
    wr16(ATTRACT_TICKS, 1000);
    uint32_t demo = rd32(0x002E12 + 4u * rd16(EPISODE)) + 4u * rd16(ATTRACT_DEMO);
    wr16(ROUND, rd16(demo));
    wr16(ROUND_BCD, rd16(demo + 2));
    round_scroll_in(true);
    bool done;
    do {
        charge(0x002D0A, 20);
        wait_vblank();
        charge(0x002D10, 20);
        done = round_scroll_in(false);
        charge(0x002D16, 14);
    } while (!done);
    charge(0x002D1A, -2 + 40);
    player1_init();
    charge(0x002D26, 60);
    player2_init();
    charge(0x002D38, 40);
    draw_scene();
    charge(0x002D44, 76);
    wr32(0x0F306C, 0); /* ROUND_SECONDS, ROUND_TICKS */
    wr32(0x0F3070, 0);
    high_score_load();
    charge(0x002D56, 20);
    high_name_load();
    charge(0x002D5C, 20);
    enemies_init();
    charge(0x002D62, 100);
    wr16(0x0F48B0, 0);
    wr16(0x0F48B2, 0);
    wr16(0x0F4106, 0);
    wr16(0x0F306A, 0);
    warps_init();
    charge(0x002D80, 20);
    risers_init();
    charge(0x002D86, 20);
    drifters_init();
    charge(0x002D8C, 20);
    bobbers_init();
    charge(0x002D92, 20);
    sound_reset();
    charge(0x002D98, 40);
    wr16(SOUND_REQUEST, 0x14);
    demo_load();
}

/* $2C58, state 2: a round, played by recorded inputs. The original goes another
   way round where ROUND is negative, which no demo's is. */
void attract_demo(void)
{
    charge(0x002C58, 34);
    if (rd16(IO_DSW) & 0x700) {
        charge(0x002C72, 18);
        insert_coin_text();
    } else {
        charge(0x002C64, -2 + 36);
        draw_credits(rd16(ATTRACT_TICKS));
        charge(0x002C70, 10);
    }
    charge(0x002C76, 26);
    if (!rd16(ATTRACT_TICKS))
        demo_start();
    charge(0x002DA6, 26);
    charge(0x002DAE, -2 + 20);
    draw_high_score();
    charge(0x002DB4, 20);
    demo_input();
    charge(0x002DBA, 20);
    players_step();
    charge(0x002DC0, 20);
    objects_step();
    charge(0x002DC6, 20);
    enemies_step();
    charge(0x002DCC, 20);
    collisions_step();
    charge(0x002DD2, 20);
    ladders_step();
    charge(0x002DD8, 20);
    risers_step();
    charge(0x002DDE, 20);
    drifters_step();
    charge(0x002DE4, 20);
    bobbers_step();
    charge(0x002DEA, 10);
    charge(0x002E10, 16);
}

/* From attract_loop, with credits or a start button in free play: the game,
   and the default episode again after it. extra: falling
   through to its first block. */
static void attract_start(unsigned extra)
{
    charge(0x002426, extra + 80);
    wr16(PALETTE_CYCLE, 0);
    wr16(GAME_ACTIVE, 0xFFFF);
    wr16(SOUND_REQUEST, 0);
    sound_update();
    charge(0x002442, 344);
    wr16(SOUND_REQUEST, 0x600);
    scroll_home(3);
    wr32(0x0F2FEE, 0);
    wr32(0x0F2FFE, 0);
    wr32(MAP3, 0);
    wr16(ATTRACT_STATE, 0);
    wr16(ATTRACT_TICKS, 0);
    game_session(GAME_START);
    charge(0x0024B6, 56);
    wr16(EPISODE, 1);
    if (!(rd16(IO_DSW) & 0x10)) {
        charge(0x0024CA, -2 + 20);
        wr16(EPISODE, 2);
    }
    charge(0x0024D2, 48);
    wr16(EPISODE_SELECT, rd16(EPISODE));
    palette_load_banks();
}

/* From attract_loop, when a state's ticks have run out: a clear screen, and
   the next state. The demo changes each time round. */
static void attract_next_state(void)
{
    charge(0x002502, -2 + 40);
    wr16(PALETTE_CYCLE, 0);
    clear_sprites();
    charge(0x00250E, 20);
    clear_scroll1();
    charge(0x002514, 20);
    clear_scroll2();
    charge(0x00251A, 20);
    clear_scroll3();
    charge(0x002520, 20);
    player1_clear();
    charge(0x002526, 20);
    player2_clear();
    charge(0x00252C, 78);
    wr32(DEMO_INPUT, DEMO_INPUTS);
    wr16(ATTRACT_STATE, (uint16_t)(rd16(ATTRACT_STATE) + 1));
    if ((int16_t)rd16(ATTRACT_STATE) < 4)
        return;
    charge(0x002546, -2 + 70);
    wr16(ATTRACT_STATE, 0);
    wr16(ATTRACT_DEMO, (uint16_t)(rd16(ATTRACT_DEMO) + 1));
    if ((int16_t)rd16(ATTRACT_DEMO) >= 3) {
        charge(0x00255C, -2 + 20);
        wr16(ATTRACT_DEMO, 0);
    }
    charge(0x002562, 10);
}

/* $23EC, which main runs into: never returns. */
void attract_loop(void)
{
    for (;; charge(0x0024E2, 10)) {
        charge(0x0023EC, 20);
        wait_vblank();
        charge(0x0023F2, 20);
        sound_update();
        charge(0x0023F8, 34);
        if (rd16(IO_DSW) & 0x700) {
            charge(0x00241C, 26);
            if (rd16(CREDITS)) {
                attract_start(2);
                continue;
            }
        } else {
            charge(0x002404, -2 + 30);
            bool start = mem[SYSTEM_HELD + 1] & 1;
            if (!start) {
                charge(0x00240E, -2 + 30);
                start = mem[SYSTEM_HELD + 1] & 2;
            }
            if (start) {
                attract_start(0);
                continue;
            }
            charge(0x002418, -2 + 10);
        }
        charge(0x0024E6, 80);
        wr16(GAME_ACTIVE, 0);
        switch (rd16(ATTRACT_STATE)) {
        case 0:
            attract_story();
            break;
        case 1:
            attract_title();
            break;
        case 2:
            attract_demo();
            break;
        default:
            attract_hiscores();
        }
        charge(0x0024FA, 30);
        uint16_t ticks = (uint16_t)(rd16(ATTRACT_TICKS) - 1);
        wr16(ATTRACT_TICKS, ticks);
        if (!ticks)
            attract_next_state();
    }
}

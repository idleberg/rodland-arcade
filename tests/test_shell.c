/* The shell, headless: SDL's dummy video and virtual gamepads. */
#undef NDEBUG /* the checks must run in every build type (ADR 0006) */
#include <assert.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "chips.h"
#include "config.h"
#include "game.h"
#include "host.h"
#include "mem.h"
#include "net.h"
#include "shell.h"

static romset Rs;

/* No game's ROM in CI, so a made-up one. In layer 3's tile for each ASCII code, every line's
   pixels are the code's bits. The text's colours are plain ones, not the game's. */
#define GREEN 0x00FF00u
#define PINK 0xFF00FFu
#define BLUE 0x0000FFu
#define WHITE 0xFFFFFFu /* SDL's font */

static void make_rom(void)
{
    static const uint8_t Colour[3][2] = {{0x0F, 0x04}, {0xF0, 0xFA}, {0x00, 0xF2}};
    for (int i = 0; i < 3; i++) {
        uint8_t *pal = Rs.main + 0x475BA + 32 * i;
        memcpy(pal, Colour[i], 2);       /* pen 0 */
        memcpy(pal + 30, "\xFF\xFE", 2); /* pen 15: white, if it were drawn */
    }
    memset(Rs.scroll3, 0xFF, sizeof Rs.scroll3); /* pen 15, transparent */
    for (int c = '!'; c < 0x80; c++)
        for (int i = 0; i < 64; i++)
            if (c >> (7 - i % 8) & 1)
                Rs.scroll3[c * 32 + i / 2] &= i & 1 ? 0xF0 : 0x0F;
}

/* Before each shell_open: SDL_Quit clears the hints. */
static void headless(const char *audio_driver)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software"); /* it keeps the picture it presented */
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, audio_driver);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    /* the virtual pads alone, not the developer's own */
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0x1234/0x5678");
}

/* The game's changes, which main.c turns on. */
static void as_played(bool on)
{
    NoSlowdown = FastTransition = SteadyEnemies = FreePlayContinue = EpisodeBySwitch = on;
}

/* A virtual gamepad, as if plugged in now. */
static SDL_Joystick *plug_in(void)
{
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.vendor_id = 0x1234;
    desc.product_id = 0x5678;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    SDL_Joystick *pad = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
    assert(pad);
    return pad;
}

static void unplug(SDL_Joystick *pad)
{
    assert(SDL_DetachVirtualJoystick(SDL_GetJoystickID(pad)));
    SDL_CloseJoystick(pad);
}

static void button(SDL_Joystick *pad, SDL_GamepadButton b, bool down)
{
    assert(SDL_SetJoystickVirtualButton(pad, b, down));
}

/* The ports after the next line 240, active low, as the board has them. */
static void expect(unsigned system, unsigned p1, unsigned p2)
{
    shell_line240();
    SDL_Log("SYSTEM %04X P1 %04X P2 %04X", rd16(IO_SYSTEM), rd16(IO_P1), rd16(IO_P2));
    assert(rd16(IO_SYSTEM) == system);
    assert((rd16(IO_P1) & 0xFF) == p1);
    assert((rd16(IO_P2) & 0xFF) == p2);
}

/* The bits as MAME's ports list them for rodlanda: right, left, down, up,
   BUTTON1, BUTTON2 from bit 0; START1 and START2 in SYSTEM's bits 0 and 1. A player's
   button 1 is their START too. */
static void test_pads_play(void)
{
    expect(0xFFFF, 0xFF, 0xFF);
    SDL_Joystick *a = plug_in(), *b = plug_in();
    static const struct {
        SDL_GamepadButton button;
        unsigned port;
    } Buttons[] = {
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 0xFE}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0xFD},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, 0xF7},    {SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0xFB},
        {SDL_GAMEPAD_BUTTON_EAST, 0xDF},       {SDL_GAMEPAD_BUTTON_BACK, 0xFF}, /* no coins */
        {SDL_GAMEPAD_BUTTON_START, 0xFF},
    };
    for (int i = 0; i < (int)SDL_arraysize(Buttons); i++) {
        button(a, Buttons[i].button, true);
        expect(0xFFFF, Buttons[i].port, 0xFF);
        button(a, Buttons[i].button, false);
        button(b, Buttons[i].button, true);
        expect(0xFFFF, 0xFF, Buttons[i].port);
        button(b, Buttons[i].button, false);
    }
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, true);
    expect(0xFFFE, 0xEF, 0xFF);
    button(b, SDL_GAMEPAD_BUTTON_SOUTH, true);
    expect(0xFFFC, 0xEF, 0xEF);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, false);
    expect(0xFFFD, 0xFF, 0xEF);
    unplug(a);
    unplug(b);
    expect(0xFFFF, 0xFF, 0xFF);
}

static void test_the_stick_moves_past_its_dead_zone(void)
{
    SDL_Joystick *a = plug_in();
    static const struct {
        Sint16 x, y;
        unsigned port;
    } Stick[] = {
        {32767, 0, 0xFE},    {-32768, 0, 0xFD},     {0, -32768, 0xF7},
        {0, 32767, 0xFB},    {23170, -23170, 0xF6}, /* a full diagonal */
        {4000, -4000, 0xFF},                        /* a worn stick at rest */
    };
    for (int i = 0; i < (int)SDL_arraysize(Stick); i++) {
        assert(SDL_SetJoystickVirtualAxis(a, SDL_GAMEPAD_AXIS_LEFTX, Stick[i].x));
        assert(SDL_SetJoystickVirtualAxis(a, SDL_GAMEPAD_AXIS_LEFTY, Stick[i].y));
        expect(0xFFFF, Stick[i].port, 0xFF);
    }
    unplug(a);
}

/* SDL's own keyboard state: with no window in focus, nothing else writes it. */
static void key(SDL_Scancode k, bool down) { ((bool *)SDL_GetKeyboardState(NULL))[k] = down; }

static void test_the_keyboard_is_player_2(void)
{
    static const struct {
        SDL_Scancode key;
        unsigned system, port;
    } Keys[] = {
        {SDL_SCANCODE_RIGHT, 0xFFFF, 0xFE},
        {SDL_SCANCODE_LEFT, 0xFFFF, 0xFD},
        {SDL_SCANCODE_UP, 0xFFFF, 0xF7},
        {SDL_SCANCODE_DOWN, 0xFFFF, 0xFB},
        {SDL_SCANCODE_Z, 0xFFFD, 0xEF},
        {SDL_SCANCODE_X, 0xFFFF, 0xDF},
        /* MAME's starts, coins, service coin and service switch: not here */
        {SDL_SCANCODE_1, 0xFFFF, 0xFF},
        {SDL_SCANCODE_2, 0xFFFF, 0xFF},
        {SDL_SCANCODE_5, 0xFFFF, 0xFF},
        {SDL_SCANCODE_6, 0xFFFF, 0xFF},
        {SDL_SCANCODE_9, 0xFFFF, 0xFF},
        {SDL_SCANCODE_F2, 0xFFFF, 0xFF},
    };
    for (int i = 0; i < (int)SDL_arraysize(Keys); i++) {
        key(Keys[i].key, true);
        expect(Keys[i].system, 0xFF, Keys[i].port);
        key(Keys[i].key, false);
    }
}

static void test_a_pad_and_the_keyboard_are_two_players(void)
{
    SDL_Joystick *a = plug_in();
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, true);
    key(SDL_SCANCODE_Z, true);
    expect(0xFFFC, 0xEF, 0xEF);
    key(SDL_SCANCODE_Z, false);
    button(a, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
    key(SDL_SCANCODE_LEFT, true);
    key(SDL_SCANCODE_X, true);
    expect(0xFFFE, 0xEE, 0xDD);
    key(SDL_SCANCODE_LEFT, false);
    key(SDL_SCANCODE_X, false);
    unplug(a);
    expect(0xFFFF, 0xFF, 0xFF);
}

static void test_opposite_directions_are_neither(void)
{
    SDL_Joystick *a = plug_in(), *b = plug_in(); /* b and the keyboard are both player 2's */
    key(SDL_SCANCODE_LEFT, true);
    button(b, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
    button(b, SDL_GAMEPAD_BUTTON_DPAD_UP, true);
    expect(0xFFFF, 0xFF, 0xF7);
    key(SDL_SCANCODE_DOWN, true);
    expect(0xFFFF, 0xFF, 0xFF);
    key(SDL_SCANCODE_LEFT, false);
    key(SDL_SCANCODE_DOWN, false);
    unplug(a);
    unplug(b);
}

static void test_a_waiting_pad_takes_the_free_player(void)
{
    SDL_Joystick *a = plug_in(), *b = plug_in(), *c = plug_in();
    button(b, SDL_GAMEPAD_BUTTON_SOUTH, true);
    button(c, SDL_GAMEPAD_BUTTON_EAST, true);
    expect(0xFFFD, 0xFF, 0xEF);
    unplug(a);
    expect(0xFFFD, 0xDF, 0xEF); /* c is player 1, b stays player 2 */
    unplug(b);
    unplug(c);
    expect(0xFFFF, 0xFF, 0xFF);
}

/* A press for the menu, as an event: on the keyboard, or on a gamepad. */
typedef struct {
    SDL_Scancode key;
    SDL_GamepadButton button;
} press;
static const press Open = {SDL_SCANCODE_ESCAPE, SDL_GAMEPAD_BUTTON_GUIDE},
                   Back = {SDL_SCANCODE_ESCAPE, SDL_GAMEPAD_BUTTON_EAST},
                   Pick = {SDL_SCANCODE_Z, SDL_GAMEPAD_BUTTON_SOUTH},
                   Up = {SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP},
                   Down = {SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
                   Left = {SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
                   Right = {SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT};

static void push(bool pad, press p)
{
    SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = p.key, .down = true}},
              b = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                               .button = (Uint8)p.button,
                               .down = true}};
    assert(SDL_PushEvent(pad ? &b : &e));
}

/* Goes so many lines down from where the menu is, and picks that one. */
static void push_pick(bool pad, int down)
{
    while (down--)
        push(pad, Down);
    push(pad, Pick);
}

/* Opens the menu and goes to one of its pages. It takes as many Backs to close it. */
enum { MAIN = 1, OPTIONS, CONTROLS_PAGE };

static void push_page(bool pad, int page)
{
    push(pad, Open);
    if (page >= OPTIONS)
        push_pick(pad, 1);
    if (page >= CONTROLS_PAGE)
        push_pick(pad, 2);
}

static void push_close(bool pad, int page)
{
    while (page--)
        push(pad, Back);
}

/* Which way line 240 leaves the game: 0 if it returns to it. */
static int leaves(void)
{
    int how = SHELL_QUIT;
    switch (setjmp(ShellExit)) {
    case 0:
        shell_line240();
        return 0;
    case SHELL_RESET:
        how = SHELL_RESET;
        break;
    case SHELL_LAUNCH:
        how = SHELL_LAUNCH;
    }
    /* SDL_PollEvent left its end mark in the queue, and the next frame stops at it */
    shell_line240();
    return how;
}

static int leaves_by(SDL_Event e)
{
    assert(SDL_PushEvent(&e));
    return leaves();
}

static void test_f3_resets_and_closing_quits(void)
{
    SDL_Event f3 = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_F3, .down = true}};
    SDL_Event quit = {.type = SDL_EVENT_QUIT};
    assert(leaves_by(f3) == SHELL_RESET);
    push(false, Open); /* from the menu too */
    assert(leaves_by(f3) == SHELL_RESET);
    f3.key.repeat = true; /* held: one reset, not one a frame */
    assert(leaves_by(f3) == 0);
    assert(leaves_by(quit) == SHELL_QUIT);
    push(false, Open);
    assert(leaves_by(quit) == SHELL_QUIT);
}

static Uint32 SDLCALL close_later(void *userdata, SDL_TimerID id, Uint32 ms)
{
    (void)userdata, (void)id, (void)ms;
    push(false, Back);
    return 0;
}

/* The game waits in its line-240 call for as long as the menu is open. */
static void test_the_menu_pauses_the_game(void)
{
    const SDL_Event opens[] = {
        {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_ESCAPE, .down = true}},
        {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                     .button = SDL_GAMEPAD_BUTTON_GUIDE,
                     .down = true}},
        {.type = SDL_EVENT_WINDOW_FOCUS_LOST},
    };
    for (int i = 0; i < (int)SDL_arraysize(opens); i++) {
        Uint64 t0 = SDL_GetTicks();
        assert(SDL_AddTimer(200, close_later, NULL));
        assert(leaves_by(opens[i]) == 0);
        assert(SDL_GetTicks() - t0 >= 190);
    }
}

/* Resume, Options, Reset, Quit. The other pages' lines have their own tests below. */
static void test_the_main_list_works_from_either_device(void)
{
    for (int pad = 0; pad < 2; pad++) {
        push_page(pad, MAIN);
        push_pick(pad, 0);
        assert(leaves() == 0);
        push_page(pad, MAIN);
        push_close(pad, MAIN);
        assert(leaves() == 0);
        push_page(pad, MAIN);
        push_pick(pad, 2);
        assert(leaves() == SHELL_RESET);
        push_page(pad, MAIN);
        push_pick(pad, 3);
        assert(leaves() == SHELL_QUIT);
        push_page(pad, MAIN); /* round the top to Quit */
        push(pad, Up);
        push_pick(pad, 0);
        assert(leaves() == SHELL_QUIT);
        push_page(pad, MAIN); /* round the bottom to Resume */
        push_pick(pad, 4);
        assert(leaves() == 0);
    }
}

/* Return and Space pick too, and a gamepad's Start. */
static void test_the_other_keys_that_pick(void)
{
    static const struct {
        bool pad;
        press pick;
    } Picks[] = {{false, {.key = SDL_SCANCODE_RETURN}},
                 {false, {.key = SDL_SCANCODE_SPACE}},
                 {true, {.button = SDL_GAMEPAD_BUTTON_START}}};
    for (int i = 0; i < (int)SDL_arraysize(Picks); i++) {
        push_page(Picks[i].pad, MAIN);
        push(Picks[i].pad, Up);
        push(Picks[i].pad, Picks[i].pick);
        assert(leaves() == SHELL_QUIT);
    }
}

/* What the window shows, as text: 32 columns and 28 lines, with each character's colour. One
   that isn't in the made-up font is a ~. */
static struct {
    char text[28][33];
    uint32_t colour[28][32];
} Seen;

static void look(void)
{
    SDL_Surface *s = SDL_RenderReadPixels(SDL_GetRenderer(SDL_GetWindows(NULL)[0]), NULL);
    assert(s);
    int scale = s->w / 256;
    assert(scale && s->w == 256 * scale && s->h == 224 * scale);
    memset(&Seen, 0, sizeof Seen);
    for (int n = 0; n < 28 * 32; n++) {
        int line = n / 32, col = n % 32, code = 0;
        uint32_t *colour = &Seen.colour[line][col];
        for (int y = 0; y < 8; y++) {
            int bits = 0;
            for (int x = 0; x < 8; x++) {
                Uint8 r, g, b;
                assert(SDL_ReadSurfacePixel(s, (8 * col + x) * scale, (8 * line + y) * scale, &r,
                                            &g, &b, NULL));
                bits = bits << 1 | (r || g || b);
                if (r || g || b)
                    *colour = (uint32_t)r << 16 | (uint32_t)g << 8 | b;
            }
            code = y && bits != code ? '~' : bits;
        }
        Seen.text[line][col] = (char)(code ? code : ' ');
    }
    SDL_DestroySurface(s);
}

/* Opens the menu, looks at it after these presses, and closes it with so many Backs. */
static void look_after(bool pad, const press *presses, int n, int backs)
{
    SDL_Event drawn = {.type = SDL_EVENT_POLL_SENTINEL}; /* the menu draws what's before it */
    push(pad, Open);
    for (int i = 0; i < n; i++)
        push(pad, presses[i]);
    assert(SDL_PushEvent(&drawn));
    while (backs--)
        push(pad, Back);
    assert(leaves() == 0);
    look();
}

#define LOOK_AFTER_ON(pad, backs, ...)                                                             \
    look_after(pad, (const press[]){__VA_ARGS__},                                                  \
               (int)SDL_arraysize(((const press[]){__VA_ARGS__})), backs)
#define LOOK_AFTER(backs, ...) LOOK_AFTER_ON(false, backs, __VA_ARGS__)

/* The colour of the line that says this and no more, or 0 if there's none in one colour. */
static uint32_t colour_of(const char *want)
{
    for (int line = 0; line < 28; line++) {
        const char *text = Seen.text[line];
        int from = (int)strspn(text, " "), n = (int)strlen(want);
        if (strncmp(text + from, want, (size_t)n) != 0 ||
            text[from + n + (int)strspn(text + from + n, " ")])
            continue;
        uint32_t colour = Seen.colour[line][from];
        for (int i = 0; i < n; i++)
            if (want[i] != ' ' && Seen.colour[line][from + i] != colour)
                return 0;
        return colour;
    }
    SDL_Log("the menu doesn't say %s", want);
    return 0;
}

/* Whether the picture says this, wherever its lines break. */
static bool says(const char *want)
{
    char all[28 * 33] = "";
    for (int line = 0; line < 28; line++) {
        char part[33], *rest;
        SDL_strlcpy(part, Seen.text[line], sizeof part);
        for (char *w = SDL_strtok_r(part, " ", &rest); w; w = SDL_strtok_r(NULL, " ", &rest)) {
            SDL_strlcat(all, w, sizeof all);
            SDL_strlcat(all, " ", sizeof all);
        }
    }
    return SDL_strcasestr(all, want);
}

/* What a line says, up to its last character. */
static void expect_line(int line, const char *want)
{
    char *seen = Seen.text[line];
    for (int end = 32; end && seen[end - 1] == ' ';)
        seen[--end] = 0;
    if (strcmp(seen, want) != 0)
        SDL_Log("line %d is \"%s\", not \"%s\"", line, seen, want);
    assert(strcmp(seen, want) == 0);
}

/* The whole picture: these lines, every other one from the first, and nothing else. */
static void expect_page(int first, int n, const char *const *lines)
{
    for (int line = 0; line < 28; line++) {
        int i = line - first;
        expect_line(line, i >= 0 && i < 2 * n && i % 2 == 0 ? lines[i / 2] : "");
    }
}

#define EXPECT_PAGE(first, ...)                                                                    \
    expect_page(first, (int)SDL_arraysize(((const char *const[]){__VA_ARGS__})),                   \
                (const char *const[]){__VA_ARGS__})

/* As on the Amiga port's launch screen: lines 16 px apart, around y = 112. Each page's start at one
   column. */
static void test_the_pages_are_laid_out(void)
{
    LOOK_AFTER(MAIN, Up);
    EXPECT_PAGE(11, "             RESUME", "             OPTIONS", "             RESET",
                "             QUIT");
    LOOK_AFTER(OPTIONS, Down, Pick);
    EXPECT_PAGE(12, "        FULLSCREEN <OFF>", "        VOLUME     <100>", "        CONTROLS");
    LOOK_AFTER(CONTROLS_PAGE, Down, Pick, Down, Down, Pick);
    EXPECT_PAGE(7, "PLAYER <1>", "UP    -            DPUP", "DOWN  -            DPDOWN",
                "LEFT  -            DPLEFT", "RIGHT -            DPRIGHT", "BTN 1 -            A",
                "BTN 2 -            B", "DEFAULTS");
    LOOK_AFTER(CONTROLS_PAGE, Down, Pick, Down, Down, Pick, Pick);
    EXPECT_PAGE(7, "PLAYER <2>", "UP    UP           DPUP", "DOWN  DOWN         DPDOWN",
                "LEFT  LEFT         DPLEFT", "RIGHT RIGHT        DPRIGHT", "BTN 1 Z            A",
                "BTN 2 X            B", "DEFAULTS");
    /* a Back leaves the control as it was */
    LOOK_AFTER(CONTROLS_PAGE + 1, Down, Pick, Down, Down, Pick, Down, Pick);
    EXPECT_PAGE(7, "PLAYER <1>", "UP    PRESS A KEY OR BUTTON", "DOWN  -            DPDOWN",
                "LEFT  -            DPLEFT", "RIGHT -            DPRIGHT", "BTN 1 -            A",
                "BTN 2 -            B", "DEFAULTS", "ESC OR GUIDE LEAVES IT AS IT WAS");
}

/* In the start screen's font: green where the menu is, pink where it can go, and the third
   colour where it can't. */
static void test_the_menu_is_in_the_games_font(void)
{
    LOOK_AFTER(MAIN, Down);
    assert(colour_of("OPTIONS") == GREEN);
    assert(colour_of("RESUME") == PINK);
    assert(colour_of("RESET") == PINK);
    assert(colour_of("QUIT") == PINK);

    LOOK_AFTER(CONTROLS_PAGE, Down, Pick, Down, Down, Pick, Down, Down);
    assert(colour_of("DOWN  -            DPDOWN") == GREEN);
    assert(colour_of("UP    -            DPUP") == PINK);
    assert(colour_of("PLAYER <1>") == PINK);
    assert(colour_of("DEFAULTS") == PINK);

    LOOK_AFTER(CONTROLS_PAGE + 1, Down, Pick, Down, Down, Pick, Down, Pick);
    assert(colour_of("UP    PRESS A KEY OR BUTTON") == GREEN);
    assert(colour_of("ESC OR GUIDE LEAVES IT AS IT WAS") == BLUE);
}

static void test_back_goes_to_the_line_you_left(void)
{
    LOOK_AFTER(OPTIONS, Down, Pick, Down, Down, Pick, Down, Back);
    assert(colour_of("CONTROLS") == GREEN);
    LOOK_AFTER(MAIN, Down, Pick, Down, Down, Pick, Down, Back, Back);
    assert(colour_of("OPTIONS") == GREEN);
}

/* Left, right and picking change them, from either device, and the brackets stay where they are. */
static void test_values_are_in_brackets(void)
{
    for (int pad = 0; pad < 2; pad++) {
        LOOK_AFTER_ON(pad, OPTIONS, Down, Pick);
        assert(colour_of("FULLSCREEN <OFF>") == GREEN);
        assert(colour_of("VOLUME     <100>") == PINK);
        LOOK_AFTER_ON(pad, OPTIONS, Down, Pick, Pick);
        assert(colour_of("FULLSCREEN <ON >") == GREEN);
        LOOK_AFTER_ON(pad, OPTIONS, Down, Pick, Left);
        assert(colour_of("FULLSCREEN <OFF>") == GREEN);
        LOOK_AFTER_ON(pad, OPTIONS, Down, Pick, Right);
        assert(colour_of("FULLSCREEN <ON >") == GREEN);
        LOOK_AFTER_ON(pad, OPTIONS, Down, Pick, Pick, Down, Left, Left);
        assert(colour_of("FULLSCREEN <OFF>") == PINK);
        assert(colour_of("VOLUME     < 80>") == GREEN);
        LOOK_AFTER_ON(pad, OPTIONS, Down, Pick, Down, Pick);
        assert(colour_of("VOLUME     < 90>") == GREEN);
        LOOK_AFTER_ON(pad, OPTIONS, Down, Pick, Down, Pick, Pick); /* it stops there */
        assert(colour_of("VOLUME     <100>") == GREEN);
        LOOK_AFTER_ON(pad, OPTIONS, Down, Pick, Down, Left, Left, Left, Left, Left, Left, Left,
                      Left, Left, Left, Left);
        assert(colour_of("VOLUME     <  0>") == GREEN);
        LOOK_AFTER_ON(pad, OPTIONS, Down, Pick, Down, Right, Right, Right, Right, Right, Right,
                      Right, Right, Right, Right, Right);
        assert(colour_of("VOLUME     <100>") == GREEN);

        LOOK_AFTER_ON(pad, CONTROLS_PAGE, Down, Pick, Down, Down, Pick, Pick);
        assert(colour_of("PLAYER <2>") == GREEN);
        const press Ways[] = {Left, Right};
        for (int i = 0; i < 2; i++) {
            LOOK_AFTER_ON(pad, CONTROLS_PAGE, Down, Pick, Down, Down, Pick, Ways[i]);
            assert(colour_of("PLAYER <2>") == GREEN);
            /* on the lines with no value they do nothing */
            LOOK_AFTER_ON(pad, MAIN, Down, Ways[i]);
            assert(colour_of("OPTIONS") == GREEN);
            LOOK_AFTER_ON(pad, OPTIONS, Down, Pick, Down, Down, Ways[i]);
            assert(colour_of("CONTROLS") == GREEN);
            LOOK_AFTER_ON(pad, CONTROLS_PAGE, Down, Pick, Down, Down, Pick, Down, Ways[i]);
            assert(colour_of("PLAYER <1>") == PINK);
            assert(colour_of("UP    -            DPUP") == GREEN);
        }
    }
}

/* The DIP switches, as MAME has them for rodlanda: free play, and SW2's bit 4 off for episode 2. */
#define EPISODE_1 0xB8FF
#define EPISODE_2 0xB8EF
static uint16_t Dsw; /* what the launch screen gave the last game */

/* Which way the launch screen ends: 0 if the game's to boot. Leaves its last picture in Seen. */
static int launches(void)
{
    switch (setjmp(ShellExit)) {
    case 0:
        Dsw = shell_launch();
        look();
        return 0;
    case SHELL_QUIT:
        look();
        shell_line240(); /* past SDL_PollEvent's end mark, as in leaves() */
        return SHELL_QUIT;
    }
    return SHELL_RESET;
}

/* Play, Netplay, Options, Quit, and Back quits. Netplay and Options have their own tests below. */
static void test_the_launch_screens_list_works_from_either_device(void)
{
    for (int pad = 0; pad < 2; pad++) {
        push_pick(pad, 0);
        assert(launches() == 0);
        push_pick(pad, 3);
        assert(launches() == SHELL_QUIT);
        push(pad, Back);
        assert(launches() == SHELL_QUIT);
        push(pad, Up); /* round the top to Quit */
        push_pick(pad, 0);
        assert(launches() == SHELL_QUIT);
        push_pick(pad, 4); /* round the bottom to Play */
        assert(launches() == 0);
    }
    assert(SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_QUIT}));
    assert(launches() == SHELL_QUIT);
}

/* Looks at the launch screen after the presses that are waiting, and closes the window. */
static void look_at_launch(void)
{
    assert(SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_POLL_SENTINEL}));
    assert(SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_QUIT}));
    assert(launches() == SHELL_QUIT);
}

static void expect_launch_list(void)
{
    EXPECT_PAGE(11, "             PLAY", "             NETPLAY", "             OPTIONS",
                "             QUIT");
}

/* From the launch screen's list to a line of the Netplay page: 0 hosts, 1 joins. */
static void push_netplay(bool pad, int line)
{
    push_pick(pad, 1);
    push_pick(pad, line);
}

/* Like the menu, but with nothing behind it, whatever the game showed last. */
static void test_the_launch_screen_is_on_black(void)
{
    for (uint32_t i = 0; i < 0x100; i++) /* layer 1's: the picture is white */
        wr16(PALETTE_RAM + 2 * i, 0xFFFF);
    shell_line240();
    shell_line240(); /* the first may have been dropped */
    look();
    assert(Seen.colour[0][0] == WHITE);

    look_at_launch();
    expect_launch_list();
    assert(colour_of("PLAY") == GREEN);
    assert(colour_of("OPTIONS") == PINK);
    assert(colour_of("QUIT") == PINK);
    push_pick(false, 2);
    look_at_launch();
    EXPECT_PAGE(11, "        EPISODE    <  1>", "        FULLSCREEN <OFF>",
                "        VOLUME     <100>", "        CONTROLS");

    push(false, Open); /* the menu is still over the game */
    push_close(false, MAIN);
    assert(leaves() == 0);
    look();
    assert(Seen.colour[0][0] && Seen.colour[0][0] != WHITE);

    for (uint32_t i = 0; i < 0x100; i++)
        wr16(PALETTE_RAM + 2 * i, 0);
    shell_line240();
    shell_line240();
}

static bool same(const config *a, const config *b)
{
    return (a->rom && b->rom ? strcmp(a->rom, b->rom) == 0 : a->rom == b->rom) &&
           a->fullscreen == b->fullscreen && a->volume == b->volume &&
           a->audio_frames == b->audio_frames && a->episode == b->episode &&
           memcmp(a->key, b->key, sizeof a->key) == 0 &&
           memcmp(a->button, b->button, sizeof a->button) == 0;
}

/* The Controls page's rows below the player's. */
enum { ROW_UP = 1, ROW_DOWN, ROW_LEFT, ROW_RIGHT, ROW_BUTTON1, ROW_BUTTON2, ROW_DEFAULTS };

/* Picks a player's row on the Controls page, presses what, and closes the menu. */
static void set_control(bool pad, int player, int row, press what)
{
    push_page(pad, CONTROLS_PAGE);
    if (player == 2)
        push(pad, Right);
    push_pick(pad, row);
    push(pad, what);
    push_close(pad, CONTROLS_PAGE);
    assert(leaves() == 0);
}

static void defaults(bool pad)
{
    push_page(pad, CONTROLS_PAGE);
    push_pick(pad, ROW_DEFAULTS);
    push_close(pad, CONTROLS_PAGE);
    assert(leaves() == 0);
}

/* The key that picks Resume isn't also a press in the game. */
static void test_a_button_held_from_the_menu_waits_for_its_release(void)
{
    static const SDL_Scancode Picks[] = {SDL_SCANCODE_Z, SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE};
    for (int i = 0; i < (int)SDL_arraysize(Picks); i++) {
        set_control(false, 2, ROW_BUTTON1, (press){.key = Picks[i]});
        push_page(false, MAIN);
        push(false, (press){.key = Picks[i]});
        key(Picks[i], true);
        key(SDL_SCANCODE_RIGHT, true);
        expect(0xFFFF, 0xFF, 0xFE); /* directions carry on */
        expect(0xFFFF, 0xFF, 0xFE);
        key(Picks[i], false);
        expect(0xFFFF, 0xFF, 0xFE);
        key(Picks[i], true);
        expect(0xFFFD, 0xFF, 0xEE);
        key(Picks[i], false);
        key(SDL_SCANCODE_RIGHT, false);
        expect(0xFFFF, 0xFF, 0xFF);
    }
    defaults(false);

    SDL_Joystick *a = plug_in();
    expect(0xFFFF, 0xFF, 0xFF);
    push_page(true, MAIN);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, true);
    expect(0xFFFF, 0xFF, 0xFF);
    expect(0xFFFF, 0xFF, 0xFF);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, false);
    expect(0xFFFF, 0xFF, 0xFF);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, true);
    expect(0xFFFE, 0xEF, 0xFF);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, false);
    expect(0xFFFF, 0xFF, 0xFF);

    push_page(true, MAIN); /* the same if it picks Reset */
    push(true, Down);
    push(true, Down);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, true);
    assert(leaves() == SHELL_RESET);
    expect(0xFFFF, 0xFF, 0xFF);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, false);
    unplug(a);
    expect(0xFFFF, 0xFF, 0xFF);
}

static void expect_key(SDL_Scancode k, unsigned system, unsigned p1, unsigned p2)
{
    key(k, true);
    expect(system, p1, p2);
    key(k, false);
    expect(0xFFFF, 0xFF, 0xFF);
}

static config saved(void)
{
    config c;
    config_load("test_shell.txt", &c);
    return c;
}

static void test_remapping_keys(void)
{
    set_control(false, 2, ROW_BUTTON1, (press){.key = SDL_SCANCODE_K});
    expect_key(SDL_SCANCODE_K, 0xFFFD, 0xFF, 0xEF);
    expect_key(SDL_SCANCODE_Z, 0xFFFF, 0xFF, 0xFF);
    assert(saved().key[1][BUTTON1] == SDL_SCANCODE_K);

    set_control(false, 2, ROW_BUTTON2, (press){.key = SDL_SCANCODE_K}); /* they swap */
    expect_key(SDL_SCANCODE_K, 0xFFFF, 0xFF, 0xDF);
    expect_key(SDL_SCANCODE_X, 0xFFFD, 0xFF, 0xEF);

    set_control(false, 1, ROW_UP, (press){.key = SDL_SCANCODE_K}); /* across players */
    expect_key(SDL_SCANCODE_K, 0xFFFF, 0xF7, 0xFF);
    assert(saved().key[1][BUTTON2] == SDL_SCANCODE_UNKNOWN);

    set_control(false, 2, ROW_BUTTON1, (press){.key = SDL_SCANCODE_2}); /* it's free */
    expect_key(SDL_SCANCODE_2, 0xFFFD, 0xFF, 0xEF);

    set_control(false, 2, ROW_UP, (press){.key = SDL_SCANCODE_ESCAPE}); /* leaves it */
    expect_key(SDL_SCANCODE_UP, 0xFFFF, 0xFF, 0xF7);

    defaults(false);
    expect_key(SDL_SCANCODE_Z, 0xFFFD, 0xFF, 0xEF);
    expect_key(SDL_SCANCODE_K, 0xFFFF, 0xFF, 0xFF);
    config c = saved();
    assert(same(&c, &ConfigDefaults));
}

static void expect_button(SDL_Joystick *pad, SDL_GamepadButton b, unsigned system, unsigned p1)
{
    button(pad, b, true);
    expect(system, p1, 0xFF);
    button(pad, b, false);
    expect(0xFFFF, 0xFF, 0xFF);
}

static void test_remapping_buttons(void)
{
    SDL_Joystick *a = plug_in();
    expect(0xFFFF, 0xFF, 0xFF);
    set_control(true, 1, ROW_BUTTON1, (press){.button = SDL_GAMEPAD_BUTTON_WEST});
    expect_button(a, SDL_GAMEPAD_BUTTON_WEST, 0xFFFE, 0xEF);
    expect_button(a, SDL_GAMEPAD_BUTTON_SOUTH, 0xFFFF, 0xFF);
    assert(saved().button[0][BUTTON1] == SDL_GAMEPAD_BUTTON_WEST);
    assert(saved().button[1][BUTTON1] == SDL_GAMEPAD_BUTTON_SOUTH);

    set_control(true, 1, ROW_BUTTON2, (press){.button = SDL_GAMEPAD_BUTTON_START}); /* free */
    expect_button(a, SDL_GAMEPAD_BUTTON_START, 0xFFFF, 0xDF);

    set_control(true, 1, ROW_UP, (press){.button = SDL_GAMEPAD_BUTTON_NORTH});
    expect_button(a, SDL_GAMEPAD_BUTTON_NORTH, 0xFFFF, 0xF7);
    expect_button(a, SDL_GAMEPAD_BUTTON_DPAD_UP, 0xFFFF, 0xF7); /* always moves */

    set_control(true, 1, ROW_BUTTON1, (press){.button = SDL_GAMEPAD_BUTTON_GUIDE}); /* leaves it */
    expect_button(a, SDL_GAMEPAD_BUTTON_WEST, 0xFFFE, 0xEF);

    /* the D-pad can't be a button: it waits for the next press */
    push_page(true, CONTROLS_PAGE);
    push_pick(true, ROW_BUTTON2);
    push(true, Down);
    push(true, (press){.button = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER});
    push_close(true, CONTROLS_PAGE);
    assert(leaves() == 0);
    expect_button(a, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0xFFFF, 0xDF);
    expect_button(a, SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0xFFFF, 0xFB);
    unplug(a);
    defaults(true);
    config c = saved();
    assert(same(&c, &ConfigDefaults));
}

/* Each of both players' controls, from the keyboard alone and from a gamepad alone. */
static void test_every_control_can_be_set(void)
{
    static const int Control[] = {[ROW_UP] = UP,           [ROW_DOWN] = DOWN,
                                  [ROW_LEFT] = LEFT,       [ROW_RIGHT] = RIGHT,
                                  [ROW_BUTTON1] = BUTTON1, [ROW_BUTTON2] = BUTTON2};
    static const press What = {SDL_SCANCODE_K, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER};
    for (int pad = 0; pad < 2; pad++) {
        for (int player = 1; player <= 2; player++)
            for (int row = ROW_UP; row <= ROW_BUTTON2; row++) {
                set_control(pad, player, row, What);
                config c = saved();
                assert(pad ? c.button[player - 1][Control[row]] == What.button
                           : c.key[player - 1][Control[row]] == What.key);
            }
        defaults(pad); /* both players' */
        config c = saved();
        assert(same(&c, &ConfigDefaults));
    }
}

/* A key's label is whole, whatever is on the key: SDL's font has what the game's lacks. */
static void test_a_label_the_font_lacks_characters_for(void)
{
    static const struct {
        SDL_Scancode key;
        const char *text, *lacks; /* on the line, and a * under each character from SDL's font */
    } Keys[] = {
        {SDL_SCANCODE_KP_MULTIPLY, "UP    KEYPAD ~     DPUP", "             *"},
        {SDL_SCANCODE_APOSTROPHE, "UP    ~            DPUP", "      *"},
        {SDL_SCANCODE_F5, "UP    ~1~          DPUP", "      * *"}, /* two bytes each */
        {SDL_SCANCODE_SLASH, "UP    /            DPUP", ""},
    };
    const char *f5 = SDL_GetScancodeName(SDL_SCANCODE_F5);
    assert(SDL_SetScancodeName(SDL_SCANCODE_F5, "\xC3\x96"
                                                "1"
                                                "\xC3\x84"));
    for (int i = 0; i < (int)SDL_arraysize(Keys); i++) {
        LOOK_AFTER(CONTROLS_PAGE, Down, Pick, Down, Down, Pick, Down, Pick,
                   (press){.key = Keys[i].key}, Down);
        int line = 0;
        while (strncmp(Seen.text[line], Keys[i].text, strlen(Keys[i].text)) != 0)
            assert(++line < 28);
        for (int col = 0; Keys[i].text[col]; col++) {
            bool lacks = col < (int)strlen(Keys[i].lacks) && Keys[i].lacks[col] == '*';
            assert(Keys[i].text[col] == ' ' || Seen.colour[line][col] == (lacks ? WHITE : PINK));
        }
    }
    assert(SDL_SetScancodeName(SDL_SCANCODE_F5, f5));
    defaults(false);
}

/* The longest ones fill the line to the last column, a space between them. */
static void test_the_longest_labels_fit(void)
{
    set_control(false, 1, ROW_BUTTON1, (press){.key = SDL_SCANCODE_KP_ENTER});
    set_control(true, 1, ROW_BUTTON1, (press){.button = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER});
    LOOK_AFTER(CONTROLS_PAGE, Down, Pick, Down, Down, Pick);
    assert(colour_of("BTN 1 KEYPAD ENTER RIGHTSHOULDER") == PINK);
    defaults(false);
}

static void test_fullscreen_is_saved(void)
{
    for (int pad = 0; pad < 2; pad++) {
        push_page(pad, OPTIONS);
        push_pick(pad, 0);
        push_close(pad, OPTIONS);
        assert(leaves() == 0);
        shell_line240();                    /* the window says so an event later */
        assert(saved().fullscreen == !pad); /* on, then off */
    }
    SDL_Event f11 = {
        .key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_F11, .down = true}};
    assert(leaves_by(f11) == 0);
    shell_line240();
    assert(saved().fullscreen);
}

static void test_back_goes_to_the_launch_screens_list(void)
{
    for (int pad = 0; pad < 2; pad++) {
        push_pick(pad, 2);
        push_pick(pad, 3);
        push(pad, Back);
        look_at_launch();
        assert(colour_of("CONTROLS") == GREEN);
        push_pick(pad, 2);
        push_pick(pad, 3);
        push(pad, Back);
        push(pad, Back);
        look_at_launch();
        expect_launch_list();
        assert(colour_of("OPTIONS") == GREEN);
    }
}

/* One of the two forms, and what's under it, if anything: a hint or a reason, each on one line. */
static void expect_form(const char *first, const char *second, const char *third, const char *below)
{
    for (int line = 0; line < 28; line++)
        expect_line(line, line == 12   ? first
                          : line == 14 ? second
                          : line == 16 ? third
                          : line == 19 ? below
                                       : "");
}

/* Hosting opens on Start, joining on the address. The cursor is from SDL's font. */
static void test_the_netplay_forms_are_laid_out(void)
{
    for (int pad = 0; pad < 2; pad++) {
        push_netplay(pad, 0);
        look_at_launch();
        expect_form("          PORT  7777", "          DELAY <AUTO>", "          START", "");
        assert(colour_of("START") == GREEN);
        assert(colour_of("PORT  7777") == PINK && colour_of("DELAY <AUTO>") == PINK);
        push_netplay(pad, 1);
        look_at_launch();
        expect_form("    HOST ~", "    PORT 7777", "    START", " NAME OR IP ADDRESS OF THE HOST");
        assert(Seen.colour[12][4] == GREEN);
        assert(colour_of("PORT 7777") == PINK && colour_of("START") == PINK);
        assert(colour_of("NAME OR IP ADDRESS OF THE HOST") == BLUE);
    }
}

/* What the picked field holds, and the delay in milliseconds: a frame is 17.8. */
static void test_hints_stand_under_the_forms(void)
{
    push_netplay(false, 0);
    push(false, Down);
    look_at_launch();
    expect_form("          PORT  7777~", "          DELAY <AUTO>", "          START",
                "      THE PORT TO WAIT ON");
    push_netplay(false, 1);
    push(false, Down);
    look_at_launch();
    expect_form("    HOST", "    PORT 7777~", "    START", "        PORT OF THE HOST");
    for (int pad = 0; pad < 2; pad++) {
        push_netplay(pad, 0);
        push(pad, Up);
        look_at_launch();
        assert(colour_of("DELAY <AUTO>") == GREEN);
        assert(colour_of("AUTO DELAY: PICKED FROM THE PING") == BLUE);
        push_netplay(pad, 0);
        push(pad, Up);
        push(pad, Left); /* round to the longest */
        look_at_launch();
        assert(colour_of("DELAY <  30>") == GREEN);
        assert(colour_of("INPUT DELAY: 533 MS") == BLUE);
        push_netplay(pad, 0);
        push(pad, Up);
        push(pad, Pick); /* round to AUTO */
        push(pad, Right);
        push(pad, Pick);
        look_at_launch();
        assert(colour_of("DELAY <   2>") == GREEN);
        assert(colour_of("INPUT DELAY: 35 MS") == BLUE);
        push_netplay(pad, 0);
        push(pad, Up);
        push(pad, Left);
        push(pad, Left);
        look_at_launch();
        assert(colour_of("DELAY <AUTO>") == GREEN);
    }
}

/* These pages branch, and each goes back to the line it came from. */
static void test_back_finds_its_way_from_the_netplay_pages(void)
{
    for (int pad = 0; pad < 2; pad++)
        for (int line = 0; line < 2; line++) {
            push_netplay(pad, line);
            push(pad, Back);
            look_at_launch();
            EXPECT_PAGE(13, "          HOST A GAME", "          JOIN A GAME");
            assert(colour_of("HOST A GAME") == (line ? PINK : GREEN));
            assert(colour_of("JOIN A GAME") == (line ? GREEN : PINK));
            push_netplay(pad, line);
            push(pad, Back);
            push(pad, Back);
            look_at_launch();
            expect_launch_list();
            assert(colour_of("NETPLAY") == GREEN);
        }
}

/* As a keyboard sends it: each key, and the text it makes. */
static void type(const char *s)
{
    static char text[128][2];
    for (; *s; s++) {
        SDL_Keycode k = (SDL_Keycode)*s;
        text[k][0] = *s;
        push(false, (press){.key = SDL_GetScancodeFromKey(k, NULL)});
        assert(
            SDL_PushEvent(&(SDL_Event){.text = {.type = SDL_EVENT_TEXT_INPUT, .text = text[k]}}));
    }
}

/* Held down, for a field that may be as long as they get. */
static void erase_all(void)
{
    SDL_Event e = {
        .key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_BACKSPACE, .down = true}};
    for (int i = 0; i < NET_ADDRESS_LEN; i++, e.key.repeat = true)
        assert(SDL_PushEvent(&e));
}

/* One at a time: it's the clipboard as it is when the event is handled. */
static void paste(const char *s, SDL_Keymod mod)
{
    assert(SDL_SetClipboardText(s));
    assert(SDL_PushEvent(&(SDL_Event){.key = {.type = SDL_EVENT_KEY_DOWN,
                                              .scancode = SDL_SCANCODE_V,
                                              .key = SDLK_V,
                                              .mod = mod,
                                              .down = true}}));
}

/* From the launch screen to the address field, with this address and port in the form. */
static void push_join(const char *host, const char *port)
{
    push_netplay(false, 1);
    push(false, Down);
    erase_all();
    type(port);
    push(false, Up);
    erase_all();
    type(host);
}

/* Z and Space pick elsewhere. In a field one is a letter and the other nothing: no field holds it.
 */
static void test_a_field_takes_what_it_can_hold(void)
{
    push_join("zZ-9 .:%_/[]\"", "78a:z -00123");
    look_at_launch();
    expect_form("    HOST ZZ-9.:~~", "    PORT 78001", "    START",
                " NAME OR IP ADDRESS OF THE HOST");
    push_netplay(false, 1);
    push(false, (press){.key = SDL_SCANCODE_BACKSPACE});
    push(false, (press){.key = SDL_SCANCODE_BACKSPACE});
    push(false, Down);
    push(false, (press){.key = SDL_SCANCODE_BACKSPACE});
    push(false, Down);
    type("123"); /* there's no field here */
    push(false, (press){.key = SDL_SCANCODE_BACKSPACE});
    look_at_launch();
    expect_form("    HOST ZZ-9.", "    PORT 7800", "    START", "");
    assert(colour_of("START") == GREEN);
    push_join("", "7777");
    look_at_launch();
    expect_form("    HOST ~", "    PORT 7777", "    START", " NAME OR IP ADDRESS OF THE HOST");
}

/* Into the address, a port with it goes to its own field. What was there goes. */
static void test_a_field_takes_a_paste(void)
{
    static const struct {
        const char *text, *host, *port;
    } Pastes[] = {
        {"127.0.0.1:7800", "    HOST 127.0.0.1", "    PORT 7800"},
        {"[::1]:7801", "    HOST ::1", "    PORT 7801"},
        {"[2001:db8::20]", "    HOST 2001:DB8::20", "    PORT 7777"},
        {"2001:db8::20", "    HOST 2001:DB8::20", "    PORT 7777"},
        {" \trodland.example\r\nhosts\n", "    HOST RODLAND.EXAMPLE", "    PORT 7777"},
        {" \n", "    HOST OLD", "    PORT 7777"},
    };
    /* not half taken, as that could be another address or port that's as good */
    static const struct {
        const char *text, *why;
    } Bad[] = {
        {"[::1]7800", " NOT A HOST NAME OR IP ADDRESS"},
        {"rod_land", " NOT A HOST NAME OR IP ADDRESS"},
        {"fe80::1%en_0", "      NOT AN IPV6 ADDRESS"},
        {"host:65536", " THE PORT HAS TO BE 1 TO 65535"},
        {"host:100000", " THE PORT HAS TO BE 1 TO 65535"},
        {"127.0.0.1:-1", " THE PORT HAS TO BE 1 TO 65535"},
        {"http://192.168.1.20", " THE PORT HAS TO BE 1 TO 65535"},
    };
    static const SDL_Keymod Mods[] = {SDL_KMOD_LCTRL, SDL_KMOD_RGUI};
    for (int i = 0; i < (int)SDL_arraysize(Pastes); i++)
        for (int m = 0; m < 2; m++) {
            push_join("old", "7777");
            paste(Pastes[i].text, Mods[m]);
            push(false, Up); /* to Start */
            look_at_launch();
            expect_form(Pastes[i].host, Pastes[i].port, "    START", "");
        }
    for (int i = 0; i < (int)SDL_arraysize(Bad); i++) {
        push_join("old", "7777");
        paste(Bad[i].text, SDL_KMOD_LCTRL);
        look_at_launch();
        expect_form("    HOST OLD~", "    PORT 7777", "    START", Bad[i].why);
    }
    push_join("old", "7777");
    push(false, Down);
    paste("100000", SDL_KMOD_LCTRL);
    look_at_launch();
    expect_form("    HOST OLD", "    PORT 7777~", "    START", " THE PORT HAS TO BE 1 TO 65535");
    push_join("old", "7777");
    push(false, Down);
    paste("7802", SDL_KMOD_LCTRL);
    look_at_launch();
    expect_form("    HOST OLD", "    PORT 7802~", "    START", "        PORT OF THE HOST");
    push_netplay(false, 1);
    push(false, Up);
    paste("7803", SDL_KMOD_LCTRL); /* there's no field here */
    look_at_launch();
    expect_form("    HOST OLD", "    PORT 7802", "    START", "");
    push_join("", "7777");
    look_at_launch();
}

/* It's in capitals like all text, and its last 18 characters are the ones in the picture. */
static void test_a_long_address_shows_its_end(void)
{
    char address[300];
    memset(address, 'x', sizeof address);
    SDL_strlcpy(address + 240, "0123456789abcdefghi", 60);
    push_join(address, "65535"); /* too long by 12 */
    look_at_launch();
    expect_form("    HOST XXXXXXXXXXX0123456~", "    PORT 65535", "    START",
                " NAME OR IP ADDRESS OF THE HOST");
    push_join("", "7777");
    look_at_launch();
}

/* SDL sends text only while it's asked for, which is while a field is picked. But the Z that picked
   the page may still be down, and its repeats aren't meant for the field. */
static void test_text_is_only_for_the_fields(void)
{
    SDL_Window *window = SDL_GetWindows(NULL)[0];
    push_netplay(false, 0);
    look_at_launch();
    assert(!SDL_TextInputActive(window));
    key(SDL_SCANCODE_Z, true);
    push_netplay(false, 1);
    look_at_launch();
    assert(!SDL_TextInputActive(window));
    key(SDL_SCANCODE_Z, false);
    push_netplay(false, 1);
    look_at_launch();
    assert(SDL_TextInputActive(window));
    push_netplay(false, 1);
    push(false, Back);
    look_at_launch();
    assert(!SDL_TextInputActive(window));
}

/* There's no game to reset or to pause. */
static void test_f3_and_losing_focus_do_nothing_on_the_launch_screen(void)
{
    const SDL_Event nothing[] = {
        {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_F3, .down = true}},
        {.type = SDL_EVENT_WINDOW_FOCUS_LOST},
    };
    for (int i = 0; i < (int)SDL_arraysize(nothing); i++) {
        SDL_Event e = nothing[i];
        push(false, Down);
        assert(SDL_PushEvent(&e));
        look_at_launch();
        expect_launch_list();
        assert(colour_of("NETPLAY") == GREEN);
    }
}

static void test_fullscreen_keys_work_on_the_launch_screen(void)
{
    SDL_Event keys[] = {
        {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_F11, .down = true}},
        {.key = {.type = SDL_EVENT_KEY_DOWN,
                 .scancode = SDL_SCANCODE_RETURN,
                 .mod = SDL_KMOD_LALT,
                 .down = true}},
    };
    for (int i = 0; i < 2; i++) {
        assert(SDL_PushEvent(&keys[i]));
        push_pick(false, 2); /* Alt+Enter hasn't picked Play */
        look_at_launch();
        assert(colour_of(i ? "FULLSCREEN <OFF>" : "FULLSCREEN <ON >") == PINK);
        assert(saved().fullscreen == !i);
    }
}

/* From the launch screen's list, and leaves there. */
static void change_episode(void)
{
    push_pick(false, 2);
    push(false, Pick);
    look_at_launch();
}

/* Left, right and picking change it, from either device, for the next game and those after it. */
static void test_the_episode_is_an_option_on_the_launch_screen(void)
{
    const press Ways[] = {Left, Right, Pick};
    for (int pad = 0; pad < 2; pad++)
        for (int i = 0; i < 3; i++)
            for (int episode = 2; episode; episode--) {
                push_pick(pad, 2);
                push(pad, Ways[i]);
                look_at_launch();
                assert(colour_of(episode == 2 ? "EPISODE    <  2>" : "EPISODE    <  1>") == GREEN);
                assert(saved().episode == episode);
                for (int again = 0; again < 2; again++) {
                    push_pick(pad, 0);
                    assert(launches() == 0 && Dsw == (episode == 2 ? EPISODE_2 : EPISODE_1));
                }
            }
}

static void test_the_episode_is_still_set_at_the_next_start(void)
{
    change_episode();
    shell_close();
    shell_config("test_shell.txt");
    headless("none");
    assert(shell_open(&Rs));
    push_pick(false, 0);
    assert(launches() == 0 && Dsw == EPISODE_2);
    change_episode();
    assert(colour_of("EPISODE    <  1>") == GREEN);
}

/* Goes from the launch screen's Controls page back to its first list, and picks Play. */
static void push_play(bool pad)
{
    push(pad, Back);
    push(pad, Back);
    push(pad, Up);
    push(pad, Up);
    push_pick(pad, 0);
}

/* Every line of its pages, and what they set holds in the game and at the next launch. */
static void test_settings_from_the_launch_screen_hold(void)
{
    static const press What = {SDL_SCANCODE_K, SDL_GAMEPAD_BUTTON_WEST};
    SDL_Joystick *a = plug_in(), *b = plug_in();
    expect(0xFFFF, 0xFF, 0xFF);
    for (int pad = 0; pad < 2; pad++) {
        push_pick(pad, 2);
        push(pad, Right);  /* episode */
        push_pick(pad, 1); /* fullscreen */
        push(pad, Down);
        push(pad, Left); /* volume */
        push_pick(pad, 1);
        push(pad, Right); /* player 2 */
        push_pick(pad, ROW_BUTTON1);
        push(pad, What);
        push_play(pad);
        assert(launches() == 0);
        shell_line240(); /* past the end mark, as above; then the window says it's fullscreen */
        shell_line240();
        config c = saved();
        assert(c.episode == 2 && c.fullscreen && c.volume == 90);
        assert(pad ? c.button[1][BUTTON1] == What.button : c.key[1][BUTTON1] == What.key);
        pad ? button(b, What.button, true) : key(What.key, true);
        expect(0xFFFD, 0xFF, 0xEF);
        pad ? button(b, What.button, false) : key(What.key, false);
        expect(0xFFFF, 0xFF, 0xFF);

        push_pick(pad, 2); /* and all of it back */
        push(pad, Left);
        push_pick(pad, 1);
        push(pad, Down);
        push(pad, Right);
        push_pick(pad, 1);
        push_pick(pad, ROW_DEFAULTS);
        push_play(pad);
        assert(launches() == 0);
        shell_line240();
        shell_line240();
        c = saved();
        assert(same(&c, &ConfigDefaults));
    }
    unplug(a);
    unplug(b);
    expect(0xFFFF, 0xFF, 0xFF);
}

/* As from the menu: the button that picks Play isn't also a press in the game. */
static void test_a_button_held_from_play_waits_for_its_release(void)
{
    push_pick(false, 0);
    key(SDL_SCANCODE_Z, true);
    key(SDL_SCANCODE_RIGHT, true);
    assert(launches() == 0);
    expect(0xFFFF, 0xFF, 0xFE); /* directions carry on */
    expect(0xFFFF, 0xFF, 0xFE);
    key(SDL_SCANCODE_Z, false);
    expect(0xFFFF, 0xFF, 0xFE);
    key(SDL_SCANCODE_Z, true);
    expect(0xFFFD, 0xFF, 0xEE);
    key(SDL_SCANCODE_Z, false);
    key(SDL_SCANCODE_RIGHT, false);
    expect(0xFFFF, 0xFF, 0xFF);

    SDL_Joystick *a = plug_in();
    expect(0xFFFF, 0xFF, 0xFF);
    push_pick(true, 0);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, true);
    assert(launches() == 0);
    expect(0xFFFF, 0xFF, 0xFF);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, false);
    expect(0xFFFF, 0xFF, 0xFF);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, true);
    expect(0xFFFE, 0xEF, 0xFF);
    unplug(a);
    expect(0xFFFF, 0xFF, 0xFF);
}

/* The other player of a network game, on a thread of its own: it goes through its frames in
   lockstep, up to the last it's let. */
#define PORT 47779
#define ADDRESS "127.0.0.1:47779"
#define PEER_FRAMES 800
static struct {
    SDL_Mutex *lock; /* over the rest */
    SDL_Thread *thread;
    net *net;
    uint8_t holds[PEER_FRAMES]; /* its controls at each of its frames */
    uint32_t frame, last;       /* where it is, and as far as it goes for now */
    Uint64 at, longest;         /* when it got there, and its longest frame, in ms */
    bool closes;                /* it leaves */
    char ended[NET_ERR_LEN];    /* why, if it was the shell's doing */
    SDL_AtomicInt done;         /* it's past all of these */
} Peer;

static int SDLCALL peer_plays(void *unused)
{
    (void)unused;
    for (bool on = true; on; SDL_Delay(1)) {
        uint8_t in[2];
        SDL_LockMutex(Peer.lock);
        net_pump(Peer.net, SDL_GetTicks());
        while (net_connected(Peer.net) && Peer.frame <= Peer.last) {
            net_local(Peer.net, Peer.frame, Peer.holds[Peer.frame]);
            if (!net_inputs(Peer.net, Peer.frame, in))
                break;
            Uint64 now = SDL_GetTicks();
            if (Peer.frame++ > 1)
                Peer.longest = SDL_max(Peer.longest, now - Peer.at);
            Peer.at = now;
        }
        const char *why = net_stopped(Peer.net);
        if (why)
            SDL_strlcpy(Peer.ended, why, sizeof Peer.ended);
        on = !why && !Peer.closes;
        SDL_UnlockMutex(Peer.lock);
    }
    net_close(Peer.net);
    SDL_SetAtomicInt(&Peer.done, 1);
    return 0;
}

static void peer_goes_to(uint32_t frame)
{
    SDL_LockMutex(Peer.lock);
    Peer.last = frame;
    SDL_UnlockMutex(Peer.lock);
}

/* Lets the peer go, and gives why its session ended, or "" if it left itself. */
static const char *peer_ends(bool leaves)
{
    SDL_LockMutex(Peer.lock);
    Peer.closes = leaves;
    SDL_UnlockMutex(Peer.lock);
    while (!SDL_GetAtomicInt(&Peer.done)) /* after shell_close, SDL_WaitThread doesn't wait */
        SDL_Delay(1);
    SDL_WaitThread(Peer.thread, NULL);
    SDL_DestroyMutex(Peer.lock);
    return Peer.ended;
}

/* The peer plays its session on its thread, and the launch screen goes on until the game starts.
   holds: the peer's controls, or NULL for none. */
static int plays(net *n, const uint8_t *holds)
{
    assert(n);
    memset(&Peer, 0, sizeof Peer);
    if (holds)
        memcpy(Peer.holds, holds, sizeof Peer.holds);
    Peer.net = n;
    Peer.frame = 1, Peer.last = PEER_FRAMES - 1;
    assert((Peer.lock = SDL_CreateMutex()));
    assert((Peer.thread = SDL_CreateThread(peer_plays, "peer", NULL)));
    Frame = 0;
    return launches();
}

static int PeerEpisode = 1; /* what it has set, as the netplay host */

/* Opens a network game as the flags do, with the shell on one side and the peer on the other. */
static int connects(bool shell_hosts, const char *build, const uint8_t *holds)
{
    char err[NET_ERR_LEN];
    if (shell_hosts)
        shell_net_host(PORT, 2);
    net *n =
        shell_hosts ? net_join(ADDRESS, build, err) : net_host(PORT, 2, PeerEpisode, build, err);
    if (!shell_hosts)
        shell_net_join(ADDRESS);
    return plays(n, holds);
}

/* The ports after the next frame of a network game. */
static void expect_next(unsigned system, unsigned p1, unsigned p2)
{
    Frame++; /* the host's to count, and there's none here */
    expect(system, p1, p2);
}

static int leaves_next(void)
{
    Frame++;
    return leaves();
}

/* The network game ends within its next frames, on the launch screen, which says why. */
static void expect_end(const char *why)
{
    int how = 0;
    for (int i = 0; !how; i++) {
        assert(i < 100);
        how = leaves_next();
    }
    assert(how == SHELL_LAUNCH);
    look_at_launch();
    assert(colour_of("PLAY") == GREEN);
    assert(colour_of(why) == BLUE);
}

/* The netplay host is player 1 and the joiner player 2, and what either holds is in both ports
   the delay later: 2 frames here. */
static void test_a_network_game_has_both_players_inputs(void)
{
    static const uint8_t Holds[PEER_FRAMES] = {[1] = 0x01, [2] = 0x12};
    for (int hosts = 0; hosts < 2; hosts++) {
        assert(connects(hosts, RODLAND_VERSION, Holds) == 0);
        key(SDL_SCANCODE_Z, true);
        expect_next(0xFFFF, 0xFF, 0xFF);
        key(SDL_SCANCODE_Z, false);
        key(SDL_SCANCODE_UP, true);
        expect_next(0xFFFF, 0xFF, 0xFF);
        key(SDL_SCANCODE_UP, false);
        if (hosts) {
            expect_next(0xFFFE, 0xEF, 0xFE);
            expect_next(0xFFFD, 0xF7, 0xED);
        } else {
            expect_next(0xFFFD, 0xFE, 0xEF);
            expect_next(0xFFFE, 0xED, 0xF7);
        }
        expect_next(0xFFFF, 0xFF, 0xFF);
        peer_ends(true);
        expect_end("THE OTHER PLAYER LEFT");
    }
}

/* Whatever the joiner has set, which stays as it is and which its next local game plays. */
static void test_a_network_game_plays_the_netplay_hosts_episode(void)
{
    static const uint16_t Dsws[] = {0, EPISODE_1, EPISODE_2};
    for (int set = 2; set; set--) { /* back to 1 */
        change_episode();
        PeerEpisode = 3 - set;
        for (int hosts = 0; hosts < 2; hosts++) {
            assert(connects(hosts, RODLAND_VERSION, NULL) == 0);
            assert(Dsw == Dsws[hosts ? set : PeerEpisode]);
            peer_ends(true);
            expect_end("THE OTHER PLAYER LEFT");
            assert(saved().episode == set);
            push_pick(false, 0);
            assert(launches() == 0 && Dsw == Dsws[set]);
        }
    }
    PeerEpisode = 1;
}

/* What this machine's player has 2 frames on. */
static void expect_mine(unsigned p1)
{
    Frame++, shell_line240();
    Frame++, shell_line240();
    expect_next(p1 & 0x10 ? 0xFFFF : 0xFFFE, p1, 0xFF);
}

static void test_every_device_drives_this_machines_player(void)
{
    SDL_Joystick *a = plug_in(), *b = plug_in();
    assert(connects(true, RODLAND_VERSION, NULL) == 0);
    button(a, SDL_GAMEPAD_BUTTON_SOUTH, true);
    expect_mine(0xEF);
    button(b, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
    key(SDL_SCANCODE_UP, true);
    expect_mine(0xE6);
    button(a, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true); /* against b's right */
    expect_mine(0xE7);
    button(a, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true); /* against the keyboard's up */
    expect_mine(0xEF);
    key(SDL_SCANCODE_UP, false);
    unplug(a);
    unplug(b);
    expect_mine(0xFF);
    peer_ends(true);
    expect_end("THE OTHER PLAYER LEFT");
}

static Uint32 SDLCALL peer_goes_on(void *userdata, SDL_TimerID id, Uint32 ms)
{
    (void)userdata, (void)id, (void)ms;
    peer_goes_to(9);
    return 0;
}

static Uint32 SDLCALL quit_later(void *userdata, SDL_TimerID id, Uint32 ms)
{
    (void)userdata, (void)id, (void)ms;
    SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_QUIT});
    return 0;
}

/* The game waits in its line-240 call for the other machine's input, and the window still
   answers. */
static void test_a_late_input_stalls_the_game_and_the_events_still_run(void)
{
    assert(connects(true, RODLAND_VERSION, NULL) == 0);
    peer_goes_to(5); /* where it sends its input for frame 7 */
    while (Frame < 7)
        assert(leaves_next() == 0);
    Uint64 t0 = SDL_GetTicks();
    assert(SDL_AddTimer(200, peer_goes_on, NULL));
    assert(leaves_next() == 0);
    assert(SDL_GetTicks() - t0 >= 190);

    while (Frame < 11)
        assert(leaves_next() == 0);
    t0 = SDL_GetTicks();
    assert(SDL_AddTimer(200, quit_later, NULL));
    Frame++;
    switch (setjmp(ShellExit)) {
    case 0:
        shell_line240();
        assert(!"the game went on");
    case SHELL_QUIT:
        break;
    default:
        assert(!"the game ended some other way");
    }
    assert(SDL_GetTicks() - t0 >= 190);
    peer_ends(true);
    expect_end("THE OTHER PLAYER LEFT");
}

/* As main does when the window is closed. The other machine hears of it at once. */
static void test_closing_the_window_tells_the_other_player(void)
{
    assert(connects(false, RODLAND_VERSION, NULL) == 0);
    assert(leaves_next() == 0);
    shell_close();
    assert(strcmp(peer_ends(false), "the other player left") == 0);
    headless("none");
    assert(shell_open(&Rs));
}

/* The next frames of a network game, which show its picture: any one can be dropped. */
static void go_on(void)
{
    for (int i = 0; i < 5; i++)
        assert(leaves_next() == 0);
}

static void set_picture(uint16_t colour)
{
    for (uint32_t i = 0; i < 0x100; i++) /* layer 1's */
        wr16(PALETTE_RAM + 2 * i, colour);
}

/* For longer than the 5 seconds after which a silent machine is gone. Neither game waits, the
   picture goes on behind it, and this machine's player stands still. */
static void test_a_network_game_goes_on_behind_its_menu(void)
{
    static uint8_t holds[PEER_FRAMES];
    memset(holds, 0x11, sizeof holds);
    SDL_Joystick *a = plug_in();
    assert(connects(true, RODLAND_VERSION, holds) == 0);
    set_picture(0xFFFF);
    push(false, Open);
    go_on();
    look();
    assert(Seen.colour[0][0] && Seen.colour[0][0] != WHITE);
    set_picture(0);

    key(SDL_SCANCODE_UP, true);
    key(SDL_SCANCODE_Z, true);
    assert(SDL_SetJoystickVirtualAxis(a, SDL_GAMEPAD_AXIS_LEFTX, 32767));
    Uint64 from = SDL_GetTicks();
    long first = Frame;
    while (SDL_GetTicks() - from < 10000) {
        Uint64 t0 = SDL_GetTicks();
        assert(leaves_next() == 0);
        assert(SDL_GetTicks() - t0 < 1000);
        assert(rd16(IO_SYSTEM) == 0xFFFD && rd16(IO_P1) == 0xFFFF && rd16(IO_P2) == 0xFFEE);
    }
    SDL_Log("%ld frames in 10 seconds", Frame - first);
    assert(Frame - first > 280); /* of 561: half, as a busy machine can always be later */
    look();
    EXPECT_PAGE(12, "             RESUME", "             OPTIONS", "             LEAVE");
    assert(colour_of("RESUME") == GREEN);
    key(SDL_SCANCODE_UP, false);
    key(SDL_SCANCODE_Z, false);
    unplug(a);
    SDL_LockMutex(Peer.lock);
    assert(!net_stopped(Peer.net) && Peer.frame > (uint32_t)Frame && Peer.longest < 1000);
    SDL_UnlockMutex(Peer.lock);
    peer_ends(true);
    expect_end("THE OTHER PLAYER LEFT");
}

/* Resume, Options with its pages, and Leave. What's changed there holds at once. */
static void test_the_network_games_menu_works_from_either_device(void)
{
    static const press What = {SDL_SCANCODE_K, SDL_GAMEPAD_BUTTON_WEST};
    SDL_Joystick *a = plug_in();
    config want = ConfigDefaults;
    want.fullscreen = saved().fullscreen;
    for (int pad = 0; pad < 2; pad++) {
        assert(connects(true, RODLAND_VERSION, NULL) == 0);
        for (int back = 0; back < 2; back++) {
            push(pad, Open);
            go_on();
            look();
            assert(colour_of("RESUME") == GREEN);
            push(pad, back ? Back : Pick);
            go_on();
            look();
            assert(colour_of("RESUME") == 0);
        }

        push_page(pad, OPTIONS);
        push_pick(pad, 0);
        push(pad, Down);
        push(pad, Left);
        go_on();
        look();
        want.fullscreen = !want.fullscreen;
        EXPECT_PAGE(12, want.fullscreen ? "        FULLSCREEN <ON >" : "        FULLSCREEN <OFF>",
                    "        VOLUME     < 90>", "        CONTROLS");
        assert(saved().volume == 90 && saved().fullscreen == want.fullscreen);
        push(pad, Right);
        push_pick(pad, 1);
        push_pick(pad, ROW_BUTTON1);
        push(pad, What);
        go_on();
        look();
        assert(colour_of(pad ? "BTN 1 -            X" : "BTN 1 K            A") == GREEN);
        push(pad, Back);
        push(pad, Back);
        go_on();
        look();
        EXPECT_PAGE(12, "             RESUME", "             OPTIONS", "             LEAVE");
        assert(colour_of("OPTIONS") == GREEN);
        push(pad, Back);
        go_on();
        pad ? button(a, What.button, true) : key(What.key, true);
        expect_mine(0xEF);
        pad ? button(a, What.button, false) : key(What.key, false);
        push_page(pad, CONTROLS_PAGE);
        push_pick(pad, ROW_DEFAULTS);
        push_close(pad, CONTROLS_PAGE);
        go_on();
        config c = saved();
        assert(same(&c, &want));

        push(pad, Open);
        push_pick(pad, 2);
        assert(leaves_next() == SHELL_LAUNCH);
        assert(strcmp(peer_ends(false), "the other player left") == 0);
        look_at_launch(); /* the one who leaves needs no reason */
        expect_launch_list();
    }
    unplug(a);
}

/* Nor does losing focus open its menu. All that's the same while that's open, and closing the
   window quits. The second session starts without the menu that the first ended with. */
static void test_nothing_pauses_or_resets_a_network_game(void)
{
    SDL_Event nothing[] = {
        {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_F3, .down = true}},
        {.type = SDL_EVENT_WINDOW_FOCUS_LOST},
    };
    for (int session = 0; session < 2; session++) {
        assert(connects(true, RODLAND_VERSION, NULL) == 0);
        for (int open = 0; open < 2; open++) {
            if (open)
                push(false, Open);
            for (int i = 0; i < (int)SDL_arraysize(nothing); i++) {
                assert(SDL_PushEvent(&nothing[i]));
                go_on();
                look();
                assert(colour_of("RESUME") == (open ? GREEN : 0));
            }
        }
        assert(SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_QUIT}));
        assert(leaves_next() == SHELL_QUIT);
        peer_ends(true);
        expect_end("THE OTHER PLAYER LEFT");
    }
}

static Uint32 SDLCALL open_later(void *userdata, SDL_TimerID id, Uint32 ms)
{
    (void)userdata, (void)id, (void)ms;
    push(false, Open);
    return 0;
}

static Uint32 SDLCALL leave_later(void *userdata, SDL_TimerID id, Uint32 ms)
{
    (void)userdata, (void)id, (void)ms;
    push_pick(false, 2);
    return 0;
}

/* The menu's as it was drawn before what ends the wait, as no frame comes to draw it again. */
static void test_the_menu_works_while_a_network_game_is_stalled(void)
{
    enum { OPENED_BEFORE, OPENED_IN_IT, CLOSED_IN_IT, WAYS };
    for (int way = 0; way < WAYS; way++) {
        assert(connects(true, RODLAND_VERSION, NULL) == 0);
        peer_goes_to(5); /* where it sends its input for frame 7 */
        while (Frame < 7)
            assert(leaves_next() == 0);
        Uint64 t0 = SDL_GetTicks();
        if (way != OPENED_IN_IT)
            push(false, Open); /* the frame it's in is drawn already */
        else
            assert(SDL_AddTimer(100, open_later, NULL));
        if (way == CLOSED_IN_IT) {
            assert(SDL_AddTimer(100, close_later, NULL));
            assert(SDL_AddTimer(300, quit_later, NULL));
        } else
            assert(SDL_AddTimer(300, leave_later, NULL));
        int how = SHELL_RESET;
        Frame++;
        switch (setjmp(ShellExit)) {
        case 0:
            shell_line240();
            assert(!"the game went on");
        case SHELL_LAUNCH:
            how = SHELL_LAUNCH;
            break;
        case SHELL_QUIT:
            how = SHELL_QUIT;
        }
        assert(SDL_GetTicks() - t0 >= 290);
        look();
        assert((colour_of("LEAVE") != 0) == (way != CLOSED_IN_IT));
        if (way == CLOSED_IN_IT) {
            assert(how == SHELL_QUIT);
            peer_ends(true);
            expect_end("THE OTHER PLAYER LEFT");
        } else {
            assert(how == SHELL_LAUNCH);
            shell_line240(); /* past the end mark, as in leaves() */
            assert(strcmp(peer_ends(false), "the other player left") == 0);
            look_at_launch();
            expect_launch_list();
        }
    }
}

/* As in a local game. */
static void test_a_button_held_from_the_network_games_menu_waits_for_its_release(void)
{
    assert(connects(true, RODLAND_VERSION, NULL) == 0);
    push(false, Open);
    go_on();
    push(false, Pick);
    key(SDL_SCANCODE_Z, true);
    key(SDL_SCANCODE_RIGHT, true);
    expect_mine(0xFE); /* directions carry on */
    expect_mine(0xFE);
    key(SDL_SCANCODE_Z, false);
    expect_mine(0xFE);
    key(SDL_SCANCODE_Z, true);
    expect_mine(0xEE);
    key(SDL_SCANCODE_Z, false);
    key(SDL_SCANCODE_RIGHT, false);
    peer_ends(true);
    expect_end("THE OTHER PLAYER LEFT");
}

/* As from the menu: a button that was down before the game isn't a press in it. */
static void test_a_button_held_from_the_waiting_page_waits_for_its_release(void)
{
    key(SDL_SCANCODE_Z, true);
    assert(connects(true, RODLAND_VERSION, NULL) == 0);
    expect_mine(0xFF);
    key(SDL_SCANCODE_Z, false);
    expect_mine(0xFF);
    key(SDL_SCANCODE_Z, true);
    expect_mine(0xEF);
    key(SDL_SCANCODE_Z, false);
    peer_ends(true);
    expect_end("THE OTHER PLAYER LEFT");
}

/* A page of the launch screen, which the flags open first. Back goes to its list. */
static void test_waiting_is_a_page_of_the_launch_screen(void)
{
    for (int hosts = 0; hosts < 2; hosts++) {
        assert(connects(hosts, RODLAND_VERSION, NULL) == 0);
        look();
        if (hosts)
            EXPECT_PAGE(14, "      WAITING FOR A PLAYER");
        else
            EXPECT_PAGE(14, "     CONNECTING TO THE HOST");
        peer_ends(true);
        expect_end("THE OTHER PLAYER LEFT");
        for (int pad = 0; pad < 2; pad++) {
            hosts ? shell_net_host(PORT, NET_AUTO_DELAY) : shell_net_join(ADDRESS);
            push(pad, Back);
            push(pad, Down);
            look_at_launch();
            expect_launch_list();
            assert(colour_of("NETPLAY") == GREEN);
        }
    }
}

/* The reason goes with the next game, and it's never over the list or off the picture. */
static void test_the_launch_screen_says_why_there_is_no_network_game(void)
{
    char err[NET_ERR_LEN], address[250] = "[";
    net *taken = net_host(PORT, 2, 1, RODLAND_VERSION, err);
    assert(taken);
    shell_net_host(PORT, 2);
    look_at_launch();
    assert(colour_of("PLAY") == GREEN && colour_of("QUIT") == PINK);
    assert(colour_of("UDP PORT 47779 IS TAKEN") == BLUE);
    push_pick(false, 0);
    assert(launches() == 0);
    look_at_launch();
    assert(colour_of("UDP PORT 47779 IS TAKEN") == 0);
    net_close(taken);

    memset(address + 1, 'x', sizeof address - 2); /* as long as it gets */
    shell_net_join(address);
    look_at_launch();
    assert(colour_of("QUIT") == PINK);
    assert(colour_of("NO ADDRESS FOUND FOR") == BLUE);
    assert(colour_of("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX") == BLUE);
    int xs = 0;
    for (int line = 0; line < 28; line++)
        for (int col = 0; col < 32; col++)
            xs += Seen.text[line][col] == 'X';
    assert(xs == NET_ERR_LEN - 1 - (int)strlen("no address found for ["));
}

/* From the launch screen to Start on the form that hosts, with this port and delay in it. */
static void push_host(const char *port, int delay)
{
    push_netplay(false, 0);
    push(false, Down);
    erase_all();
    type(port);
    push(false, Down);
    while (delay--)
        push(false, Right);
    push(false, Down);
}

/* Without any flags. Two presses host with what's in the form, which stays there. */
static void test_a_form_hosts_a_game(void)
{
    static const uint8_t Holds[PEER_FRAMES] = {[1] = 0x01};
    char err[NET_ERR_LEN];
    push_host("47779", 2);
    look_at_launch();
    for (int pad = 0; pad < 2; pad++) {
        push_netplay(pad, 0);
        push(pad, Pick);
        assert(plays(net_join(ADDRESS, RODLAND_VERSION, err), Holds) == 0);
        EXPECT_PAGE(14, "      WAITING FOR A PLAYER");
        /* the delay of 2 */
        expect_next(0xFFFF, 0xFF, 0xFF);
        expect_next(0xFFFF, 0xFF, 0xFF);
        expect_next(0xFFFF, 0xFF, 0xFE);
        peer_ends(true);
        expect_end("THE OTHER PLAYER LEFT"); /* on the first list */
        push_netplay(pad, 0);
        look_at_launch();
        expect_form("          PORT  47779", "          DELAY <   2>", "          START", "");
    }
    push_host("7777", NET_MAX_DELAY - 1); /* round to AUTO */
    look_at_launch();
}

/* Picking a field is Start too, and text goes on no longer than the form. */
static void test_a_form_joins_a_game(void)
{
    static const char *const Addresses[] = {"127.0.0.1:47779", "[::1]:47779"};
    char err[NET_ERR_LEN];
    for (int i = 0; i < 2; i++) {
        push_join("old", "7777");
        paste(Addresses[i], SDL_KMOD_LGUI);
        push(false, (press){.key = SDL_SCANCODE_RETURN});
        assert(plays(net_host(PORT, 2, 1, RODLAND_VERSION, err), NULL) == 0);
        EXPECT_PAGE(14, "     CONNECTING TO THE HOST");
        assert(!SDL_TextInputActive(SDL_GetWindows(NULL)[0]));
        go_on();
        peer_ends(true);
        expect_end("THE OTHER PLAYER LEFT");
        push_netplay(false, 1);
        push(false, Up);
        look_at_launch();
        expect_form(i ? "    HOST ::1" : "    HOST 127.0.0.1", "    PORT 47779", "    START", "");
    }
}

/* It's still the form, with why under it until that's typed over. */
static void test_a_form_that_cannot_be_right_starts_nothing(void)
{
    static const struct {
        const char *host, *port, *why; /* host: NULL on the form that hosts */
    } Forms[] = {
        {"", "7777", "THE HOST ADDRESS IS MISSING"},
        {"127.0.0.1:7777", "7777", "NOT A HOST NAME OR IP ADDRESS"},
        {"fe80::xyz", "7777", "NOT AN IPV6 ADDRESS"},
        {"127.0.0.1", "", "THE PORT HAS TO BE 1 TO 65535"},
        {"127.0.0.1", "0", "THE PORT HAS TO BE 1 TO 65535"},
        {"127.0.0.1", "65536", "THE PORT HAS TO BE 1 TO 65535"},
        {NULL, "", "THE PORT HAS TO BE 1 TO 65535"},
        {NULL, "0", "THE PORT HAS TO BE 1 TO 65535"},
        {NULL, "65536", "THE PORT HAS TO BE 1 TO 65535"},
    };
    for (int i = 0; i < (int)SDL_arraysize(Forms); i++) {
        if (Forms[i].host) {
            push_join(Forms[i].host, Forms[i].port);
            push(false, Up);
        } else
            push_host(Forms[i].port, 0);
        push(false, Pick);
        look_at_launch();
        assert(colour_of("START") == GREEN);
        assert(colour_of(Forms[i].why) == BLUE);
    }
    push_host("0", 0);
    push(false, Pick);
    push(false, Up);
    push(false, Up);
    type("1");
    look_at_launch();
    assert(colour_of("THE PORT TO WAIT ON") == BLUE);
    push_host("0", 0);
    push(false, Pick);
    push(false, Back);
    look_at_launch();
    EXPECT_PAGE(13, "          HOST A GAME", "          JOIN A GAME");
}

/* What fails before the game starts is said on the form, with what was typed still there. */
static void test_a_failed_connection_comes_back_to_its_form(void)
{
    char err[NET_ERR_LEN], address[248];
    net *taken = net_host(PORT, 2, 1, RODLAND_VERSION, err);
    assert(taken);
    push_host("47779", 0);
    push(false, Pick);
    look_at_launch();
    expect_form("          PORT  47779", "          DELAY <AUTO>", "          START",
                "    UDP PORT 47779 IS TAKEN");
    assert(colour_of("START") == GREEN);
    push_host("47779", 0);
    push(false, Pick);
    push(false, Up);
    push(false, Right); /* the reason makes way for the delay's hint */
    look_at_launch();
    assert(colour_of("INPUT DELAY: 17 MS") == BLUE);
    push_netplay(false, 0);
    push(false, Up);
    push(false, Left);
    look_at_launch();
    net_close(taken);

    push_join("127.0.0.1", "47779");
    push(false, Up);
    push(false, Pick);
    Uint64 t0 = SDL_GetTicks();
    assert(SDL_AddTimer(NET_LEFT_MS + 1000, quit_later, NULL)); /* from the form */
    assert(launches() == SHELL_QUIT);
    assert(SDL_GetTicks() - t0 >= NET_LEFT_MS);
    expect_form("    HOST 127.0.0.1", "    PORT 47779", "    START", "    NO ANSWER FROM THE HOST");
    assert(colour_of("START") == GREEN);

    memset(address, 'x', sizeof address - 1); /* the longest, and the longest reason */
    address[sizeof address - 1] = 0;
    push_join(address, "65535");
    push(false, Up);
    push(false, Pick);
    look_at_launch();
    assert(colour_of("HOST XXXXXXXXXXXXXXXXXX") == PINK && colour_of("PORT 65535") == PINK);
    assert(colour_of("START") == GREEN && colour_of("NO ADDRESS FOUND FOR") == BLUE);
    int xs = 0;
    for (int line = 19; line < 28; line++)
        for (int col = 0; col < 32; col++)
            xs += Seen.text[line][col] == 'X';
    assert(xs == NET_ERR_LEN - 1 - (int)strlen("no address found for "));
}

/* To the line it was started from, on either form. */
static void test_back_from_waiting_goes_to_the_form(void)
{
    push_join("127.0.0.1", "47779");
    look_at_launch();
    for (int pad = 0; pad < 2; pad++) {
        push_netplay(pad, 0);
        push(pad, Pick);
        push(pad, Back);
        look_at_launch();
        expect_form("          PORT  47779", "          DELAY <AUTO>", "          START", "");
        assert(colour_of("START") == GREEN);
        push_netplay(pad, 1);
        push(pad, (press){SDL_SCANCODE_RETURN, SDL_GAMEPAD_BUTTON_START});
        push(pad, Back);
        look_at_launch();
        expect_form("    HOST 127.0.0.1~", "    PORT 47779", "    START",
                    " NAME OR IP ADDRESS OF THE HOST");
    }
}

/* The reason that a session ended is the first list's alone. It's still there after Options. */
static void test_the_forms_do_not_say_why_the_last_game_ended(void)
{
    assert(connects(true, RODLAND_VERSION, NULL) == 0);
    peer_ends(true);
    int how = 0;
    for (int i = 0; !how && i < 100; i++)
        how = leaves_next();
    assert(how == SHELL_LAUNCH);
    push_pick(false, 2);
    look_at_launch();
    assert(colour_of("CONTROLS") == PINK && colour_of("THE OTHER PLAYER LEFT") == 0);
    push_pick(false, 2);
    push(false, Back);
    look_at_launch();
    assert(colour_of("OPTIONS") == GREEN && colour_of("THE OTHER PLAYER LEFT") == BLUE);
    push_netplay(false, 0);
    look_at_launch();
    assert(colour_of("START") == GREEN && colour_of("THE OTHER PLAYER LEFT") == 0);
}

/* The one with the other build hears why, and the other one waits on. */
static void test_another_build_is_turned_away(void)
{
    assert(SDL_AddTimer(500, quit_later, NULL)); /* from the launch screen's list */
    assert(connects(false, RODLAND_VERSION " pace", NULL) == SHELL_QUIT);
    assert(says("the host has version " RODLAND_VERSION " pace, this one is " RODLAND_VERSION " "));
    assert(strcmp(peer_ends(true), "") == 0);
}

/* Work RAM is compared every 50 frames, but for its end, from $0F7E00. */
static void test_other_ram_ends_the_session_with_the_frame(void)
{
    assert(connects(true, RODLAND_VERSION, NULL) == 0);
    SDL_LockMutex(Peer.lock);
    net_hash(Peer.net, 50, mem + 0x0F0000, 0x7E00);
    mem[0x0F7E00] ^= 1;
    net_hash(Peer.net, 100, mem + 0x0F0000, 0x7E00);
    SDL_UnlockMutex(Peer.lock);
    while (Frame < 120)
        assert(leaves_next() == 0);
    SDL_LockMutex(Peer.lock);
    net_hash(Peer.net, 150, mem + 0x0F0000, 0x7E00);
    SDL_UnlockMutex(Peer.lock);
    mem[0x0F7DFF] ^= 1;
    expect_end("THE TWO GAMES DRIFTED APART BY");
    assert(colour_of("FRAME 150") == BLUE);
    assert(strcmp(peer_ends(false), "the two games drifted apart by frame 150") == 0);
    mem[0x0F7DFF] ^= 1;
    mem[0x0F7E00] ^= 1;
}

/* Each session's inputs, as an input log beside the config: a new one each time. */
static void test_a_session_leaves_an_input_log(void)
{
    static const uint8_t Holds[PEER_FRAMES] = {[1] = 0x11};
    static const char Head[] = "# rodland input log (ADR 0007): SYSTEM P1 P2 per frame, from "
                               "frame 1\nrun net-%s\ndsw B8FF\n"
                               "NoSlowdown\nFastTransition\nSteadyEnemies\nFreePlayContinue\n"
                               "EpisodeBySwitch\n",
                      *const Lines[2] = {"FFFF FFFF FFFF\nFFFF FFFF FFFF\nFFFE FFEE FFFF\n",
                                         "FFFF FFFF FFFF\nFFFF FFFF FFFF\nFFFD FFFF FFEE\n"};
    wr16(IO_DSW, 0xB8FF);
    as_played(true);
    for (int hosts = 0; hosts < 2; hosts++)
        for (int again = 0; again < 2; again++) {
            char want[400], file[32];
            const char *role = hosts ? "host" : "join";
            assert(connects(hosts, RODLAND_VERSION, Holds) == 0);
            for (int i = 0; i < 3; i++)
                assert(leaves_next() == 0);
            shell_close();
            peer_ends(true);
            headless("none");
            assert(shell_open(&Rs));
            SDL_snprintf(file, sizeof file, "net-%s.log", role);
            int head = SDL_snprintf(want, sizeof want, Head, role);
            SDL_strlcpy(want + head, Lines[hosts], sizeof want - (size_t)head);
            char *text = SDL_LoadFile(file, NULL);
            assert(text && strcmp(text, want) == 0);
            SDL_free(text);
        }
    as_played(false);
    wr16(IO_DSW, 0);
}

/* 106,778 cycles at 6 MHz are 17.796 ms. Only the floor is checked: a busy
   machine can always be later. */
static void test_a_frame_takes_its_time(void)
{
    shell_line240();
    Uint64 t0 = SDL_GetTicksNS();
    for (int i = 0; i < 60; i++)
        shell_line240();
    double ms = (double)(SDL_GetTicksNS() - t0) / 1e6;
    SDL_Log("60 frames took %.1f ms", ms);
    assert(ms > 59 * 17.796);
}

/* The shell again, on one of SDL's own audio drivers, or on none. Its devices take 10 ms at a
   time, in scale times as long. */
static void reopen(const char *driver, const char *scale)
{
    shell_close();
    headless(driver);
    SDL_SetHint(SDL_HINT_AUDIO_DUMMY_TIMESCALE, scale);
    SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, "test_shell.raw");
    SDL_SetHint(SDL_HINT_AUDIO_FORMAT, "S16");
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "441", SDL_HINT_OVERRIDE);
    assert(shell_open(&Rs));
}

/* Every frame's audio from here on: each chip at a level of its own. */
static void chips_at(float left, float right, float oki1, float oki2)
{
    ChipsAudio.ym_len = 973;
    ChipsAudio.oki_len[0] = ChipsAudio.oki_len[1] = 539;
    for (int i = 0; i < 973; i++)
        ChipsAudio.ym[i][0] = left, ChipsAudio.ym[i][1] = right;
    for (int i = 0; i < 539; i++)
        ChipsAudio.oki[0][i] = oki1, ChipsAudio.oki[1][i] = oki2;
}

static double frames_ms(int n)
{
    Uint64 t0 = SDL_GetTicksNS();
    while (n--)
        shell_line240();
    double ms = (double)(SDL_GetTicksNS() - t0) / 1e6;
    SDL_Log("the frames took %.1f ms", ms);
    return ms;
}

/* Whether the device got at least 100 ms of this level. */
static bool heard(double left, double right)
{
    size_t size;
    int n = 0;
    Sint16 *s = SDL_LoadFile("test_shell.raw", &size);
    assert(s);
    for (size_t i = 0; i < size / 4; i++)
        n += SDL_fabs(s[2 * i] / 32768.0 - left) < 0.002 &&
             SDL_fabs(s[2 * i + 1] / 32768.0 - right) < 0.002;
    SDL_free(s);
    return n >= 4410;
}

/* MAME's routes for the board: the YM2151 in stereo at 0.80, each OKI on both sides at 0.30. */
static void test_the_chips_are_mixed_as_on_the_board(void)
{
    reopen("disk", "1");
    chips_at(0.5f, -0.25f, 0.4f, 0.2f);
    frames_ms(30);
    shell_close(); /* it ends the file */
    assert(heard(0.58, -0.02));
    /* four voices at once: past 1 before its gain, and no clipping after it */
    reopen("disk", "1");
    chips_at(0, 0, 3, 0);
    frames_ms(30);
    shell_close();
    assert(heard(0.9, 0.9));
}

/* Moves the menu's volume so many steps. */
static void turn(bool pad, press way, int steps)
{
    push_page(pad, OPTIONS);
    push(pad, Down);
    while (steps--)
        push(pad, way);
    push_close(pad, OPTIONS);
    assert(leaves() == 0);
}

static void test_the_volume_is_heard_and_saved(void)
{
    chips_at(0.5f, -0.25f, 0.4f, 0.2f);
    for (int pad = 0; pad < 2; pad++) {
        reopen("disk", "1");
        turn(pad, Left, 5);
        assert(saved().volume == 50);
        frames_ms(30);
        shell_close();
        assert(heard(0.145, -0.005)); /* half way by ear is a quarter of the level */
        reopen("disk", "1");
        turn(pad, Left, 7); /* it stops at both ends */
        assert(saved().volume == 0);
        turn(pad, Right, 12);
        assert(saved().volume == 100);
        shell_close();
    }
}

/* A device that takes twice as long makes the game take twice as long. */
static void test_the_audio_device_paces_the_game(void)
{
    reopen("dummy", "2");
    frames_ms(5);
    double ms = frames_ms(60);
    assert(ms > 2 * 58 * 17.796);
    shell_close();
}

/* As when a wireless one goes away: the game waits a second for it, then goes on by the timer
   until it's back. */
static void test_a_stuck_audio_device_doesnt_stop_the_game(void)
{
    reopen("dummy", "150"); /* 1.5 seconds between each time it takes some */
    assert(frames_ms(1) > 990);
    double ms = frames_ms(20);
    assert(ms > 18 * 17.796 && ms < 900);
    int n = 0;
    while (frames_ms(1) < 500) /* it waits again: the device is back */
        assert(++n < 200);
    shell_close();
}

static void idle(void)
{
    wr16(IO_SYSTEM, 0xFFFF);
    wr16(IO_P1, 0xFFFF);
    wr16(IO_P2, 0xFFFF);
}

/* From the middle of a demo: the game comes up as it does from power-on, and
   the RAM is left to it, as on the board. */
static void test_reset_boots_the_game_again(void)
{
    static uint8_t fresh[MEM_SIZE], before[MEM_SIZE];
    Frontend = idle;
    host_init(&Rs, 0xB8FF);
    host_run(1000);
    memcpy(fresh, mem, MEM_SIZE);
    host_init(&Rs, 0xB8FF);
    host_run(3000);
    assert(memcmp(mem, fresh, MEM_SIZE) != 0);
    memcpy(before, mem, MEM_SIZE);
    host_reset();
    assert(memcmp(mem, before, MEM_SIZE) == 0);
    host_run(1000);
    int differ = 0;
    for (uint32_t a = 0; a < MEM_SIZE; a++)
        if (mem[a] != fresh[a]) {
            SDL_Log("$%06X: %02X, from power-on %02X", (unsigned)a, mem[a], fresh[a]);
            differ++;
        }
    assert(!differ);
}

/* A game without START or coins: one player starts it with button 1, the other joins, and both
   get to the CONTINUE screen. There that one continues, or the game is over. */
enum { ATTRACT, START_SCREEN, JOINING, PLAYING, CONTINUE, CONTINUED, OVER };
/* actors.h has its own look(), so not from there */
#define LIVES(p) (0x0F413Au + 0x80u * (uint32_t)(p))
#define SCORE(p) (P1_SCORE + 4u * (uint32_t)(p))
#define COUNTDOWN 0x0F307Cu
/* the CONTINUE screen's first tile, where it draws it */
#define ON_CONTINUE (rd16(0x0982D4) == 0x3402)
static int Step, Starter, End; /* End: the step it's to stop at, CONTINUED or OVER */
static long Since;             /* the CONTINUE screen's first frame */
static SDL_Joystick *Pad;

static bool in(int p) { return rd16(LIVES(p)); }

static void press_button(int p, int n, bool down)
{
    if (p)
        key(n == 1 ? SDL_SCANCODE_Z : SDL_SCANCODE_X, down);
    else
        button(Pad, n == 1 ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST, down);
}

/* The picture's bottom line, as layer 3 has it: a column of the map for each character. */
static const char *bottom_line(void)
{
    static char line[33];
    for (uint32_t x = 0; x < 32; x++) {
        int c = mem[SCROLL3_RAM + 0x40 * x + 2 * 28 + 1];
        line[x] = (char)(c > ' ' && c < 0x7F ? c : ' ');
    }
    return line;
}

/* The countdown goes from 9 to 0 at these frames of the screen: at a press of button 2, which is
   held for 5, or by itself after 60. The last press is button 1 or 2, for either end. */
static void on_the_continue_screen(int other)
{
    enum { ALONE = -1, LAST = 260 };
    static const struct {
        int at, by;
    } Drops[] = {{10, 0},  {30, 1},  {90, ALONE}, {150, ALONE}, {160, 0},
                 {180, 1}, {200, 0}, {220, 1},    {240, 0}};
    int t = (int)(Frame - Since), left = 9;
    bool down[2] = {false, false};
    for (int i = 0; i < (int)SDL_arraysize(Drops); i++) {
        left -= t > Drops[i].at;
        if (Drops[i].by != ALONE)
            down[Drops[i].by] |= t >= Drops[i].at && t < Drops[i].at + 5;
    }
    if (rd16(COUNTDOWN) != left)
        SDL_Log("frame %d of CONTINUE: %d, not %d", t, rd16(COUNTDOWN), left);
    assert(t <= LAST && rd16(COUNTDOWN) == left);
    assert(!strstr(bottom_line(), "CREDIT") && !strstr(bottom_line(), "99"));
    press_button(0, 2, down[0]);
    press_button(1, 2, down[1]);
    if (t == LAST)
        press_button(other, End == CONTINUED ? 1 : 2, true);
}

static void play_to_the_end(void)
{
    int other = !Starter, was = Step;
    bool booted = Frame > 200; /* before that, it's testing its RAM */
    /* the same game all the way */
    assert(Step == ATTRACT || Step == OVER || rd16(GAME_ACTIVE));
    if (Step == ATTRACT && booted && rd16(GAME_ACTIVE)) {
        assert(!in(0) && !in(1)); /* it was a short press */
        Step = START_SCREEN;
    } else if (Step == START_SCREEN && in(Starter)) {
        assert(!in(other));
        Step = JOINING;
    } else if (Step == JOINING && in(other)) {
        assert(in(Starter) && rd16(ROUND) == 1);
        wr16(LIVES(0), 1); /* so it isn't long */
        wr16(LIVES(1), 1);
        wr32(SCORE(other), 0x1000);
        Step = PLAYING;
    } else if (Step == PLAYING && ON_CONTINUE) {
        assert(!in(0) && !in(1));
        Since = Frame;
        Step = CONTINUE;
    } else if (Step == CONTINUE && in(other)) {
        assert(!in(Starter) && rd16(ROUND) == 1);
        assert(rd32(SCORE(other)) == 0);
        Step = CONTINUED;
    } else if (Step == CONTINUE && rd16(COUNTDOWN) == 0xFFFF)
        Step = OVER;
    if (Step != was)
        SDL_Log("frame %ld: step %d, lives %d and %d, round %d", Frame, Step, rd16(LIVES(0)),
                rd16(LIVES(1)), rd16(ROUND));
    press_button(0, 1, false);
    press_button(1, 1, false);
    press_button(0, 2, false);
    press_button(1, 2, false);
    if (Step < PLAYING)
        press_button(Step < JOINING ? Starter : other, 1, booted && Frame % 64 < 5);
    else if (Step == CONTINUE)
        on_the_continue_screen(other);
    shell_line240();
    if (Step == CONTINUED || (Step == OVER && !rd16(GAME_ACTIVE)))
        longjmp(ShellExit, SHELL_QUIT);
}

static void play(int starter, int end)
{
    shell_config("test_shell_data.txt"); /* there's none, so the defaults */
    reopen("dummy", "0.1");              /* ten times as fast */
    SDL_SetRenderVSync(SDL_GetRenderer(SDL_GetWindows(NULL)[0]), 0);
    Pad = plug_in();
    as_played(true);
    Frontend = play_to_the_end;
    Step = ATTRACT;
    Starter = starter;
    End = end;
    host_init(&Rs, 0xB8FF);
    if (setjmp(ShellExit) == 0)
        host_run(4000);
    assert(Step == end && (end == CONTINUED || !rd16(GAME_ACTIVE)));
    as_played(false);
    unplug(Pad);
    shell_close();
}

static void test_button_1_starts_joins_and_continues(void)
{
    play(0, CONTINUED);
    play(1, CONTINUED);
}

static void test_button_2_hurries_the_countdown_to_game_over(void) { play(0, OVER); }

static char Logged[4096];

static void SDLCALL keep_log(void *userdata, int category, SDL_LogPriority priority,
                             const char *message)
{
    (void)userdata, (void)category, (void)priority;
    SDL_strlcat(Logged, message, sizeof Logged);
    SDL_strlcat(Logged, "\n", sizeof Logged);
}

/* The high scores, in the program as main runs it, up to when it quits. They're beside the test's
   config, so never the player's own. */
#define HISCORES "hiscores.dat"
#define TABLE_LEN (25 * 22)
#define HIGH_SCORE 0x0F3030u      /* the game's, whose name... */
#define HIGH_NAME_SHOWN 0x098304u /* ...is here in layer 3, a column for each letter */
#define BOOTED 200                /* a frame when the power-on test is over */
static int Boots;                 /* since the program started */
static long Asked;                /* for the name at this frame, or 0 */

static void run_program(void (*frontend)(void))
{
    shell_config("test_hiscores.txt"); /* there's none, so the defaults */
    reopen("dummy", "0.01");           /* as fast as it goes */
    SDL_SetRenderVSync(SDL_GetRenderer(SDL_GetWindows(NULL)[0]), 0);
    as_played(true);
    host_init(&Rs, 0xB8FF);
    Frontend = frontend;
    Boots = 0;
    switch (setjmp(ShellExit)) {
    case 0:
    case SHELL_RESET:
        /* what SDL_PollEvent left in the queue, as in leaves: the next events would wait a frame */
        SDL_FlushEvent(SDL_EVENT_POLL_SENTINEL);
        Boots++;
        Asked = 0;
        host_reset();
        host_run(10000);
        assert(!"it never quit");
    }
    as_played(false);
    shell_close();
}

/* The table with a score of $123456 from round 1 on top, or with a NULL name, the ROM's. */
static const uint8_t *table_with(const char *name)
{
    static uint8_t table[TABLE_LEN];
    for (int i = 0; i < 25; i++)
        memcpy(table + 22 * i, Rs.main + 0x1F81A, 22);
    if (name) {
        memcpy(table, "\x00\x12\x34\x56", 4);
        for (int i = 0; i < 8; i++) {
            table[4 + 2 * i] = 0;
            table[5 + 2 * i] = (uint8_t)(*name ? *name++ + 0x80 : ' ');
        }
        memcpy(table + 20, "\x00\x01", 2);
    }
    return table;
}

static void expect_file(const char *name)
{
    size_t size;
    void *file = SDL_LoadFile(HISCORES, &size);
    assert(file && size == TABLE_LEN && memcmp(file, table_with(name), TABLE_LEN) == 0);
    SDL_free(file);
}

/* Player 2's game: it starts, gets that score, and is soon over. */
static void play_for_a_score(void)
{
    bool on = Frame > BOOTED && Frame % 16 < 5; /* before that, it's testing its RAM */
    press_button(1, 1, on && !in(1) && !ON_CONTINUE && !Asked);
    press_button(1, 2, on && ON_CONTINUE);
    if (Frame > BOOTED && rd16(GAME_ACTIVE) && rd16(ROUND) == 1 && in(1)) {
        wr16(LIVES(1), 1);
        wr32(SCORE(1), 0x123456);
    }
    if (Frame > BOOTED && !Asked && rd16(HISCORE_STEP) == 3)
        Asked = Frame;
}

/* Once the name is asked for: a letter's key every 8 frames. A is where the hand starts, and END is
   left of it and up, round the edges. */
static void type_ab_end(void)
{
    static const SDL_Scancode Keys[] = {SDL_SCANCODE_Z,    SDL_SCANCODE_RIGHT, SDL_SCANCODE_Z,
                                        SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT,  SDL_SCANCODE_UP,
                                        SDL_SCANCODE_Z};
    long t = Frame - Asked - 8; /* the last press is over by then */
    if (!Asked || t < 0)
        return;
    for (int i = 0; i < (int)SDL_arraysize(Keys); i++)
        key(Keys[i], false);
    if (t / 8 < (int)SDL_arraysize(Keys))
        key(Keys[t / 8], t % 8 < 4);
}

static void close_window(void)
{
    SDL_Event quit = {.type = SDL_EVENT_QUIT};
    assert(SDL_PushEvent(&quit));
}

/* Once the game has booted. */
static void expect_table_and_quit(const char *name)
{
    if (Frame < 300)
        return;
    assert(memcmp(mem + HISCORE_TABLE, table_with(name), TABLE_LEN) == 0);
    close_window();
}

static void wins_then_resets(void)
{
    if (Boots == 1) {
        play_for_a_score();
        type_ab_end();
        if (Asked && !rd16(HISCORE_STEP))
            push(false, (press){.key = SDL_SCANCODE_F3});
    } else
        expect_table_and_quit("ab");
    shell_line240();
}

static void sees_the_high_score(void)
{
    press_button(1, 1, Frame > BOOTED && Frame % 16 < 5 && !in(1));
    if (Frame > BOOTED && rd16(GAME_ACTIVE) && rd16(ROUND) == 1 && in(1)) {
        assert(memcmp(mem + HISCORE_TABLE, table_with("ab"), TABLE_LEN) == 0);
        assert(rd32(HIGH_SCORE) == 0x123456);
        if (rd16(HIGH_NAME_SHOWN) == 'a' + 0x80 && rd16(HIGH_NAME_SHOWN + 0x40) == 'b' + 0x80)
            close_window();
    }
    shell_line240();
}

static void test_a_score_is_there_after_a_reset_and_after_quitting(void)
{
    SDL_RemovePath(HISCORES);
    run_program(wins_then_resets);
    assert(Boots == 2);
    expect_file("ab");
    run_program(sees_the_high_score);
}

enum { BY_F3, BY_RESET, BY_CLOSING, BY_QUIT };
static int LeavesBy;

/* With both letters typed, but no END. */
static void leaves_the_name_entry(void)
{
    if (Boots == 1) {
        play_for_a_score();
        type_ab_end();
        if (Asked && Frame == Asked + 32) {
            assert(rd16(HISCORE_STEP) == 3 && !SDL_GetPathInfo(HISCORES, NULL));
            if (LeavesBy == BY_F3)
                push(false, (press){.key = SDL_SCANCODE_F3});
            else if (LeavesBy == BY_CLOSING)
                close_window();
            else {
                push(false, Open);
                push_pick(false, LeavesBy == BY_RESET ? 2 : 3);
            }
        }
    } else
        expect_table_and_quit("ab");
    shell_line240();
}

static void has_ab(void)
{
    expect_table_and_quit("ab");
    shell_line240();
}

static void test_leaving_during_the_name_entry_keeps_the_letters_so_far(void)
{
    for (LeavesBy = BY_F3; LeavesBy <= BY_QUIT; LeavesBy++) {
        SDL_RemovePath(HISCORES);
        run_program(leaves_the_name_entry);
        assert(Boots == (LeavesBy <= BY_RESET ? 2 : 1));
        expect_file("ab");
        run_program(has_ab);
    }
}

static void has_the_roms(void)
{
    expect_table_and_quit(NULL);
    shell_line240();
}

/* Whether a run of the program logs this. */
static bool logs(void (*frontend)(void), const char *want)
{
    SDL_LogOutputFunction log;
    void *userdata;
    SDL_GetLogOutputFunction(&log, &userdata);
    SDL_SetLogOutputFunction(keep_log, NULL);
    Logged[0] = 0;
    run_program(frontend);
    SDL_SetLogOutputFunction(log, userdata);
    return strstr(Logged, want) != NULL;
}

static void test_without_a_file_the_table_is_the_roms(void)
{
    SDL_RemovePath(HISCORES);
    assert(!logs(has_the_roms, HISCORES));
    assert(!SDL_GetPathInfo(HISCORES, NULL));
}

static void test_a_file_of_another_size_is_ignored_and_logged(void)
{
    static const int Sizes[] = {0, TABLE_LEN - 1, TABLE_LEN + 1};
    uint8_t file[TABLE_LEN + 1] = {0};
    memcpy(file, table_with("ab"), TABLE_LEN);
    for (int i = 0; i < (int)SDL_arraysize(Sizes); i++) {
        assert(SDL_SaveFile(HISCORES, file, (size_t)Sizes[i]));
        assert(logs(has_the_roms, HISCORES));
    }
}

/* There's a folder in the file's place. The table is there for as long as the program is. */
static void test_a_save_that_fails_is_logged_and_the_table_lasts_through_a_reset(void)
{
    SDL_RemovePath(HISCORES);
    assert(SDL_CreateDirectory(HISCORES));
    assert(logs(wins_then_resets, "can't save " HISCORES) && Boots == 2);
    int left = 0;
    SDL_free(SDL_GlobDirectory(".", HISCORES "*", 0, &left));
    assert(left == 1); /* the folder alone */
    assert(SDL_RemovePath(HISCORES));
    run_program(has_the_roms);
}

/* F3 at this frame of the power-on test, which writes through the table and the name entry's state,
   then at the next one, until the game has booted. */
static void resets_at_every_frame(void)
{
    if (Frame < Boots) { /* the shell's frames take their time */
        idle();
        return;
    }
    if (Boots <= BOOTED)
        push(false, (press){.key = SDL_SCANCODE_F3});
    else
        expect_table_and_quit("ab");
    shell_line240();
}

/* ...and at none of them, with the shell there all the way. */
static void boots(void)
{
    if (Frame == BOOTED)
        close_window();
    shell_line240();
}

static void test_f3_during_the_power_on_test_leaves_the_table(void)
{
    assert(SDL_SaveFile(HISCORES, table_with("ab"), TABLE_LEN));
    run_program(boots);
    expect_file("ab");
    run_program(resets_at_every_frame);
    assert(Boots == BOOTED + 1);
    expect_file("ab");
}

/* The real game on two machines, each a process of its own: this program is the netplay host, and
   runs itself as the joiner. Each presses what it likes on its own gamepad. */
#define NETPLAY_PORT 47780
#define NETPLAY_ADDRESS "127.0.0.1:47780"
#define SPOILT_AT 801 /* the frame where the first session's joiner has a byte of its own */
#define LEAVE_AT 3500 /* the second session's last, by then in a later round */
#define ROUND_FRAMES 300
static bool Hosting;
static int Session, LastRound;
static bool BothIn;

static void on_one_of_two_machines(void)
{
    static const SDL_GamepadButton Buttons[CONTROLS] = {
        SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
        SDL_GAMEPAD_BUTTON_DPAD_UP,    SDL_GAMEPAD_BUTTON_SOUTH,     SDL_GAMEPAD_BUTTON_EAST};
    static uint32_t rng;
    static long since;
    if (Frame == 1)
        rng = Hosting ? 1 : 2;
    if (Frame % 8 == 0) {
        rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
        for (int i = 0; i < CONTROLS; i++)
            button(Pad, Buttons[i], rng >> i & 1);
    }
    /* the same on both: nobody runs out of lives, and each round's enemies are gone after a
       while */
    if (Frame > 200 && rd16(GAME_ACTIVE)) {
        BothIn |= in(0) && in(1);
        for (int p = 0; p < 2; p++)
            if (in(p))
                wr16(LIVES(p), 9);
        if (LastRound != rd16(ROUND))
            since = Frame;
        LastRound = rd16(ROUND);
        if (Frame - since > ROUND_FRAMES)
            wr16(ENEMIES_GONE, rd16(ENEMY_COUNT));
    }
    if (Frame == 300) { /* the player's would be a desync */
        assert(memcmp(mem + HISCORE_TABLE, table_with(NULL), TABLE_LEN) == 0);
        assert(rd16(EPISODE) == Session); /* the netplay host's */
    }
    if (Session == 1 && Frame == SPOILT_AT && !Hosting)
        mem[HISCORE_TABLE + 500] ^= 1;
    if (Session == 2 && Frame == LEAVE_AT && Hosting) {
        wr16(HISCORE_STEP, 3); /* as if a name were being typed: it isn't saved */
        push(false, Open);
        push_pick(false, 2);
    }
    shell_line240();
}

/* A local game's: over at the same frame on neither machine. */
static void on_its_own(void)
{
    if (Frame == (Hosting ? 300 : 500)) {
        assert(rd16(EPISODE) == (Hosting ? 1 : 2));
        expect_table_and_quit("ab");
    }
    shell_line240();
}

/* The launch screen and the game, as main has them. How it ends. */
static int launch_and_play(void (*frontend)(void))
{
    LastRound = 0;
    BothIn = false;
    switch (setjmp(ShellExit)) {
    case 0:
        host_init(&Rs, shell_launch());
        Frontend = frontend;
        host_run(LEAVE_AT + 1000);
        return 0;
    case SHELL_LAUNCH:
        return SHELL_LAUNCH;
    }
    SDL_FlushEvent(SDL_EVENT_POLL_SENTINEL); /* as in run_program */
    return SHELL_QUIT;
}

/* The second session's, in episode 2. For SDL_free, and frame 1 is at *text. */
static char *logged_inputs(const char *file, const char **text)
{
    static const char Last[] = "EpisodeBySwitch\n";
    char *log = SDL_LoadFile(file, NULL);
    assert(log && strstr(log, "\ndsw B8EF\n") && (*text = strstr(log, Last)));
    *text += strlen(Last);
    return log;
}

/* The first session ends as a desync, both play by themselves, and then there's a second one, with
   packets lost, from a different past on each machine, until the netplay host leaves. That
   one is from the launch screen's forms. The episode that's set is always another one on each
   machine: a session has the netplay host's, 1 and then 2, and the local game its own machine's.
   Only that one has the saved high scores. */
static void play_netplay(const char *self, bool hosts)
{
    const char *file = hosts ? "test_netplay.txt" : "test_join.txt",
               *settings = hosts ? "episode = 1" : "episode = 2";
    SDL_Process *joiner = NULL;
    config c;
    Hosting = hosts;
    if (hosts)
        assert(SDL_SaveFile(HISCORES, table_with("ab"), TABLE_LEN));
    assert(SDL_SaveFile(file, settings, strlen(settings)));
    as_played(true);
    shell_config(file);
    reopen("dummy", "0.1"); /* ten times as fast */
    SDL_SetRenderVSync(SDL_GetRenderer(SDL_GetWindows(NULL)[0]), 0);
    Pad = plug_in();
    for (Session = 1; Session <= 2; Session++) {
        SDL_setenv_unsafe("RODLAND_NET_DROP", Session == 2 ? "20" : "0", 1);
        if (Session == 1) /* as the flags do */
            hosts ? shell_net_host(NETPLAY_PORT, 3) : shell_net_join(NETPLAY_ADDRESS);
        else if (hosts) {
            push_host("47780", 3);
            push(false, Pick);
        } else {
            SDL_Delay(1000); /* until the netplay host is there again */
            push_join("", "");
            paste(NETPLAY_ADDRESS, SDL_KMOD_LCTRL);
            push(false, (press){.key = SDL_SCANCODE_RETURN});
        }
        if (hosts && Session == 1)
            assert((joiner = SDL_CreateProcess((const char *[]){self, "join", NULL}, false)));
        int how = launch_and_play(on_one_of_two_machines);
        SDL_Log("%s: session %d ended at frame %ld, round %d", hosts ? "host" : "join", Session,
                Frame, LastRound);
        assert(BothIn && how == SHELL_LAUNCH);
        if (Session == 1) {
            assert(Frame > SPOILT_AT && Frame <= SPOILT_AT + 60);
            push_pick(false, 0); /* PLAY, under the reason */
            assert(launch_and_play(on_its_own) == SHELL_QUIT);
            change_episode();
        } else
            assert(LastRound >= 2);
    }
    config_load(file, &c);
    assert(c.episode == (hosts ? 2 : 1));
    shell_close();
    if (!hosts)
        return;
    int status = -1;
    assert(SDL_WaitProcess(joiner, true, &status) && status == 0);
    expect_file("ab");
    const char *a, *b;
    char *host_log = logged_inputs("net-host.log", &a),
         *join_log = logged_inputs("net-join.log", &b);
    size_t n = SDL_min(strlen(a), strlen(b)); /* the last few frames can be on one of them alone */
    assert(n >= 15 * (LEAVE_AT - 10) && memcmp(a, b, n) == 0);
    SDL_free(host_log);
    SDL_free(join_log);
}

static void test_the_config_round_trips(void)
{
    static const char File[] = "test_config.txt";
    config c, back;
    SDL_RemovePath(File);
    config_load(File, &c);
    assert(same(&c, &ConfigDefaults));
    assert(config_save(File, &c));
    config_load(File, &back);
    assert(same(&back, &ConfigDefaults));

    static char *const Dirs[] = {"/roms/Rod-Land #1 = a", "C:\\Spiele\\Rod-Länd"};
    for (int i = 0; i < 2; i++) {
        c.rom = Dirs[i];
        assert(config_save(File, &c));
        config_load(File, &back);
        assert(same(&c, &back));
        SDL_free(back.rom);
    }
    c.fullscreen = true;
    c.volume = 0;
    c.audio_frames = 10;
    c.episode = 2;
    c.button[1][LEFT] = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
    c.button[0][BUTTON2] = SDL_GAMEPAD_BUTTON_INVALID;
    /* every key it takes, = and # among them */
    int keys = 0;
    for (int k = 1; k < SDL_SCANCODE_COUNT; k++)
        if (config_key_ok((SDL_Scancode)k)) {
            c.key[k % 2][k % CONTROLS] = (SDL_Scancode)k;
            assert(config_save(File, &c));
            config_load(File, &back);
            assert(same(&c, &back));
            SDL_free(back.rom);
            keys++;
        }
    assert(keys > 100);
}

static void test_a_bad_config_line_is_skipped_and_logged(void)
{
    static const char File[] = "test_config.txt";
    static const char Edited[] = "\xEF\xBB\xBF# rom = /not/this\r\n" /* a BOM, as Notepad may add */
                                 "\r\n"
                                 "  rom=/this one \r\n"
                                 "romance = no\n" /* line 4 */
                                 "fullscreen\n"
                                 "fullscreen = maybe\n"
                                 "p1_key_button1 = Nonesuch\n"
                                 "p1_key_button2 = Escape\n" /* the menu's */
                                 "p1_pad_button1 = dpup\n"   /* always moves */
                                 "p1_pad_button2 = guide\n"
                                 "rom =\n"
                                 "volume = 101\n"
                                 "volume = 5O\n"
                                 "volume =\n"
                                 "audio_frames = 0\n"    /* line 15 */
                                 "p1_key_start = none\n" /* from when START was a control */
                                 "p1_pad_start = start\n"
                                 "p2_key_start = 2\n"
                                 "p2_pad_start = start\n"
                                 "episode = 0\n"
                                 "episode = 3\n"
                                 "episode = two\n" /* line 22 */
                                 "episode = 2\n"
                                 "volume = 35\n"
                                 "p2_key_button2 = space\n"
                                 "p2_pad_button2 = none";
    assert(SDL_SaveFile(File, Edited, sizeof Edited - 1));
    SDL_LogOutputFunction log;
    void *userdata;
    SDL_GetLogOutputFunction(&log, &userdata);
    SDL_SetLogOutputFunction(keep_log, NULL);
    config c, want = ConfigDefaults;
    config_load(File, &c);
    SDL_SetLogOutputFunction(log, userdata);

    want.rom = "/this one";
    want.volume = 35;
    want.episode = 2;
    want.key[1][BUTTON2] = SDL_SCANCODE_SPACE;
    want.button[1][BUTTON2] = SDL_GAMEPAD_BUTTON_INVALID;
    assert(same(&c, &want));
    SDL_free(c.rom);
    for (int line = 1; line <= 26; line++) {
        char text[16];
        SDL_snprintf(text, sizeof text, "line %d:", line);
        assert(!!strstr(Logged, text) == (line >= 4 && line <= 22));
    }
}

int main(int argc, char **argv)
{
    if (argc > 1) { /* the tests that need the user's romset: data, hiscores, host or join */
        char err[1024];
        const char *dir = SDL_getenv("RODLAND_ROMSET");
        if (!dir)
            return 77;
        assert(romset_load(dir, &Rs, err, sizeof err));
        if (strcmp(argv[1], "hiscores") == 0) {
            test_without_a_file_the_table_is_the_roms();
            test_a_file_of_another_size_is_ignored_and_logged();
            test_a_save_that_fails_is_logged_and_the_table_lasts_through_a_reset();
            test_f3_during_the_power_on_test_leaves_the_table();
            test_a_score_is_there_after_a_reset_and_after_quitting();
            test_leaving_during_the_name_entry_keeps_the_letters_so_far();
            return 0;
        }
        if (strcmp(argv[1], "data") != 0) {
            play_netplay(argv[0], strcmp(argv[1], "host") == 0);
            return 0;
        }
        test_reset_boots_the_game_again();
        SDL_RemovePath(HISCORES);
        test_button_1_starts_joins_and_continues();
        test_button_2_hurries_the_countdown_to_game_over();
        return 0;
    }
    make_rom();
    headless("none"); /* there isn't one */
    SDL_RemovePath("test_shell.txt");
    shell_config("test_shell.txt");
    assert(shell_open(&Rs));
    test_pads_play();
    test_a_waiting_pad_takes_the_free_player();
    test_the_stick_moves_past_its_dead_zone();
    test_the_keyboard_is_player_2();
    test_a_pad_and_the_keyboard_are_two_players();
    test_opposite_directions_are_neither();
    test_f3_resets_and_closing_quits();
    test_the_menu_pauses_the_game();
    test_the_main_list_works_from_either_device();
    test_the_other_keys_that_pick();
    test_a_button_held_from_the_menu_waits_for_its_release();
    test_the_pages_are_laid_out();
    test_the_menu_is_in_the_games_font();
    test_back_goes_to_the_line_you_left();
    test_values_are_in_brackets();
    test_the_launch_screens_list_works_from_either_device();
    test_the_launch_screen_is_on_black();
    test_back_goes_to_the_launch_screens_list();
    test_the_netplay_forms_are_laid_out();
    test_hints_stand_under_the_forms();
    test_back_finds_its_way_from_the_netplay_pages();
    test_a_field_takes_what_it_can_hold();
    test_a_field_takes_a_paste();
    test_a_long_address_shows_its_end();
    test_text_is_only_for_the_fields();
    test_f3_and_losing_focus_do_nothing_on_the_launch_screen();
    test_fullscreen_keys_work_on_the_launch_screen();
    test_the_episode_is_an_option_on_the_launch_screen();
    test_the_episode_is_still_set_at_the_next_start();
    test_settings_from_the_launch_screen_hold();
    test_a_button_held_from_play_waits_for_its_release();
    test_remapping_keys();
    test_remapping_buttons();
    test_every_control_can_be_set();
    test_a_label_the_font_lacks_characters_for();
    test_the_longest_labels_fit();
    test_fullscreen_is_saved();
    test_a_network_game_has_both_players_inputs();
    test_a_network_game_plays_the_netplay_hosts_episode();
    test_every_device_drives_this_machines_player();
    test_a_late_input_stalls_the_game_and_the_events_still_run();
    test_nothing_pauses_or_resets_a_network_game();
    test_a_network_game_goes_on_behind_its_menu();
    test_the_network_games_menu_works_from_either_device();
    test_the_menu_works_while_a_network_game_is_stalled();
    test_a_button_held_from_the_network_games_menu_waits_for_its_release();
    test_a_button_held_from_the_waiting_page_waits_for_its_release();
    test_waiting_is_a_page_of_the_launch_screen();
    test_the_launch_screen_says_why_there_is_no_network_game();
    test_a_form_hosts_a_game();
    test_a_form_joins_a_game();
    test_a_form_that_cannot_be_right_starts_nothing();
    test_a_failed_connection_comes_back_to_its_form();
    test_back_from_waiting_goes_to_the_form();
    test_the_forms_do_not_say_why_the_last_game_ended();
    test_another_build_is_turned_away();
    test_other_ram_ends_the_session_with_the_frame();
    test_closing_the_window_tells_the_other_player();
    test_a_session_leaves_an_input_log();
    test_a_frame_takes_its_time();
    test_the_config_round_trips();
    test_a_bad_config_line_is_skipped_and_logged();
    test_the_chips_are_mixed_as_on_the_board();
    test_the_volume_is_heard_and_saved();
    test_the_audio_device_paces_the_game();
    test_a_stuck_audio_device_doesnt_stop_the_game();
    return 0;
}

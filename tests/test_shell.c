/* The shell, headless: SDL's dummy video and virtual gamepads. */
#undef NDEBUG /* the checks must run in every build type (ADR 0006) */
#include <assert.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "hybrid.h"
#include "mem.h"
#include "shell.h"

static romset Rs;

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
   BUTTON1, BUTTON2 from bit 0; START1 and START2 in SYSTEM's bits 0 and 1. */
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
        {SDL_GAMEPAD_BUTTON_SOUTH, 0xEF},      {SDL_GAMEPAD_BUTTON_EAST, 0xDF},
        {SDL_GAMEPAD_BUTTON_BACK, 0xFF}, /* no coins: it does nothing */
    };
    for (int i = 0; i < (int)SDL_arraysize(Buttons); i++) {
        button(a, Buttons[i].button, true);
        expect(0xFFFF, Buttons[i].port, 0xFF);
        button(a, Buttons[i].button, false);
        button(b, Buttons[i].button, true);
        expect(0xFFFF, 0xFF, Buttons[i].port);
        button(b, Buttons[i].button, false);
    }
    button(a, SDL_GAMEPAD_BUTTON_START, true);
    expect(0xFFFE, 0xFF, 0xFF);
    button(b, SDL_GAMEPAD_BUTTON_START, true);
    expect(0xFFFC, 0xFF, 0xFF);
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

static void test_the_keyboard_is_player_1(void)
{
    static const struct {
        SDL_Scancode key;
        unsigned system, port;
    } Keys[] = {
        {SDL_SCANCODE_RIGHT, 0xFFFF, 0xFE},
        {SDL_SCANCODE_LEFT, 0xFFFF, 0xFD},
        {SDL_SCANCODE_UP, 0xFFFF, 0xF7},
        {SDL_SCANCODE_DOWN, 0xFFFF, 0xFB},
        {SDL_SCANCODE_Z, 0xFFFF, 0xEF},
        {SDL_SCANCODE_X, 0xFFFF, 0xDF},
        {SDL_SCANCODE_1, 0xFFFE, 0xFF},
        {SDL_SCANCODE_2, 0xFFFD, 0xFF},
        /* MAME's coins, service coin and service switch: not here */
        {SDL_SCANCODE_5, 0xFFFF, 0xFF},
        {SDL_SCANCODE_6, 0xFFFF, 0xFF},
        {SDL_SCANCODE_9, 0xFFFF, 0xFF},
        {SDL_SCANCODE_F2, 0xFFFF, 0xFF},
    };
    for (int i = 0; i < (int)SDL_arraysize(Keys); i++) {
        key(Keys[i].key, true);
        expect(Keys[i].system, Keys[i].port, 0xFF);
        key(Keys[i].key, false);
    }
}

static void test_opposite_directions_are_neither(void)
{
    SDL_Joystick *a = plug_in();
    key(SDL_SCANCODE_LEFT, true);
    button(a, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
    button(a, SDL_GAMEPAD_BUTTON_DPAD_UP, true);
    expect(0xFFFF, 0xF7, 0xFF);
    key(SDL_SCANCODE_DOWN, true);
    expect(0xFFFF, 0xFF, 0xFF);
    key(SDL_SCANCODE_LEFT, false);
    key(SDL_SCANCODE_DOWN, false);
    unplug(a);
}

static void test_a_waiting_pad_takes_the_free_player(void)
{
    SDL_Joystick *a = plug_in(), *b = plug_in(), *c = plug_in();
    button(b, SDL_GAMEPAD_BUTTON_SOUTH, true);
    button(c, SDL_GAMEPAD_BUTTON_EAST, true);
    expect(0xFFFF, 0xFF, 0xEF);
    unplug(a);
    expect(0xFFFF, 0xDF, 0xEF); /* c is player 1, b stays player 2 */
    unplug(b);
    unplug(c);
    expect(0xFFFF, 0xFF, 0xFF);
}

/* Which way line 240 leaves the game: 0 if it returns to it. */
static int leaves_by(SDL_Event e)
{
    assert(SDL_PushEvent(&e));
    switch (setjmp(ShellExit)) {
    case 0:
        shell_line240();
        return 0;
    case SHELL_RESET:
        return SHELL_RESET;
    default:
        return SHELL_QUIT;
    }
}

static void test_f3_resets_and_closing_quits(void)
{
    SDL_Event f3 = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_F3, .down = true}};
    assert(leaves_by(f3) == SHELL_RESET);
    f3.key.repeat = true; /* held: one reset, not one a frame */
    assert(leaves_by(f3) == 0);
    SDL_Event esc = {
        .key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_ESCAPE, .down = true}};
    assert(leaves_by(esc) == 0);
    assert(leaves_by((SDL_Event){.type = SDL_EVENT_QUIT}) == SHELL_QUIT);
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
    hybrid_init(Rs.main, sizeof Rs.main, 0xB8FF);
    hybrid_run(1000);
    memcpy(fresh, mem, MEM_SIZE);
    hybrid_init(Rs.main, sizeof Rs.main, 0xB8FF);
    hybrid_run(3000);
    assert(memcmp(mem, fresh, MEM_SIZE) != 0);
    memcpy(before, mem, MEM_SIZE);
    hybrid_reset();
    assert(memcmp(mem, before, MEM_SIZE) == 0);
    hybrid_run(1000);
    int differ = 0;
    for (uint32_t a = 0; a < MEM_SIZE; a++)
        if (mem[a] != fresh[a]) {
            SDL_Log("$%06X: %02X, from power-on %02X", (unsigned)a, mem[a], fresh[a]);
            differ++;
        }
    assert(!differ);
}

static void test_the_config_keeps_the_roms_path(void)
{
    static const char File[] = "test_config.txt";
    SDL_RemovePath(File);
    assert(!config_rom(File));
    static const char *const Dirs[] = {"/roms/Rod-Land (World) #1 = a", "C:\\Spiele\\Rod-Länd"};
    for (int i = 0; i < 2; i++) {
        assert(config_save_rom(File, Dirs[i]));
        char *dir = config_rom(File);
        assert(dir && strcmp(dir, Dirs[i]) == 0);
        SDL_free(dir);
    }
    static const char Edited[] = "# rom = /not/this\r\nromance = no\r\n  rom=/this one \r\nx = y";
    assert(SDL_SaveFile(File, Edited, sizeof Edited - 1));
    char *dir = config_rom(File);
    assert(dir && strcmp(dir, "/this one") == 0);
    SDL_free(dir);
}

int main(int argc, char **argv)
{
    (void)argv;
    if (argc > 1) { /* "data": the test that needs the user's romset */
        char err[1024];
        const char *dir = SDL_getenv("RODLAND_ROMSET");
        if (!dir)
            return 77;
        assert(romset_load(dir, &Rs, err, sizeof err));
        test_reset_boots_the_game_again();
        return 0;
    }
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    /* the virtual pads alone, not the developer's own */
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0x1234/0x5678");
    assert(shell_open(&Rs));
    test_pads_play();
    test_a_waiting_pad_takes_the_free_player();
    test_the_stick_moves_past_its_dead_zone();
    test_the_keyboard_is_player_1();
    test_opposite_directions_are_neither();
    test_f3_resets_and_closing_quits();
    test_a_frame_takes_its_time();
    test_the_config_keeps_the_roms_path();
    shell_close();
    return 0;
}

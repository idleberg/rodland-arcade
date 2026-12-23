/* The shell (ADR 0012), on SDL3. */
#include "shell.h"

#include <SDL3/SDL.h>

#include "mem.h"
#include "video.h"

#define DEAD_ZONE 16384 /* of 32767: how far the left stick goes before it's a direction */
#define FRAME_NS (106778 * SDL_NS_PER_SECOND / 6000000) /* 56.19 Hz (ADR 0013) */
#define START 6 /* its bit in held(), above the port's six */

jmp_buf ShellExit;

static const romset *Rs;
static SDL_Window *Window;
static SDL_Renderer *Renderer;
static SDL_Texture *Screen;
static SDL_Gamepad *Pads[2]; /* each player's, or NULL */
static Uint64 Due;           /* when the frame now running should have ended */

bool shell_open(const romset *rs)
{
    Rs = rs;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD) ||
        !SDL_CreateWindowAndRenderer("Rod-Land", 3 * SCREEN_W, 3 * SCREEN_H,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &Window,
                                     &Renderer) ||
        !SDL_SetWindowMinimumSize(Window, SCREEN_W, SCREEN_H) ||
        !SDL_SetRenderLogicalPresentation(Renderer, SCREEN_W, SCREEN_H,
                                          SDL_LOGICAL_PRESENTATION_INTEGER_SCALE) ||
        !(Screen = SDL_CreateTexture(Renderer, SDL_PIXELFORMAT_XRGB8888,
                                     SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H)) ||
        !SDL_SetTextureScaleMode(Screen, SDL_SCALEMODE_NEAREST)) {
        SDL_Log("rodland: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderVSync(Renderer, 1); /* a renderer without it still plays */
    return true;
}

void shell_close(void) { SDL_Quit(); }

static void show(void)
{
    static uint32_t px[SCREEN_H][SCREEN_W];
    /* a frame behind, VSync is the brake: a display under 56 Hz. Drop one. */
    if (SDL_GetTicksNS() >= Due + FRAME_NS) {
        video_frame(Rs, NULL);
        return;
    }
    video_frame(Rs, px);
    SDL_UpdateTexture(Screen, NULL, px, sizeof px[0]);
    SDL_RenderClear(Renderer);
    SDL_RenderTexture(Renderer, Screen, NULL, NULL);
    SDL_RenderPresent(Renderer);
}

/* SDL's timer, until the audio device takes over (ticket 20). */
static void pace(void)
{
    Uint64 now = SDL_GetTicksNS();
    Due += FRAME_NS;
    if (now < Due)
        SDL_DelayPrecise(Due - now);
    else if (now > Due + 5 * FRAME_NS)
        Due = now; /* it stood still, as when the window is dragged: don't rush to catch up */
}

/* Unplugged pads give up their player, and the others take what's free, in
   the order they connected. */
static void seat_pads(void)
{
    for (int p = 0; p < 2; p++)
        if (Pads[p] && !SDL_GamepadConnected(Pads[p])) {
            SDL_CloseGamepad(Pads[p]);
            Pads[p] = NULL;
        }
    int n = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&n);
    for (int i = 0; i < n; i++)
        for (int p = 0; p < 2 && !SDL_GetGamepadFromID(ids[i]); p++)
            if (!Pads[p])
                Pads[p] = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
}

static void events(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e))
        switch (e.type) {
        case SDL_EVENT_GAMEPAD_ADDED:
        case SDL_EVENT_GAMEPAD_REMOVED:
            seat_pads();
            break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat)
                break;
            if (e.key.scancode == SDL_SCANCODE_F3)
                longjmp(ShellExit, SHELL_RESET);
            if (e.key.scancode == SDL_SCANCODE_F11 ||
                (e.key.scancode == SDL_SCANCODE_RETURN && e.key.mod & SDL_KMOD_ALT))
                SDL_SetWindowFullscreen(Window,
                                        !(SDL_GetWindowFlags(Window) & SDL_WINDOW_FULLSCREEN));
            break;
        case SDL_EVENT_QUIT:
            longjmp(ShellExit, SHELL_QUIT);
        }
}

/* What player p holds, on any device, as the port's bits, active high:
   right, left, down, up, BUTTON1, BUTTON2, and START on top. */
static unsigned held(int p)
{
    static const SDL_GamepadButton Button[START + 1] = {
        SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
        SDL_GAMEPAD_BUTTON_DPAD_UP,    SDL_GAMEPAD_BUTTON_SOUTH,     SDL_GAMEPAD_BUTTON_EAST,
        SDL_GAMEPAD_BUTTON_START,
    };
    static const SDL_Scancode Key[2][START + 1] = {
        {SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT, SDL_SCANCODE_DOWN, SDL_SCANCODE_UP, SDL_SCANCODE_Z,
         SDL_SCANCODE_X, SDL_SCANCODE_1},
        {[START] = SDL_SCANCODE_2}, /* player 2 has no other keys */
    };
    const bool *keys = SDL_GetKeyboardState(NULL);
    unsigned bits = 0;
    for (int i = 0; i <= START; i++)
        if (keys[Key[p][i]] || (Pads[p] && SDL_GetGamepadButton(Pads[p], Button[i])))
            bits |= 1u << i;
    if (Pads[p]) {
        int x = SDL_GetGamepadAxis(Pads[p], SDL_GAMEPAD_AXIS_LEFTX);
        int y = SDL_GetGamepadAxis(Pads[p], SDL_GAMEPAD_AXIS_LEFTY);
        bits |=
            (x > DEAD_ZONE) | (x < -DEAD_ZONE) << 1 | (y > DEAD_ZONE) << 2 | (y < -DEAD_ZONE) << 3;
    }
    /* opposite directions are neither */
    if ((bits & 3) == 3)
        bits &= ~3u;
    if ((bits & 12) == 12)
        bits &= ~12u;
    return bits;
}

static void inputs(void)
{
    unsigned p1 = held(0), p2 = held(1);
    wr16(IO_SYSTEM, (uint16_t)~(p1 >> START | p2 >> START << 1));
    wr16(IO_P1, (uint16_t)~(p1 & 0x3F));
    wr16(IO_P2, (uint16_t)~(p2 & 0x3F));
}

void shell_line240(void)
{
    show();
    pace(); /* before the inputs, so the next frame has the latest */
    events();
    inputs();
}

/* The text without the spaces around it, in place. */
static char *trim(char *s)
{
    while (SDL_isspace(*s))
        s++;
    char *end = s + SDL_strlen(s);
    while (end > s && SDL_isspace(end[-1]))
        end--;
    *end = 0;
    return s;
}

char *config_rom(const char *file)
{
    char *text = SDL_LoadFile(file, NULL), *dir = NULL, *next;
    for (char *line = text; line && !dir; line = next) {
        if ((next = SDL_strchr(line, '\n')))
            *next++ = 0;
        char *value = SDL_strchr(line, '=');
        if (!value)
            continue;
        *value++ = 0;
        if (SDL_strcmp(trim(line), "rom") == 0 && *(value = trim(value)))
            dir = SDL_strdup(value);
    }
    SDL_free(text);
    return dir;
}

bool config_save_rom(const char *file, const char *dir)
{
    char *text;
    int len = SDL_asprintf(&text, "rom = %s\n", dir);
    bool ok = len >= 0 && SDL_SaveFile(file, text, (size_t)len);
    if (len >= 0)
        SDL_free(text);
    return ok;
}

static void box(SDL_MessageBoxFlags kind, const char *text)
{
    SDL_ShowSimpleMessageBox(kind, "Rod-Land needs the game's ROM", text, NULL);
}

static SDL_AtomicInt Answered; /* the folder dialog's answer is in Chosen */
static char *Chosen;

/* From any thread. */
static void SDLCALL folder_chosen(void *userdata, const char *const *dirs, int filter)
{
    (void)userdata, (void)filter;
    if (!dirs)
        SDL_Log("rodland: no folder dialog, so give the ROM's folder on the command line: %s",
                SDL_GetError());
    Chosen = dirs && *dirs ? SDL_strdup(*dirs) : NULL;
    SDL_SetAtomicInt(&Answered, 1);
}

/* The folder the player picks, for SDL_free, or NULL if they cancel. */
static char *choose(void)
{
    SDL_Event e;
    SDL_SetAtomicInt(&Answered, 0);
    SDL_ShowOpenFolderDialog(folder_chosen, NULL, NULL, NULL, false);
    while (!SDL_GetAtomicInt(&Answered)) /* it needs the events pumped */
        if (SDL_WaitEventTimeout(&e, 50) && e.type == SDL_EVENT_QUIT)
            return NULL;
    return Chosen;
}

bool shell_rom(const char *dir, romset *rs)
{
    SDL_SetAppMetadata("Rod-Land", NULL, NULL);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("rodland: %s", SDL_GetError());
        return false;
    }
    char *pref = SDL_GetPrefPath("", "rodland-arcade"), *config = NULL;
    if (pref)
        SDL_asprintf(&config, "%sconfig.txt", pref);
    SDL_free(pref);

    if (!dir)
        dir = SDL_getenv("RODLAND_ROMSET");
    char *from = dir && *dir ? SDL_strdup(dir) : config_rom(config);
    bool picked = !from, ok = false;
    if (picked) {
        box(SDL_MESSAGEBOX_INFORMATION, "Choose the folder that holds the ROM files.");
        from = choose();
    }
    char err[1024], *text;
    while (from && !(ok = romset_load(from, rs, err, sizeof err))) {
        if (SDL_asprintf(&text, "That folder doesn't hold the Rod-Land ROM: %s", err) >= 0) {
            box(SDL_MESSAGEBOX_ERROR, text);
            SDL_free(text);
        }
        SDL_free(from);
        from = choose();
        picked = true;
    }
    if (ok && picked && !config_save_rom(config, from))
        SDL_Log("rodland: can't save the ROM's folder: %s", SDL_GetError());
    SDL_free(from);
    SDL_free(config);
    return ok;
}

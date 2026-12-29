/* The shell (ADR 0012), on SDL3. */
#include "shell.h"

#include <SDL3/SDL.h>

#include "audio.h"
#include "config.h"
#include "game.h"
#include "host.h"
#include "mem.h"
#include "net.h"
#include "video.h"

#define DSW 0xB8FF       /* MAME's defaults, but free play */
#define DSW_EPISODE 0x10 /* on for episode 1 */
#define DEAD_ZONE 16384  /* of 32767: how far the left stick goes before it's a direction */
#define FRAME_NS (106778 * SDL_NS_PER_SECOND / 6000000) /* 56.19 Hz (ADR 0013) */
/* RODLAND_VERSION is what two machines have to have in common. Its end tells builds with other
   pacing options apart, so none of it may be cut off.
   ponytail: builds that aren't releases are all version 0, so only the desync check tells two
   commits apart. Add the commit's hash if that gets in the way. */
SDL_COMPILE_TIME_ASSERT(version, sizeof RODLAND_VERSION <= NET_BUILD_LEN);
/* The work RAM two network games compare: what's after it holds the hybrid's dead stack, with
   registers from whatever ran before. */
#define HASHED_LEN (0x0F7E00u - WORK_RAM)

jmp_buf ShellExit;

static const romset *Rs;
static char *Folder; /* the settings', with its separator, or "" */
static char *ConfigFile;
static char *HiscoresFile; /* the high-score table, as it is in RAM */
static config Config;
static SDL_Window *Window;
static SDL_Renderer *Renderer;
static SDL_Texture *Screen;
static SDL_Texture *Font;     /* a line of ASCII in each colour */
static SDL_Gamepad *Pads[2];  /* each player's, or NULL */
static Uint64 Due;            /* when the frame now running should have ended */
static net *Net;              /* the network game (ADR 0014), or NULL */
static bool Joining;          /* it's as the joiner */
static SDL_IOStream *NetLog;  /* its inputs */
static char Why[NET_ERR_LEN]; /* why there's none, or none any more, for the launch screen */
static bool NetMenu;          /* the menu is open in the network game, which goes on */
static bool Redraw;           /* what the window shows has changed since it was drawn */

/* This boot has filled the high-score table, and it's the player's. Before that, what's there is
   the last game's or the power-on test's pattern, and a network game's isn't the player's. */
static bool HasTable;
static bool Naming;                        /* the name entry was on at the last line 240 */
static uint8_t Unsaved[HISCORE_TABLE_LEN]; /* the table that the file couldn't take... */
static bool HasUnsaved;                    /* ...if there's one */

/* The saved table over the ROM's. A network game keeps the ROM's: the table is in the RAM that the
   two machines compare. */
static void load_hiscores(void)
{
    if (Net)
        return;
    HasTable = true;
    if (HasUnsaved) {
        SDL_memcpy(mem + HISCORE_TABLE, Unsaved, sizeof Unsaved);
        return;
    }
    size_t size;
    void *saved = SDL_LoadFile(HiscoresFile, &size);
    if (saved && size == HISCORE_TABLE_LEN)
        SDL_memcpy(mem + HISCORE_TABLE, saved, size);
    else if (SDL_GetPathInfo(HiscoresFile, NULL))
        SDL_Log("rodland: %s: ignored, as it isn't a file of %d bytes that can be read",
                HiscoresFile, HISCORE_TABLE_LEN);
    SDL_free(saved);
}

/* Into a file of its own first, so that one that's cut short leaves the last one whole. */
static void save_hiscores(void)
{
    char *part = NULL;
    SDL_asprintf(&part, "%s.part", HiscoresFile);
    SDL_IOStream *io = SDL_IOFromFile(part, "wb");
    bool ok = io && SDL_WriteIO(io, mem + HISCORE_TABLE, HISCORE_TABLE_LEN) == HISCORE_TABLE_LEN &&
              SDL_FlushIO(io);
    ok = SDL_CloseIO(io) && ok;
    HasUnsaved = !ok || !SDL_RenamePath(part, HiscoresFile);
    if (HasUnsaved) {
        SDL_Log("rodland: can't save %s: %s", HiscoresFile, SDL_GetError());
        SDL_memcpy(Unsaved, mem + HISCORE_TABLE, sizeof Unsaved);
        SDL_RemovePath(part);
    }
    SDL_free(part);
}

/* Saves the table as the name entry ends. While an entry is being put in, the table can be half
   moved down, but the name entry isn't on yet then. */
static void watch_hiscores(void)
{
    bool on = HasTable && rd16(HISCORE_STEP);
    if (Naming && !on)
        save_hiscores();
    Naming = on;
}

/* Out of the game, to main. A name that's being typed is kept as far as it is. */
static SDL_NORETURN void leave(int how)
{
    if (Naming)
        save_hiscores();
    HasTable = Naming = false;
    longjmp(ShellExit, how);
}

void shell_config(const char *file)
{
    SDL_SetAppMetadata("Rod-Land", NULL, NULL);
    char *pref = file ? NULL : SDL_GetPrefPath("", "rodland-arcade");
    if (file || pref) /* with neither, the defaults hold and saving fails */
        SDL_asprintf(&ConfigFile, "%s%s", pref ? pref : "", file ? file : "config.txt");
    SDL_free(Folder);
    Folder = pref ? pref : SDL_strdup("");
    config_load(ConfigFile, &Config);
    SDL_asprintf(&HiscoresFile, "%shiscores.dat", Folder);
    HiscoresFilled = load_hiscores;
    HasTable = Naming = HasUnsaved = false;
}

static void save_config(void)
{
    if (!config_save(ConfigFile, &Config))
        SDL_Log("rodland: can't save %s: %s", ConfigFile, SDL_GetError());
}

/* Layer 3's colours: the two that the start screen's PUSH 1P OR 2P BUTTON blinks between, and
   white to blue-grey. */
enum { GREEN, PINK, GREY, COLOURS };

static bool load_font(void)
{
    uint32_t px[8][8];
    Font = SDL_CreateTexture(Renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 8 * 128,
                             8 * COLOURS);
    if (!Font)
        return false;
    for (int colour = 0; colour < COLOURS; colour++)
        for (int c = 0; c < 128; c++) {
            video_glyph(Rs, (unsigned)c, (unsigned)colour, px);
            SDL_UpdateTexture(Font, &(SDL_Rect){8 * c, 8 * colour, 8, 8}, px, sizeof px[0]);
        }
    return SDL_SetTextureScaleMode(Font, SDL_SCALEMODE_NEAREST);
}

bool shell_open(const romset *rs)
{
    Rs = rs;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD) ||
        !SDL_CreateWindowAndRenderer("Rod-Land", 3 * SCREEN_W, 3 * SCREEN_H,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                                         (Config.fullscreen ? SDL_WINDOW_FULLSCREEN : 0),
                                     &Window, &Renderer) ||
        !SDL_SetWindowMinimumSize(Window, SCREEN_W, SCREEN_H) ||
        !SDL_SetRenderLogicalPresentation(Renderer, SCREEN_W, SCREEN_H,
                                          SDL_LOGICAL_PRESENTATION_INTEGER_SCALE) ||
        !(Screen = SDL_CreateTexture(Renderer, SDL_PIXELFORMAT_XRGB8888,
                                     SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H)) ||
        !SDL_SetTextureScaleMode(Screen, SDL_SCALEMODE_NEAREST) || !load_font()) {
        SDL_Log("rodland: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderVSync(Renderer, 1); /* a renderer without it still plays */
    audio_open(Config.audio_frames);
    audio_volume(Config.volume);
    Due = SDL_GetTicksNS();
    return true;
}

/* Out of the network game, if there's one. The other machine hears of it. */
static void net_end(void)
{
    if (!Net)
        return;
    const char *why = net_stopped(Net);
    if (why) {
        SDL_strlcpy(Why, why, sizeof Why);
        SDL_Log("rodland: netplay: %s", why);
    }
    net_close(Net);
    Net = NULL;
    NetMenu = false;
    SDL_CloseIO(NetLog);
    NetLog = NULL;
}

void shell_close(void)
{
    net_end();
    SDL_Quit();
}

/* The game's last picture, not yet presented. */
static void picture(void)
{
    SDL_SetRenderDrawColor(Renderer, 0, 0, 0, 255);
    SDL_RenderClear(Renderer);
    SDL_RenderTexture(Renderer, Screen, NULL, NULL);
}

static void draw_menu(void);

/* The last picture, with the network game's menu over it if that's open. */
static void present(void)
{
    Redraw = false;
    if (NetMenu) {
        draw_menu();
        return;
    }
    picture();
    SDL_RenderPresent(Renderer);
}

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
    present();
}

/* The audio device is the clock, or without one, SDL's timer (ADR 0013). */
static void pace(void)
{
    int audio = audio_wait();
    Uint64 now = SDL_GetTicksNS();
    Due += FRAME_NS;
    if (audio == AUDIO_NONE && now < Due)
        SDL_DelayPrecise(Due - now);
    else if (audio == AUDIO_WAITED || now > Due + 5 * FRAME_NS)
        Due = now; /* the device's time, or it stood still, as when the window is dragged: don't
                      rush to catch up */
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

static void toggle_fullscreen(void)
{
    SDL_SetWindowFullscreen(Window, !(SDL_GetWindowFlags(Window) & SDL_WINDOW_FULLSCREEN));
}

/* What works the same in the game and in the menu. True if that's all it's for. */
static bool shell_event(const SDL_Event *e)
{
    switch (e->type) {
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
        seat_pads();
        return true;
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: /* the window's own button too */
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        if (Config.fullscreen != (e->type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN)) {
            Config.fullscreen = !Config.fullscreen;
            save_config();
        }
        return true;
    case SDL_EVENT_KEY_DOWN:
        if (e->key.repeat)
            return true;
        if (e->key.scancode == SDL_SCANCODE_F3 && !Net)
            leave(SHELL_RESET);
        if (e->key.scancode == SDL_SCANCODE_F11 ||
            (e->key.scancode == SDL_SCANCODE_RETURN && e->key.mod & SDL_KMOD_ALT)) {
            toggle_fullscreen();
            return true;
        }
        return false;
    case SDL_EVENT_QUIT:
        leave(SHELL_QUIT);
    }
    return false;
}

static bool down(int p, SDL_GamepadButton b)
{
    return Pads[p] && b != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(Pads[p], b);
}

/* What's held on player p's devices, as the port's bits, active high: right, left, down, up,
   BUTTON1, BUTTON2. */
static unsigned held(int p)
{
    const bool *keys = SDL_GetKeyboardState(NULL);
    unsigned bits = 0;
    for (int i = 0; i < CONTROLS; i++)
        if (keys[Config.key[p][i]] || down(p, Config.button[p][i]) ||
            (i <= UP && down(p, ConfigDefaults.button[p][i]))) /* the D-pad always moves */
            bits |= 1u << i;
    if (Pads[p]) {
        int x = SDL_GetGamepadAxis(Pads[p], SDL_GAMEPAD_AXIS_LEFTX);
        int y = SDL_GetGamepadAxis(Pads[p], SDL_GAMEPAD_AXIS_LEFTY);
        bits |=
            (x > DEAD_ZONE) | (x < -DEAD_ZONE) << 1 | (y > DEAD_ZONE) << 2 | (y < -DEAD_ZONE) << 3;
    }
    return bits;
}

/* Opposite directions are neither. */
static unsigned one_way(unsigned bits)
{
    if ((bits & 3) == 3)
        bits &= ~3u;
    if ((bits & 12) == 12)
        bits &= ~12u;
    return bits;
}

static unsigned Stale[2]; /* buttons held since the menu closed: not presses in the game */

/* As the menu closes: directions carry on. */
static void hold_back(void)
{
    for (int p = 0; p < 2; p++)
        Stale[p] = held(p) & ~0xFu;
}

/* The menu's own presses, whatever the bindings are. */
enum { NAV_NONE, NAV_UP, NAV_DOWN, NAV_LEFT, NAV_RIGHT, NAV_PICK, NAV_BACK };

static int nav(const SDL_Event *e)
{
    if (e->type == SDL_EVENT_KEY_DOWN)
        switch (e->key.scancode) {
        case SDL_SCANCODE_UP:
            return NAV_UP;
        case SDL_SCANCODE_DOWN:
            return NAV_DOWN;
        case SDL_SCANCODE_LEFT:
            return NAV_LEFT;
        case SDL_SCANCODE_RIGHT:
            return NAV_RIGHT;
        case SDL_SCANCODE_Z:
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_SPACE:
            return NAV_PICK;
        case SDL_SCANCODE_ESCAPE:
            return NAV_BACK;
        default:
            return NAV_NONE;
        }
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        switch (e->gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
            return NAV_UP;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            return NAV_DOWN;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
            return NAV_LEFT;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
            return NAV_RIGHT;
        case SDL_GAMEPAD_BUTTON_SOUTH:
        case SDL_GAMEPAD_BUTTON_START:
            return NAV_PICK;
        case SDL_GAMEPAD_BUTTON_EAST:
        case SDL_GAMEPAD_BUTTON_GUIDE:
            return NAV_BACK;
        }
    return NAV_NONE;
}

/* The menu's pages, and their rows. It opens on one of the first three, its main list: the launch
   screen's, the one over the paused game, or the one over a network game. All go on to Options, and
   from there to Controls. The launch screen's goes on to Netplay too, and from there to a form for
   either side. */
enum { LAUNCH, PAUSED, NET_GAME, NETPLAY_PAGE, HOST_PAGE, JOIN_PAGE, OPTIONS_PAGE, CONTROLS_PAGE };
enum { PLAY, NETPLAY, LAUNCH_OPTIONS, LAUNCH_QUIT, RESUME, OPTIONS, RESET, QUIT };
enum { NET_RESUME = QUIT + 1, NET_OPTIONS, LEAVE, HOST, JOIN };
enum { HOST_PORT = JOIN + 1, DELAY, HOST_START, ADDRESS, JOIN_PORT, JOIN_START };
enum { SET_EPISODE = JOIN_START + 1, FULLSCREEN, VOLUME, TO_CONTROLS };
enum { PLAYER = TO_CONTROLS + 1, CONTROL, DEFAULTS = CONTROL + CONTROLS, ROWS };
static const int First[] = {/* each page's */
                            PLAY,    RESUME,      NET_RESUME, HOST, HOST_PORT,
                            ADDRESS, SET_EPISODE, PLAYER,     ROWS};

static struct {
    int list; /* the main list it opened on */
    int page;
    int from[CONTROLS_PAGE + 1]; /* the page that each was picked on */
    int at[CONTROLS_PAGE + 1];   /* where it is on each page, from the page's first row */
    int player;                  /* whose controls the Controls page shows */
    bool binding;                /* the next press is what the control at the row gets */
} Menu;

/* The first row of the page it's on. Options has the episode on the launch screen alone. */
static int first_row(void)
{
    return First[Menu.page] + (Menu.page == OPTIONS_PAGE && Menu.list != LAUNCH);
}

#define TEXT_OF(number) SDL_STRINGIFY_ARG(number)

/* What the netplay forms hold, from one game to the next, but not from one run to the next. The
   address leaves room for the brackets and the port that net_join takes with it. */
static struct {
    char host[NET_ADDRESS_LEN - sizeof "[]:65535" + 1], port[sizeof "65535"];
    int delay;
} Form = {.port = TEXT_OF(NET_PORT), .delay = NET_AUTO_DELAY};

/* The control on a row of the Controls page: up, down, left, right, the rest. */
static int control_at(int row)
{
    int i = row - CONTROL;
    return i <= UP ? UP - i : i;
}

/* Binds what was pressed. A control that had it gets this one's old one, if it
   can. False while there's nothing yet; Esc and Guide leave it as it was. */
static bool bind(int p, int control, const SDL_Event *e)
{
    if (e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Scancode k = e->key.scancode, *mine = &Config.key[p][control];
        if (k == SDL_SCANCODE_ESCAPE)
            return true;
        if (!config_key_ok(k))
            return false;
        for (int q = 0; q < 2; q++) /* both players share the keyboard */
            for (int i = 0; i < CONTROLS; i++)
                if (Config.key[q][i] == k)
                    Config.key[q][i] = *mine;
        *mine = k;
    } else if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        SDL_GamepadButton b = (SDL_GamepadButton)e->gbutton.button,
                          *mine = &Config.button[p][control], old = *mine;
        if (b == SDL_GAMEPAD_BUTTON_GUIDE)
            return true;
        if (!config_button_ok(control, b))
            return false;
        for (int i = 0; i < CONTROLS; i++)
            if (Config.button[p][i] == b)
                Config.button[p][i] = config_button_ok(i, old) ? old : SDL_GAMEPAD_BUTTON_INVALID;
        *mine = b;
    } else
        return false;
    save_config();
    return true;
}

static void turn_volume(int by)
{
    Config.volume = SDL_clamp(Config.volume + by, 0, 100);
    audio_volume(Config.volume);
    save_config();
}

/* Turns the row's value up or down, if it has one. */
static void change(int row, int by)
{
    if (row == SET_EPISODE) {
        Config.episode = 3 - Config.episode;
        save_config();
    } else if (row == FULLSCREEN)
        toggle_fullscreen();
    else if (row == VOLUME)
        turn_volume(10 * by);
    else if (row == PLAYER)
        Menu.player = !Menu.player;
    else if (row == DELAY) { /* round from the longest to AUTO, which is 0 */
        Form.delay = (Form.delay + by + NET_MAX_DELAY + 1) % (NET_MAX_DELAY + 1);
        Why[0] = 0;
    }
}

/* To a page picked on this one. */
static void go(int page)
{
    Menu.from[page] = Menu.page;
    Menu.page = page;
}

static bool wait_for_player(void);

/* What a netplay form's Start does. True once the game can start, on both machines; if not, the
   form is still there, and Why says why unless the player went back. */
static bool start(void)
{
    bool joins = Menu.page == JOIN_PAGE;
    const char *why = joins ? net_check_host(Form.host) : NULL;
    if (!why)
        why = net_check_port(Form.port);
    if (why) {
        SDL_strlcpy(Why, why, sizeof Why);
        return false;
    }
    if (joins) {
        char address[NET_ADDRESS_LEN];
        SDL_snprintf(address, sizeof address, SDL_strchr(Form.host, ':') ? "[%s]:%s" : "%s:%s",
                     Form.host, Form.port);
        shell_net_join(address);
    } else
        shell_net_host(net_port(Form.port), Form.delay);
    return Net && wait_for_player();
}

/* False if that closes the menu. */
static bool pick(int row)
{
    switch (row) {
    case PLAY:
    case RESUME:
    case NET_RESUME:
        return false;
    case RESET:
        hold_back();
        leave(SHELL_RESET);
    case LEAVE:
        net_end();
        leave(SHELL_LAUNCH);
    case LAUNCH_QUIT:
    case QUIT:
        leave(SHELL_QUIT);
    case LAUNCH_OPTIONS:
    case OPTIONS:
    case NET_OPTIONS:
        go(OPTIONS_PAGE);
        break;
    case TO_CONTROLS:
        go(CONTROLS_PAGE);
        break;
    case NETPLAY:
        go(NETPLAY_PAGE);
        Why[0] = 0; /* the last game's, and the forms have their own */
        break;
    case HOST:
        go(HOST_PAGE);
        Menu.at[HOST_PAGE] = HOST_START - HOST_PORT; /* two presses host with the defaults */
        break;
    case JOIN:
        go(JOIN_PAGE);
        Menu.at[JOIN_PAGE] = 0; /* from the address on */
        break;
    case HOST_PORT: /* a field too */
    case HOST_START:
    case ADDRESS:
    case JOIN_PORT:
    case JOIN_START:
        return !start();
    case SET_EPISODE:
    case FULLSCREEN:
    case VOLUME:
    case PLAYER:
    case DELAY:
        change(row, 1);
        break;
    case DEFAULTS:
        SDL_memcpy(Config.key, ConfigDefaults.key, sizeof Config.key);
        SDL_memcpy(Config.button, ConfigDefaults.button, sizeof Config.button);
        save_config();
        break;
    default:
        Menu.binding = true;
    }
    return true;
}

/* To the page before. False if that closes the menu; before the game, it quits. */
static bool back(void)
{
    if (Menu.page == LAUNCH)
        leave(SHELL_QUIT);
    if (Menu.page == Menu.list)
        return false;
    if (Menu.page < OPTIONS_PAGE) /* a form's own */
        Why[0] = 0;
    Menu.page = Menu.from[Menu.page];
    return true;
}

/* The text of a row that's a field, or NULL. */
static char *field(int row)
{
    return row == ADDRESS ? Form.host : row == HOST_PORT || row == JOIN_PORT ? Form.port : NULL;
}

/* Adds what a field can hold of s, as far as it fits. */
static void type_into(int row, const char *s)
{
    char *to = field(row);
    size_t n = SDL_strlen(to), size = row == ADDRESS ? sizeof Form.host : sizeof Form.port;
    for (; *s && n + 1 < size; s++)
        if (SDL_isdigit(*s) || (row == ADDRESS && (SDL_isalpha(*s) || SDL_strchr(".-:%", *s))))
            to[n++] = *s;
    to[n] = 0;
    Why[0] = 0;
}

/* The clipboard's first word, in place of what was there. An address can bring its port. One that
   can't be right isn't taken: what the fields can't hold would go, and leave another that could. */
static void paste(int row)
{
    char host[NET_ADDRESS_LEN], port[NET_PORT_LEN] = "";
    char *clip = SDL_GetClipboardText(), *rest, *word = SDL_strtok_r(clip, " \t\r\n", &rest);
    const char *why = NULL;
    if (word && row != ADDRESS)
        why = net_check_port(word);
    else if (word) {
        why = net_split_address(word, host, port) ? net_check_host(host)
                                                  : "not a host name or IP address";
        if (!why && port[0])
            why = net_check_port(port);
    }
    if (why)
        SDL_strlcpy(Why, why, sizeof Why);
    else if (word) {
        *field(row) = 0;
        type_into(row, row == ADDRESS ? host : word);
        if (port[0]) {
            Form.port[0] = 0;
            type_into(JOIN_PORT, port);
        }
    }
    SDL_free(clip);
}

/* What only a field does with an event. True if that's all it's for: Z and Space are text here,
   and Backspace goes on while it's held. */
static bool field_event(int row, const SDL_Event *e)
{
    char *s = field(row);
    if (s && e->type == SDL_EVENT_TEXT_INPUT)
        type_into(row, e->text.text);
    else if (!s || e->type != SDL_EVENT_KEY_DOWN)
        return false;
    else if (e->key.scancode == SDL_SCANCODE_BACKSPACE) {
        if (*s)
            s[SDL_strlen(s) - 1] = 0;
        Why[0] = 0;
    } else if (e->key.key == SDLK_V && e->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI))
        paste(row);
    else
        return e->key.scancode == SDL_SCANCODE_Z || e->key.scancode == SDL_SCANCODE_SPACE;
    return true;
}

/* Text comes in only while a field is picked, and not before the Z that picked its page is up: its
   repeats would be typed. */
static void take_text(bool wanted)
{
    if (!wanted)
        SDL_StopTextInput(Window);
    else if (!SDL_TextInputActive(Window) && !SDL_GetKeyboardState(NULL)[SDL_SCANCODE_Z])
        SDL_StartTextInput(Window);
}

/* The row it's at. */
static int menu_row(void) { return first_row() + Menu.at[Menu.page]; }

/* False once the menu closes. */
static bool menu_event(const SDL_Event *e)
{
    if (Menu.list == LAUNCH && e->type == SDL_EVENT_KEY_DOWN && e->key.scancode == SDL_SCANCODE_F3)
        return true; /* there's no game to reset yet */
    int *at = &Menu.at[Menu.page], rows = First[Menu.page + 1] - first_row();
    int row = menu_row();
    if (field_event(row, e) || shell_event(e))
        return true;
    if (Menu.binding) {
        Menu.binding = !bind(Menu.player, control_at(row), e);
        return true;
    }
    switch (nav(e)) {
    case NAV_UP:
        *at = (*at + rows - 1) % rows;
        break;
    case NAV_DOWN:
        *at = (*at + 1) % rows;
        break;
    case NAV_LEFT:
        change(row, -1);
        break;
    case NAV_RIGHT:
        change(row, 1);
        break;
    case NAV_PICK:
        return pick(row);
    case NAV_BACK:
        return back();
    }
    return true;
}

/* As the player's keyboard layout has it. */
static const char *key_label(SDL_Scancode k)
{
    if (k == SDL_SCANCODE_UNKNOWN)
        return "-";
    SDL_Keycode c = SDL_GetKeyFromScancode(k, SDL_KMOD_NONE, false);
    /* SDL's debug font ends at Latin-1 */
    bool ours = c != SDLK_UNKNOWN && (c <= 0xFF || c & SDLK_SCANCODE_MASK);
    return ours ? SDL_GetKeyName(c) : SDL_GetScancodeName(k);
}

/* As it's printed on player p's gamepad, or on an Xbox one if there's none. */
static const char *button_label(int p, SDL_GamepadButton b)
{
    if (b == SDL_GAMEPAD_BUTTON_INVALID)
        return "-";
    switch (SDL_GetGamepadButtonLabelForType(
        Pads[p] ? SDL_GetGamepadType(Pads[p]) : SDL_GAMEPAD_TYPE_XBOXONE, b)) {
    case SDL_GAMEPAD_BUTTON_LABEL_A:
        return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B:
        return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X:
        return "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y:
        return "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS:
        return "Cross";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE:
        return "Circle";
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE:
        return "Square";
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE:
        return "Triangle";
    default:
        return SDL_GetGamepadStringForButton(b);
    }
}

/* Text from a column and line of the picture, which has 32 and 28 of them. It's in capitals: the
   game's font has no others. A character that it lacks is in SDL's, in white. */
static void text(int col, int line, int colour, const char *s)
{
    static const char InFont[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789<>[]-.,:;!?/=";
    SDL_SetRenderDrawColor(Renderer, 255, 255, 255, 255);
    for (const char *next = s; *s; s = next, col++) {
        int c = SDL_toupper((int)SDL_StepUTF8(&next, NULL));
        SDL_FRect at = {(float)(8 * col), (float)(8 * line), 8, 8};
        if (c < 128 && SDL_strchr(InFont, c))
            SDL_RenderTexture(Renderer, Font,
                              &(SDL_FRect){(float)(8 * c), (float)(8 * colour), 8, 8}, &at);
        else
            SDL_RenderDebugTextFormat(Renderer, at.x, at.y, "%.*s", (int)(next - s), s);
    }
}

/* The same in the middle, on as many lines as it takes, broken at the spaces if it can be. */
static void paragraph(int line, int colour, const char *s)
{
    enum { COLS = SCREEN_W / 8 };
    while (*s) {
        char part[COLS + 1];
        int n = (int)SDL_strnlen(s, COLS);
        if (s[n]) /* there's more */
            while (n && s[n] != ' ')
                n--;
        if (!n)
            n = COLS;
        SDL_strlcpy(part, s, (size_t)n + 1);
        text((COLS - n) / 2, line++, colour, part);
        s += n;
        while (*s == ' ')
            s++;
    }
}

static void draw_control(int control, int line, bool selected)
{
    static const char *const Name[CONTROLS] = {"Right", "Left", "Down", "Up", "Btn 1", "Btn 2"};
    int colour = selected ? GREEN : PINK;
    char key[13]; /* what fits before the button */
    text(0, line, colour, Name[control]);
    if (Menu.binding && selected) {
        text(6, line, colour, "press a key or button");
        return;
    }
    SDL_strlcpy(key, key_label(Config.key[Menu.player][control]), sizeof key);
    text(6, line, colour, key);
    text(19, line, colour, button_label(Menu.player, Config.button[Menu.player][control]));
}

/* What's under the list: why there's no network game, or else what the row holds. The settings'
   pages have neither. */
static const char *below(int row)
{
    static char hint[33];
    if (Why[0] && Menu.page < OPTIONS_PAGE)
        return Why;
    switch (row) {
    case HOST_PORT:
        return "The port to wait on";
    case JOIN_PORT:
        return "Port of the host";
    case ADDRESS:
        return "Name or IP address of the host";
    case DELAY:
        if (Form.delay == NET_AUTO_DELAY)
            return "Auto delay: picked from the ping";
        SDL_snprintf(hint, sizeof hint, "Input delay: %d ms", Form.delay * NET_FRAME_US / 1000);
        return hint;
    default:
        return "";
    }
}

static void draw_row(int row, int line, bool selected)
{
    static const char *const Main[] = {"Play",    "Netplay",     "Options",    "Quit",   "Resume",
                                       "Options", "Reset",       "Quit",       "Resume", "Options",
                                       "Leave",   "Host a game", "Join a game"};
    int colour = selected ? GREEN : PINK;
    const char *cursor = selected ? "_" : ""; /* in a field */
    char value[33], delay[12];
    switch (row) {
    case HOST:
    case JOIN:
        text(10, line, colour, Main[row]);
        break;
    case HOST_PORT:
        SDL_snprintf(value, sizeof value, "Port  %s%s", Form.port, cursor);
        text(10, line, colour, value);
        break;
    case DELAY:
        SDL_snprintf(delay, sizeof delay, "%d", Form.delay);
        SDL_snprintf(value, sizeof value, "Delay <%4s>",
                     Form.delay == NET_AUTO_DELAY ? "Auto" : delay);
        text(10, line, colour, value);
        break;
    case HOST_START:
        text(10, line, colour, "Start");
        break;
    case ADDRESS:
        SDL_snprintf(value, sizeof value, "Host %s%s",
                     Form.host + SDL_max((int)SDL_strlen(Form.host) - 18, 0), cursor);
        text(4, line, colour, value);
        break;
    case JOIN_PORT:
        SDL_snprintf(value, sizeof value, "Port %s%s", Form.port, cursor);
        text(4, line, colour, value);
        break;
    case JOIN_START:
        text(4, line, colour, "Start");
        break;
    case PLAY:
    case NETPLAY:
    case LAUNCH_OPTIONS:
    case LAUNCH_QUIT:
    case RESUME:
    case OPTIONS:
    case RESET:
    case QUIT:
    case NET_RESUME:
    case NET_OPTIONS:
    case LEAVE:
        text(13, line, colour, Main[row]); /* the longest, OPTIONS, is in the middle */
        break;
    case SET_EPISODE:
        SDL_snprintf(value, sizeof value, "Episode    <%3d>", Config.episode);
        text(8, line, colour, value);
        break;
    case FULLSCREEN:
        SDL_snprintf(value, sizeof value, "Fullscreen <%s>",
                     SDL_GetWindowFlags(Window) & SDL_WINDOW_FULLSCREEN ? "on " : "off");
        text(8, line, colour, value);
        break;
    case VOLUME:
        SDL_snprintf(value, sizeof value, "Volume     <%3d>", Config.volume);
        text(8, line, colour, value);
        break;
    case TO_CONTROLS:
        text(8, line, colour, "Controls");
        break;
    case PLAYER:
        SDL_snprintf(value, sizeof value, "Player <%d>", Menu.player + 1);
        text(0, line, colour, value);
        break;
    case DEFAULTS:
        text(0, line, colour, "Defaults");
        break;
    default:
        draw_control(control_at(row), line, selected);
    }
}

static void draw_menu(void)
{
    int first = first_row(), rows = First[Menu.page + 1] - first;
    picture();
    SDL_SetRenderDrawBlendMode(Renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(Renderer, 0, 0, 0, Menu.list == LAUNCH ? 255 : 192);
    SDL_RenderFillRect(Renderer, NULL);
    /* as on the Amiga port's launch screen: 16 px apart, around y = 112 */
    for (int i = 0; i < rows; i++)
        draw_row(first + i, 15 - rows + 2 * i, i == Menu.at[Menu.page]);
    if (Menu.binding)
        text(0, 15 + rows, GREY, "Esc or Guide leaves it as it was");
    paragraph(16 + rows, GREY, below(menu_row()));
    SDL_RenderPresent(Renderer);
}

static void open_menu(int list)
{
    SDL_zero(Menu);
    Menu.page = Menu.list = list;
}

/* Runs the menu from a main list, until it closes or leaves the game. Not for a network game: this
   waits. */
static void menu(int list)
{
    SDL_Event e;
    bool open = true;
    open_menu(list);
    while (open) {
        take_text(field(menu_row()));
        draw_menu();
        open = SDL_WaitEvent(&e) && menu_event(&e);
        while (open && SDL_PollEvent(&e)) /* all that's there, for one redraw */
            open = menu_event(&e);
    }
    take_text(false);
    hold_back();
    Due = SDL_GetTicksNS();
}

void shell_net_host(uint16_t port, int delay)
{
    Why[0] = 0;
    Joining = false;
    Net = net_host(port, delay, Config.episode, RODLAND_VERSION, Why);
}

static void draw_waiting(void)
{
    SDL_SetRenderDrawColor(Renderer, 0, 0, 0, 255);
    SDL_RenderClear(Renderer);
    paragraph(14, GREEN, Joining ? "Connecting to the host" : "Waiting for a player");
    SDL_RenderPresent(Renderer);
}

void shell_net_join(const char *address)
{
    Why[0] = 0;
    Joining = true;
    /* ponytail: looking up a name blocks the window, for seconds if the DNS is slow, so this is
       drawn first. A thread for it if that gets in the way. */
    draw_waiting();
    Net = net_join(address, RODLAND_VERSION, Why);
}

/* The launch screen's page while the other machine isn't there yet, whether a flag or a form opened
   the network game. True once the game can start, on both; false if there's none after all. */
static bool wait_for_player(void)
{
    SDL_Event e;
    /* drawn only when it has to be: that waits for VSync, and a ping is to be answered at once */
    for (bool draw = true;; draw = false) {
        while (SDL_PollEvent(&e)) {
            if (!shell_event(&e) && nav(&e) == NAV_BACK) {
                net_end();
                return false;
            }
            draw |= e.type == SDL_EVENT_WINDOW_EXPOSED;
        }
        if (draw)
            draw_waiting();
        net_pump(Net, SDL_GetTicks());
        if (net_stopped(Net)) {
            net_end();
            return false;
        }
        if (net_connected(Net))
            break;
        SDL_Delay(1);
    }
    uint32_t median, p95;
    int delay = net_delay(Net);
    if (net_ping(Net, &median, &p95))
        SDL_Log("rodland: netplay: ping %u ms (95%%: %u ms)", (unsigned)median, (unsigned)p95);
    SDL_Log("rodland: netplay: the delay is %d frames (%d ms)", delay, delay * NET_FRAME_US / 1000);
    hold_back();
    Due = SDL_GetTicksNS();
    return true;
}

uint16_t shell_launch(void)
{
    if (!Net || !wait_for_player()) {
        menu(LAUNCH);
        Why[0] = 0;
    }
    int episode = Net ? net_episode(Net) : Config.episode;
    return episode == 1 ? DSW : DSW & ~DSW_EPISODE;
}

static void events(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (NetMenu) {
            /* not for a mouse or a stick that moves: drawing waits for VSync, and in a stall the
               other machine's input is waited for */
            Redraw |= e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                      (e.type >= SDL_EVENT_WINDOW_FIRST && e.type <= SDL_EVENT_WINDOW_LAST);
            if (!menu_event(&e)) {
                NetMenu = false;
                hold_back();
            }
            continue;
        }
        if (shell_event(&e))
            continue;
        bool opens = (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) ||
                     (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                      e.gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE);
        if (Net) { /* nothing pauses it */
            if (opens) {
                open_menu(NET_GAME);
                NetMenu = true;
            }
            Redraw |= opens || e.type == SDL_EVENT_WINDOW_EXPOSED;
        } else if (opens || e.type == SDL_EVENT_WINDOW_FOCUS_LOST)
            menu(PAUSED);
    }
}

/* What the network game's players hold at this frame. mine is what this machine's holds now, for
   the delay later. Waits for the other machine, and leaves the game if the session ends. */
static void net_players(unsigned mine, unsigned players[2])
{
    uint32_t frame = (uint32_t)Frame;
    uint8_t in[2];
    if (frame % NET_HASH_EVERY == 0)
        net_hash(Net, frame, mem + WORK_RAM, HASHED_LEN);
    net_local(Net, frame, (uint8_t)mine);
    for (bool stalled = false;; stalled = true) {
        net_pump(Net, SDL_GetTicks());
        if (net_stopped(Net)) {
            net_end();
            leave(SHELL_LAUNCH);
        }
        if (net_inputs(Net, frame, in)) {
            if (stalled)
                Due = SDL_GetTicksNS();
            break;
        }
        events();
        if (Redraw) /* there's no next frame yet to do it */
            present();
        SDL_Delay(1);
    }
    for (int p = 0; p < 2; p++)
        players[p] = in[p] & 0x3F; /* the other machine's could be anything */
}

/* The frame's ports go to the session's input log (ADR 0007), which its first frame opens. */
static void net_log(void)
{
    if (Frame == 1) {
        const char *role = Joining ? "join" : "host";
        char *file = NULL;
        SDL_asprintf(&file, "%snet-%s.log", Folder, role);
        NetLog = SDL_IOFromFile(file, "w");
        if (!NetLog)
            SDL_Log("rodland: no input log: %s", SDL_GetError());
        SDL_free(file);
        SDL_IOprintf(NetLog,
                     "# rodland input log (ADR 0007): SYSTEM P1 P2 per frame, from frame 1\n"
                     "run net-%s\ndsw %04X\n%s%s%s%s%s",
                     role, rd16(IO_DSW), NoSlowdown ? "NoSlowdown\n" : "",
                     FastTransition ? "FastTransition\n" : "",
                     SteadyEnemies ? "SteadyEnemies\n" : "",
                     FreePlayContinue ? "FreePlayContinue\n" : "",
                     EpisodeBySwitch ? "EpisodeBySwitch\n" : "");
    }
    SDL_IOprintf(NetLog, "%04X %04X %04X\n", rd16(IO_SYSTEM), rd16(IO_P1), rd16(IO_P2));
}

static void inputs(void)
{
    unsigned now[2];
    for (int p = 0; p < 2; p++) {
        now[p] = held(p);
        Stale[p] &= now[p];
        now[p] &= ~Stale[p];
    }
    if (Net) /* every device is this machine's player's */
        net_players(NetMenu ? 0 : one_way(now[0] | now[1]), now);
    unsigned p1 = one_way(now[0]), p2 = one_way(now[1]);
    /* on free play, a player's button 1 is their START too */
    wr16(IO_SYSTEM, (uint16_t)~((p1 >> BUTTON1 & 1) | (p2 >> BUTTON1 & 1) << 1));
    wr16(IO_P1, (uint16_t)~p1);
    wr16(IO_P2, (uint16_t)~p2);
    if (Net)
        net_log();
}

void shell_line240(void)
{
    audio_frame(); /* before show, which waits for VSync */
    show();
    pace(); /* before the inputs, so the next frame has the latest */
    watch_hiscores();
    events();
    inputs();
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
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("rodland: %s", SDL_GetError());
        return false;
    }
    if (!dir)
        dir = SDL_getenv("RODLAND_ROMSET");
    if (!dir || !*dir)
        dir = Config.rom;
    char *from = dir ? SDL_strdup(dir) : NULL;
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
    if (ok && picked) {
        SDL_free(Config.rom);
        Config.rom = from;
        save_config();
    } else
        SDL_free(from);
    return ok;
}

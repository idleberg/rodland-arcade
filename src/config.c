/* The shell's config (ADR 0012): key = value lines. */
#include "config.h"

const config ConfigDefaults = {
    .volume = 100,
    .audio_frames = 3,
    .episode = 1,
    /* player 1 has the first gamepad, and no keys */
    .key = {[1] = {SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT, SDL_SCANCODE_DOWN, SDL_SCANCODE_UP,
                   SDL_SCANCODE_Z, SDL_SCANCODE_X}},
    .button = {{SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_LEFT,
                SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_SOUTH,
                SDL_GAMEPAD_BUTTON_EAST},
               {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_LEFT,
                SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_SOUTH,
                SDL_GAMEPAD_BUTTON_EAST}},
};

static const char *const Control[CONTROLS] = {"right", "left", "down", "up", "button1", "button2"};

bool config_key_ok(SDL_Scancode key)
{
    return key != SDL_SCANCODE_ESCAPE && key != SDL_SCANCODE_F3 && key != SDL_SCANCODE_F11 &&
           key != SDL_SCANCODE_UNKNOWN && SDL_GetScancodeFromName(SDL_GetScancodeName(key)) == key;
}

bool config_button_ok(int control, SDL_GamepadButton button)
{
    if (button == SDL_GAMEPAD_BUTTON_GUIDE || !SDL_GetGamepadStringForButton(button))
        return false;
    for (int i = 0; i <= UP; i++)
        if (button == ConfigDefaults.button[0][i])
            return control == i;
    return true;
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

/* False, with n as it was, if value isn't a whole number from min to max. */
static bool number(int *n, const char *value, int min, int max)
{
    char *end;
    long v = SDL_strtol(value, &end, 10);
    if (end == value || *end || v < min || v > max)
        return false;
    *n = (int)v;
    return true;
}

/* False, with c as it was, if the name or its value is no good. */
static bool set(config *c, const char *name, const char *value)
{
    bool none = SDL_strcmp(value, "none") == 0;
    if (SDL_strcmp(name, "rom") == 0 && *value) {
        SDL_free(c->rom);
        c->rom = SDL_strdup(value);
        return true;
    }
    if (SDL_strcmp(name, "fullscreen") == 0) {
        bool on = SDL_strcmp(value, "on") == 0;
        if (!on && SDL_strcmp(value, "off") != 0)
            return false;
        c->fullscreen = on;
        return true;
    }
    if (SDL_strcmp(name, "volume") == 0)
        return number(&c->volume, value, 0, 100);
    if (SDL_strcmp(name, "audio_frames") == 0)
        return number(&c->audio_frames, value, 1, 10);
    if (SDL_strcmp(name, "episode") == 0)
        return number(&c->episode, value, 1, 2);
    for (int p = 0; p < 2; p++)
        for (int i = 0; i < CONTROLS; i++) {
            char key[32], pad[32];
            SDL_snprintf(key, sizeof key, "p%d_key_%s", p + 1, Control[i]);
            SDL_snprintf(pad, sizeof pad, "p%d_pad_%s", p + 1, Control[i]);
            if (SDL_strcmp(name, key) == 0) {
                SDL_Scancode k = none ? SDL_SCANCODE_UNKNOWN : SDL_GetScancodeFromName(value);
                if (!none && !config_key_ok(k))
                    return false;
                c->key[p][i] = k;
                return true;
            }
            if (SDL_strcmp(name, pad) == 0) {
                SDL_GamepadButton b =
                    none ? SDL_GAMEPAD_BUTTON_INVALID : SDL_GetGamepadButtonFromString(value);
                if (!none && !config_button_ok(i, b))
                    return false;
                c->button[p][i] = b;
                return true;
            }
        }
    return false;
}

void config_load(const char *file, config *c)
{
    *c = ConfigDefaults;
    char *text = SDL_LoadFile(file, NULL), *next;
    int n = 1;
    char *start = text && SDL_strncmp(text, "\xEF\xBB\xBF", 3) == 0 ? text + 3 : text; /* a BOM */
    for (char *line = start; line; line = next, n++) {
        if ((next = SDL_strchr(line, '\n')))
            *next++ = 0;
        line = trim(line);
        if (!*line || *line == '#')
            continue;
        char *value = SDL_strchr(line, '=');
        if (value)
            *value++ = 0;
        if (!value || !set(c, trim(line), trim(value)))
            SDL_Log("rodland: %s, line %d: skipped, \"%s\" isn't a setting or has a bad value",
                    file, n, line);
    }
    SDL_free(text);
}

bool config_save(const char *file, const config *c)
{
    SDL_IOStream *io = SDL_IOFromFile(file, "wb");
    if (!io)
        return false;
    bool ok = !c->rom || SDL_IOprintf(io, "rom = %s\n", c->rom);
    ok = SDL_IOprintf(io, "fullscreen = %s\n", c->fullscreen ? "on" : "off") && ok;
    ok = SDL_IOprintf(io, "volume = %d\n", c->volume) && ok;
    ok = SDL_IOprintf(io, "audio_frames = %d\n", c->audio_frames) && ok;
    ok = SDL_IOprintf(io, "episode = %d\n", c->episode) && ok;
    for (int p = 0; p < 2; p++)
        for (int i = 0; i < CONTROLS; i++) {
            const char *key = c->key[p][i] ? SDL_GetScancodeName(c->key[p][i]) : "none";
            const char *pad = SDL_GetGamepadStringForButton(c->button[p][i]);
            ok = SDL_IOprintf(io, "p%d_key_%s = %s\n", p + 1, Control[i], key) && ok;
            ok = SDL_IOprintf(io, "p%d_pad_%s = %s\n", p + 1, Control[i], pad ? pad : "none") && ok;
        }
    return SDL_CloseIO(io) && ok;
}

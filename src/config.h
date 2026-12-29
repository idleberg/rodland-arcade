#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>

#include <SDL3/SDL.h>

/* The shell's config: key = value lines, and # comments. */

/* A player's controls, in the port's bit order. */
enum { RIGHT, LEFT, DOWN, UP, BUTTON1, BUTTON2, CONTROLS };

typedef struct {
    char *rom; /* the ROM's folder, or NULL */
    bool fullscreen;
    int volume;                            /* in percent */
    int audio_frames;                      /* queued ahead of the audio device: 1 to 10 */
    int episode;                           /* a local game's and a hosted one's: 1 or 2 */
    SDL_Scancode key[2][CONTROLS];         /* each player's, or SDL_SCANCODE_UNKNOWN */
    SDL_GamepadButton button[2][CONTROLS]; /* ...or SDL_GAMEPAD_BUTTON_INVALID */
} config;

extern const config ConfigDefaults;

/* The defaults, then what file sets. A bad line is logged and skipped. */
void config_load(const char *file, config *c);

/* Writes the whole file. */
bool config_save(const char *file, const config *c);

/* Whether a control can have this key or button: not the shell's own, nor one
   the file can't name. The D-pad always moves, so it's only for its direction. */
bool config_key_ok(SDL_Scancode key);
bool config_button_ok(int control, SDL_GamepadButton button);

#endif

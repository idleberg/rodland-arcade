#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>

/* The one clock (ADR 0008): main-CPU cycles since power-on, 6 MHz. */
extern int64_t Clock;

/* The next milestone's switch that removes the slowdown. Off, and read only
   in charge() and, once it's translated, wait_vblank. */
extern bool NoSlowdown;

/* Translated code calls this at the top of each basic block, with the
   block's original address and the cycles tools/charges gives it. */
void charge(uint32_t block, unsigned cycles);

/* Defined by the host (host.h): called by charge() once the clock
   has moved on. Ends the frame there when line 240 is due, and takes the
   interrupts that are. */
void at_block(uint32_t block);

/* Also the host's: the 68000's registers and modes, which translated code
   leaves alone, and the code still on the original. The call sites of
   call_original and jump_original are what milestone 1 leaves out, episode 2
   and the test mode, as are the addresses game_session hands back. The release
   build has no 68000 and no original: a call to it stops the program, but for
   attract_loop's, which starts a game (release.c). */

/* Also the host's: false where it hasn't got episode 2, so the start screen's code for the
   other episode does nothing, and the ending doesn't show it. */
extern const bool HasEpisode2;

/* Runs the original routine at addr on the registers as they stand, as its
   jsr would, and returns when it does. ret is that jsr's return address: it's
   on the stack in the reference too, if the routine waits for a frame. */
void call_original(uint32_t addr, uint32_t ret);

/* The same with D0-D7 at 0, for routines that count on their high words being clear. */
void call_original_cleared(uint32_t addr, uint32_t ret);

/* The same for the i'th of the round's objects, by what its record at a says it's
   doing, with D0-D5 saved around it: s is where its sprite goes. Returns where the
   next one does. */
uint32_t call_original_object(uint32_t addr, uint32_t ret, uint16_t i, uint32_t a, uint32_t s);

/* The same for an enemy's or a shot's routine: d is D0-D4 and a is A0-A3, depth the bytes
   on the stack since the step's own return address. The registers are left as they were. */
void call_original_enemy(uint32_t addr, uint32_t ret, unsigned depth, const uint32_t d[5],
                         const uint32_t a[4]);

/* Around a call from C to C whose callee still calls the original: the jsr's
   return address on the stack, so that the original runs at its own depth. */
void push_return(uint32_t ret);
void pop_return(void);

/* Goes on in the original at addr, never to come back, with D0-D7 and A0-A6
   as the original has them there. The C returns straight up to the host. */
void jump_original(uint32_t addr, const uint32_t regs[15]);

/* enter_user_mode's switch: user mode on the stack at usp, every interrupt
   unmasked, and those pending taken. */
void user_mode(uint32_t usp);

/* Main's side of the sound CPU, whose state changes under the code that polls it.
   after is how many cycles of the block charged last come after the access. */

/* Reads $80008, the sound CPU's echo of main's last command. */
uint16_t sound_echo(int after);
/* Writes $84308, the command. */
void sound_command(uint16_t code, int after);
/* Writes $84300, whose bit 4 holds the sound CPU in reset. */
void screen_flag(uint16_t flags, int after);

/* Translated routines, each named as in re/symbols.txt, except main and
   random, which are C's, and the _at helpers, which the original has inline.
   Partly translated ones say so where they're defined. */
void reset(void);
void power_on_test(void);
void ram_error(unsigned test, uint32_t addr, unsigned pos, unsigned stride);
void enter_user_mode(void);
void game_main(void); /* main, $22FA */
void irq1_handler(void);
void irq1_nop(void);
void irq2_handler(void);
void irq3_handler(void);
void vblank(void);
void wait_vblank(void);
void read_system_inputs(void);
void read_player_inputs(void);
void coinage_read(void);
void coin_switches(void);
void credits_update(void);
void credits_take(void);
uint8_t abcd(unsigned src, unsigned dst);
void rng_step(void);
uint16_t game_random(uint16_t below); /* random, $39C8 */
void bookkeeping_call(unsigned service);
void bookkeeping_clear(void);
void bookkeeping_tick(void);
void sound_reset(void);
void sound_update(void);
void hiscore_init(void);
void fill_words(uint32_t start, uint32_t end, uint16_t value);
void clear_scroll1(void);
void clear_scroll2(void);
void clear_scroll3(void);
void sprites_init(void);
void obj_ram_build(uint32_t layout);
void clear_sprites(void);
void queue_palette(uint32_t n, uint32_t src);
void palette_load_banks(void);
void palette_upload(void);
void palette_fade_step(void);
void palette_fade_out_step(void);
void palette_blink_step(void);
void palette_cycle_step(void);
void draw_map16(uint32_t map, uint32_t dst, uint16_t base);
void draw_map16_2(uint32_t map, uint32_t dst, uint16_t base);
void draw_map8(uint32_t map, uint32_t dst, uint16_t base);
void save_map8(uint32_t src, uint32_t map);
void draw_map32(uint32_t map, uint32_t dst, uint16_t base);
uint32_t draw_text(uint32_t text, uint16_t x, uint16_t y, uint16_t colour);
uint32_t draw_text_wide(uint32_t text, uint16_t x, uint16_t y, uint16_t colour);
void draw_number(uint32_t src, uint16_t x, uint16_t y, uint16_t colour, unsigned digits);
uint32_t draw_text_at(uint32_t rec);
uint32_t draw_text_wide_at(uint32_t rec);
void draw_number_at(uint32_t rec);
void blank_text(uint32_t blk, uint32_t next, uint32_t dst, unsigned cols);
void attract_loop(void);
void attract_story(void);
void attract_title(void);
void attract_hiscores(void);
void attract_demo(void);
void insert_coin_text(void);
void demo_load(void);
void demo_input(void);
bool story_step(unsigned n, bool start);
void match_input_code(uint32_t code);
void title_code(void);
bool hiscore_screen_step(bool start);
void hiscore_screen_init(void);
void hiscore_actors_step(void);
void hiscore_actors_draw(void);
void player1_clear(void);
void player2_clear(void);
void player1_init(void);
void player2_init(void);
void hiscore_check(void);
#define GAME_START 0x003D06u /* where a game starts */
uint32_t game_session(uint32_t at);
void episode_select(void);
void draw_credits(uint16_t ticks);
void draw_high_score(void);
void draw_scene(void);
void high_score_load(void);
void high_name_load(void);
bool round_scroll_in(bool start);
void objects_init(void);
void objects_other(void);
void objects_hide_1(void);
void objects_hide_2(void);
void enemies_init(void);
void enemies_clear(void);
void round_sprites_clear(void);
void ladders_step(void);
void warps_init(void);
uint32_t warp_find(uint32_t pos);
void risers_init(void);
void risers_step(void);
void drifters_init(void);
void drifters_step(void);
void bobbers_init(void);
void bobbers_step(void);
void players_step(void);
void player_text(uint32_t p);
void letters_text(uint32_t p);
#define NO_LETTERS 5u /* spaces over them */
#define ALL_LETTERS 6u
void letter_text(uint32_t p, uint32_t i);
uint32_t ground_find(uint32_t s, bool narrow);
void shots_clear(void);
void collisions_step(void);
void sprites_collide(uint32_t a, uint32_t b);
void score_add(uint32_t blk, uint32_t score, uint32_t points);
void objects_step(void);
void object_clear(uint32_t a);
void object_leave(uint32_t a, uint32_t s);
void object_points(uint32_t a, uint32_t points);
void touch_sides(uint32_t a);
bool animate_on(uint32_t blk, uint32_t a, uint16_t mask, uint16_t frames);
void animate(uint32_t blk, uint32_t a, uint16_t mask, uint16_t frames);
void boss1_step(void);
void boss2_step(void);
void boss3_step(void);
void boss4_step(void);
void boss5_step(void);
void boss6_step(void);
void boss7_step(void);
void tank_step(void);
void alarms_step(void);
bool alarm_object_step(uint32_t step, uint32_t a, uint32_t *s);
uint32_t swing_times(uint32_t d, uint32_t n);
uint16_t boss_limit(void);
void ball_strikes_part(void);
void ricochet_strikes_boss(void);
void rocket_strikes_boss(uint32_t a);
bool rocket_strikes_boss6(uint32_t a);
bool boss_object_step(uint32_t step, uint32_t a, uint32_t *s);
void enemies_step(void);
uint32_t cosine(unsigned angle);
uint32_t sine(uint32_t blk, uint16_t angle);

#endif

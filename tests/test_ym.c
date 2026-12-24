/* The YM2151 on the sound clock (ADR 0011), driven as the sound program does.
   The cycles are MAME's, from docs/research/sound-program.md. No romset
   needed. */
#undef NDEBUG
#include <assert.h>

#include "ym.h"

#define TIMER_A 0x01
#define BUSY 0x80

static void write(int64_t now, uint8_t reg, uint8_t value)
{
    ym_write(0, reg, now);
    ym_write(1, value, now);
}

/* sound_init's: timer A at 944, started at start. */
static void start_timer(int64_t start)
{
    ym_reset();
    write(0, 0x14, 0x14);
    write(0, 0x10, 0xEC);
    write(0, 0x11, 0x00);
    write(start, 0x14, 0x05);
}

static void test_timer_a_comes_up_after_its_period(void)
{
    start_timer(1000);
    assert(!(ym_status(1000 + 10239) & TIMER_A));
    assert(ym_status(1000 + 10240) & TIMER_A);
}

static void test_clearing_the_flag_late_keeps_the_timers_phase(void)
{
    start_timer(1000);
    write(1000 + 10240 + 7000, 0x14, 0x15);
    assert(!(ym_status(1000 + 2 * 10240 - 1) & TIMER_A));
    assert(ym_status(1000 + 2 * 10240) & TIMER_A);
}

static void test_periods_missed_while_busy_merge_into_one(void)
{
    start_timer(1000);
    write(1000 + 5 * 10240 + 7000, 0x14, 0x15);
    assert(!(ym_status(1000 + 6 * 10240 - 1) & TIMER_A));
    assert(ym_status(1000 + 6 * 10240) & TIMER_A);
}

static void test_a_data_write_keeps_it_busy_for_128_cycles(void)
{
    ym_reset();
    ym_write(0, 0x20, 500);
    assert(!(ym_status(500) & BUSY));
    ym_write(1, 0xC0, 600);
    assert(ym_status(600 + 127) & BUSY);
    assert(!(ym_status(600 + 128) & BUSY));
}

static void test_a_reset_stops_the_timer(void)
{
    start_timer(1000);
    assert(ym_status(1000 + 10240) & TIMER_A);
    ym_reset();
    assert(!(ym_status(1000 + 50 * 10240) & TIMER_A));
}

int main(void)
{
    test_timer_a_comes_up_after_its_period();
    test_clearing_the_flag_late_keeps_the_timers_phase();
    test_periods_missed_while_busy_merge_into_one();
    test_a_data_write_keeps_it_busy_for_128_cycles();
    test_a_reset_stops_the_timer();
    return 0;
}

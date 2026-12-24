/* ymfm's YM2151 behind ym.h. ymfm asks its host for timers and the busy flag;
   here they're deadlines on the sound clock, not counts of generated samples,
   which would put every expiry on a 128-cycle boundary (ADR 0011). */
#include "ym.h"

#include "ymfm_opm.h"

namespace
{
const int64_t Never = INT64_MAX;
const int64_t Clocks = 2; /* the chip runs at 3.5 MHz, half the sound CPU's clock */

class board : public ymfm::ymfm_interface
{
  public:
    /* Fires every timer due by now, each at its own deadline, from which ymfm starts the next
       period. */
    void run_to(int64_t now)
    {
        for (;;) {
            unsigned t = m_timer[1] < m_timer[0];
            if (m_timer[t] > now)
                break;
            m_now = m_timer[t];
            m_timer[t] = Never;
            m_engine->engine_timer_expired(t);
        }
        m_now = now;
    }

    void ymfm_set_timer(uint32_t tnum, int32_t clocks) override
    {
        m_timer[tnum] = clocks < 0 ? Never : m_now + clocks * Clocks;
    }
    void ymfm_set_busy_end(uint32_t clocks) override { m_busy_end = m_now + clocks * Clocks; }
    bool ymfm_is_busy() override { return m_now < m_busy_end; }

    void reset_busy() { m_busy_end = 0; }

  private:
    int64_t m_now = 0, m_busy_end = 0;
    int64_t m_timer[2] = {Never, Never};
};

board Board;
ymfm::ym2151 Chip(Board);
} // namespace

/* The clock may start over from 0 after it (hybrid_reset), so nothing stays busy. */
void ym_reset(void)
{
    Chip.reset();
    Board.reset_busy();
}

void ym_write(unsigned port, uint8_t value, int64_t now)
{
    Board.run_to(now);
    Chip.write(port, value);
}

uint8_t ym_status(int64_t now)
{
    Board.run_to(now);
    return Chip.read_status();
}

void ym_render(float (*out)[2], int n)
{
    for (; n > 0; n--, out++) {
        ymfm::ym2151::output_data s;
        Chip.generate(&s);
        for (int side = 0; side < 2; side++)
            (*out)[side] = (float)s.data[side] / 32768;
    }
}

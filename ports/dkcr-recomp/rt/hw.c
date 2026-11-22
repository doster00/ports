// Model of the hardware registers the game polls. They are plain guest memory (the translated code reads
// and writes 0xCC00xxxx / 0xCD00xxxx like any address); this file makes the ones that change with time
// change, from the host clock. Called at interrupt points and loop back-edges (rt/threads.c), so a
// busy-wait on a register sees it move. Only what a game has been seen to wait for belongs here.
#include "hle.h"
#include <time.h>

static u64 now_ns(void)
{
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (u64)ts.tv_sec * 1000000000ull + (u64)ts.tv_nsec;
}

// Both address spaces reach the same register: 0xCC00xxxx (Flipper) and 0xCD00xxxx (Hollywood mirror).
static u32 reg_rd(u32 off) { return rd32(0xCC000000u + off); }
static void reg_wr(u32 off, u32 v) { wr32(0xCC000000u + off, v); wr32(0xCD000000u + off, v); }

// Audio Interface (0xCC006C00): AICR control, AISCNT sample counter at +8. AICR bit 0 = play state (the
// counter runs), bit 5 = sample counter reset, bit 6 = 48 kHz (clear = 32 kHz).
static u64 g_ai_base_ns, g_ai_frozen_ns;
static u32 g_ai_last_aicr;

static void ai_tick(u64 now)
{
    u32 aicr = reg_rd(0x6C00) | rd32(0xCD006C00u);
    u32 cr = rd32(0xCD006C00u);                   // the game writes the 0xCD mirror; use it as the source
    (void)aicr;
    if ((cr & 0x20) && !(g_ai_last_aicr & 0x20)) { g_ai_base_ns = now; g_ai_frozen_ns = 0; }   // SCRESET edge
    if (!(cr & 1) && (g_ai_last_aicr & 1)) g_ai_frozen_ns = now - g_ai_base_ns;                // stopped: freeze
    if ((cr & 1) && !(g_ai_last_aicr & 1)) g_ai_base_ns = now - g_ai_frozen_ns;                // started: resume
    g_ai_last_aicr = cr;
    u64 run = (cr & 1) ? now - g_ai_base_ns : g_ai_frozen_ns;
    u32 rate = (cr & 0x40) ? 48000u : 32000u;
    u32 cnt = (u32)(run * rate / 1000000000ull) & 0x7FFFFFFFu;
    reg_wr(0x6C08, cnt);
}

void hw_tick(void)
{
    ai_tick(now_ns());
}

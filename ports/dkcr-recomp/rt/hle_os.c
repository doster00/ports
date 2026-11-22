// Native replacements for low-level OS routines of the SDK (addresses: analysis/symbols.csv).
#include "hle.h"

// Interrupt enable state lives in MSR bit 15 (EE), as in the translated OSDisableInterrupts.
// There are no asynchronous interrupts here: what a real interrupt would deliver (IOS replies, and
// later alarms and the vertical retrace) is delivered at the moment the game enables them.
// These two are the interrupt points of a running thread (rt/threads.c). The clock is only looked
// at every 16th call: they are called hundreds of thousands of times per second.
void hle_interrupt_point(CPU *c, int idle);
int ios_pending(void);
#define MSR_EE 0x8000u
static unsigned g_points;
static void interrupts_on(CPU *c)
{
    c->msr |= MSR_EE;
    if (ios_pending() || (++g_points & 15) == 0) hle_interrupt_point(c, 0);
}
HLE(804b4fa0) /* BOOL OSEnableInterrupts(void) */
{
    u32 old = (c->msr & MSR_EE) != 0;
    interrupts_on(c);
    RET(old);
}
HLE(804b4fc0) /* BOOL OSRestoreInterrupts(BOOL level) */
{
    u32 old = (c->msr & MSR_EE) != 0;
    if (ARG(0)) interrupts_on(c);
    else c->msr &= ~MSR_EE;
    RET(old);
}

// PPCSync / __sync: `sc` into the system-call vector, which only toggles a cache bit in HID0 and
// returns. Translated code has no instruction cache to synchronise.
// Cache maintenance (DCFlushRange 0x804b0930, DCStoreRange 0x804b0960) ends with the SDK's sync system
// call; there are no caches here. (The translator also turns any `sc` into a no-op now.)
HLE(804b0930) { (void)c; }
HLE(804b0960) { (void)c; }
HLE(8048fc40) { (void)c; }      // `sc; blr`: the same system call, used before DMA by audio and game code

// __OSInitAudioSystem: resets the DSP chip and loads its boot stub, polling 0xCC005xxx. Audio is
// produced natively (AX level), so there is no DSP to bring up.
HLE(804b0640) { (void)c; }

// Memory protection and BAT setup: these drop to real mode (rfi) to program the MMU. The guest
// address space here is one flat host mapping, so there is nothing to configure or protect.
HLE(804b6270) { (void)c; }      // __OSInitMemoryProtection (from OSInit)
HLE(804b61e0) { (void)c; }      // real-mode user, called from fn_804b2d20
HLE(804b6230) { (void)c; }      // real-mode user, called from main

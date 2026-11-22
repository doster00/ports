// Native replacements for the SDK's EXI primitives (addresses: analysis/symbols.csv, SF8E01 rev 0).
// EXI is the Wii's serial bus to the real-time clock, SRAM and the debug port. Nothing is attached
// here: every transfer completes at once and reads give zeros. Callers that want the RTC/SRAM
// contents get their own replacements above this level (clock from the host, SRAM from a file).
#include "hle.h"

HLE(8049acc0) /* BOOL EXILock(s32 chan, u32 dev, EXICallback unlockedCb) */ { RET(1); }
HLE(8049a510) /* BOOL EXISelect(s32 chan, u32 dev, u32 freq) */             { RET(1); }
HLE(8049a640) /* BOOL EXIDeselect(s32 chan) */                              { RET(1); }
HLE(80499ea0) /* BOOL EXISync(s32 chan) */                                  { RET(1); }

HLE(80499a70) /* BOOL EXIImm(s32 chan, void *buf, s32 len, u32 type, EXICallback cb) */
{
    u32 buf = ARG(1), len = ARG(2), type = ARG(3), cb = ARG(4);
    if (type == 0 && buf && len <= 4) memset(MA(buf), 0, len);      // EXI_READ
    if (cb) hle_note_once("EXIImm with a completion callback (0x%08x): not called", cb);
    RET(1);
}

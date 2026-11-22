// Null GPU (stage 1 of the video): the graphics FIFO writes (0xCC008000) go to plain guest memory
// and nothing is drawn; what the game WAITS for is answered the way the GPU's interrupts would.
// A real renderer replaces this file's callers one by one (docs in README, "Parada atual: vídeo").
#include "hle.h"

void hle_raise_gpu_finish(void);
void fn_804b4f80(CPU *c);   // OSDisableInterrupts
void fn_804b4fc0(CPU *c);   // OSRestoreInterrupts
void fn_804b8ee0(CPU *c);   // OSSleepThread
void fn_8049ee6c(CPU *c);   // GX state flush (called when gx->dirtyState != 0)

#define GX_DONE_FLAG(c)  ((c)->r[13] - 27384)    // u8: set by the PE-finish interrupt handler
#define GX_DONE_QUEUE(c) ((c)->r[13] - 27392)    // OSThreadQueue the draw-done caller sleeps on
#define GX_DATA(c)       rd32((c)->r[2] - 13720) // GXData: +1532 = dirty state

static u32 disable_irq(CPU *c) { u32 lr = c->lr; fn_804b4f80(c); c->lr = lr; return c->r[3]; }
static void restore_irq(CPU *c, u32 level) { u32 lr = c->lr; c->r[3] = level; fn_804b4fc0(c); c->lr = lr; }

void hle_raise_gpu_token(void);
#define PE_REGS(c) rd32((c)->r[13] - 27456)      // the PE register block the token handler reads (+14 = token)

HLE(8049e9e4) /* void GXSetDrawSync(u16 token): the GPU raises the token interrupt when it reaches it */
{
    u32 lr = c->lr, token = ARG(0) & 0xFFFF;
    u32 level = disable_irq(c);
    wr32(0xCC008000u, 0x48000000u | token);                // BP: PE token, then PE token + interrupt
    wr32(0xCC008000u, 0x47000000u | token);
    if (rd32(GX_DATA(c) + 1532)) fn_8049ee6c(c);
    wr16(PE_REGS(c) + 14, (u16)token);                     // the null GPU "reaches" the token at once
    hle_raise_gpu_token();
    restore_irq(c, level);
    wr16(GX_DATA(c) + 2, 0);
    c->lr = lr;
}

HLE(8049eaa4) /* void GXDrawDone(void): flush, ask the GPU to signal completion, sleep until it does */
{
    u32 lr = c->lr;
    u32 level = disable_irq(c);
    wr32(0xCC008000u, 0x61000000u | 0x45000002u);         // the BP "done" command (kept for a future FIFO reader)
    if (rd32(GX_DATA(c) + 1532)) fn_8049ee6c(c);
    wr8(GX_DONE_FLAG(c), 0);
    hle_raise_gpu_finish();                                // the PE finish interrupt, delivered at the next interrupt point
    restore_irq(c, level);
    level = disable_irq(c);
    while (!rd8(GX_DONE_FLAG(c))) { c->r[3] = GX_DONE_QUEUE(c); fn_804b8ee0(c); }
    restore_irq(c, level);
    c->lr = lr;
}

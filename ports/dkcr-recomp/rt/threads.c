// Guest threads and interrupts.
//
// Threads: the SDK keeps running its own thread code (queues, priorities, mutexes) translated; only
// the scheduler core, SelectThread, is native. It works on the same guest structures, and where the
// console would switch CPU context it switches host coroutines: one per OSThread, each with its own
// host stack and its own CPU register set. A thread that gives up the CPU stays suspended inside
// SelectThread and simply returns from it when it is chosen again.
//
// Interrupts: nothing arrives asynchronously. At "interrupt points" (the game enabling interrupts,
// and the scheduler's idle loop) the host clock decides what is due, and the game's own handlers
// are called: the video retrace handler at the field rate and the decrementer (alarm) handler when
// its timer expires. A handler that ends by "loading the interrupted context" (OSLoadContext) comes
// back to the interrupt point through longjmp.
//
// Addresses and offsets are for SF8E01 rev 0 (analysis/symbols.csv); OSThread/OSContext layouts
// are the SDK's (context first; state 0x2C8, priority 0x2D0, queue 0x2DC, link 0x2E0/0x2E4).
#define _GNU_SOURCE
#include "hle.h"
#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <ucontext.h>

#define MSR_EE 0x8000u
#define OS_CURRENT_CONTEXT 0x800000D4u
#define OS_CURRENT_THREAD  0x800000E4u
#define RUN_QUEUE          0x805CBE90u          // OSThreadQueue RunQueue[32]
#define RUN_QUEUE_BITS(c)  ((c)->r[13] - 27056)
#define RUN_QUEUE_HINT(c)  ((c)->r[13] - 27060)
#define RESCHEDULE(c)      ((c)->r[13] - 27064)
#define SWITCH_CALLBACK(c) ((c)->r[13] - 31248)
#define DEFAULT_SWITCH_CALLBACK 0x804B7BA0u
enum { T_STATE = 0x2C8, T_PRIORITY = 0x2D0, T_QUEUE = 0x2DC, T_NEXT = 0x2E0, T_PREV = 0x2E4 };
enum { C_CR = 0x80, C_LR = 0x84, C_SRR0 = 0x198 };
enum { ST_READY = 1, ST_RUNNING = 2 };
#define EXCEPTION_TABLE 0x80003000u             // handlers by exception number; 8 = decrementer
#define INTERRUPT_TABLE 0x80003040u             // handlers by interrupt number; 24 = video
#define VI_DI0          0xCC002030u             // display interrupt 0: 0x8000 = raised, 0x1000 = enabled

void hw_tick(void);         // rt/hw.c: registers that change with time
void fn_804b1170(CPU *c);   // OSSetCurrentContext
void fn_804b83c0(CPU *c);   // __OSReschedule
void ios_deliver(CPU *c);
int ios_pending(void);
extern u32 wii_scratch_addr;                    // boot.c: 0x1000 bytes of guest memory for the runtime

typedef struct IrqFrame { jmp_buf jb; struct IrqFrame *prev; } IrqFrame;
typedef struct Co {
    u32 thread;             // guest OSThread, 0 until known
    CPU *cpu;
    ucontext_t uc;
    IrqFrame *irq;          // interrupt points this coroutine is inside of
    int in_irq;
    u32 entry, exit_lr;
} Co;
static Co g_co[128];
static int g_nco;
static Co *g_cur;

static u64 now_ns(void)
{
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (u64)ts.tv_sec * 1000000000ull + (u64)ts.tv_nsec;
}

static Co *co_get(CPU *c)
{
    if (!c->host) {                             // the coroutine the program started on
        Co *co = &g_co[g_nco++];
        co->cpu = c; co->thread = rd32(OS_CURRENT_THREAD);
        c->host = co; g_cur = co;
    }
    return (Co *)c->host;
}

static void co_entry(void)
{
    Co *co = g_cur; CPU *c = co->cpu;
    ppc_call_indirect(c, co->entry);
    ppc_call_indirect(c, co->exit_lr);          // the thread function returned: OSExitThread(result)
    hle_log("thread 0x%08x ran past its exit", co->thread);
    abort();
}

static Co *co_create(CPU *from, u32 thread)
{
    if (g_nco == 128) { hle_log("out of coroutine slots"); abort(); }
    Co *co = &g_co[g_nco++];
    CPU *n = calloc(1, sizeof *n);
    size_t stack = 1u << 20;
    void *mem = mmap(NULL, stack, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK, -1, 0);
    if (!n || mem == MAP_FAILED) { hle_log("no memory for a thread"); abort(); }
    n->msr = from->msr | MSR_EE; n->fpscr = from->fpscr;
    memcpy(n->gqr, from->gqr, sizeof n->gqr); memcpy(n->spr, from->spr, sizeof n->spr);
    for (int i = 0; i < 32; i++) n->r[i] = rd32(thread + 4 * (u32)i);     // OSCreateThread set r1, r2, r13, r3
    cr_set(n, rd32(thread + C_CR), 0xFF);
    n->lr = rd32(thread + C_LR);
    n->host = co;
    co->thread = thread; co->cpu = n; co->entry = rd32(thread + C_SRR0); co->exit_lr = n->lr;
    getcontext(&co->uc);
    co->uc.uc_stack.ss_sp = mem; co->uc.uc_stack.ss_size = stack; co->uc.uc_link = NULL;
    makecontext(&co->uc, co_entry, 0);
    hle_log("thread 0x%08x starts at 0x%08x (stack 0x%08x, priority %d)", thread, co->entry, n->r[1], (s32)rd32(thread + T_PRIORITY));
    return co;
}

static void guest_call1(CPU *c, void (*fn)(CPU *), u32 a0)
{
    u32 lr = c->lr;
    c->r[3] = a0; fn(c);
    c->lr = lr;
}

// ---- interrupt points ----
static u64 g_vsync_next, g_dec_deadline;
static int g_gpu_finish, g_gpu_token;
#define GX_FINISH_HANDLER 0x8049ED88u           // the game's PE-finish (GXDrawDone) interrupt handler
#define GX_TOKEN_HANDLER  0x8049ECC0u           // the game's PE-token (GXSetDrawSync) interrupt handler
#define CP_HANDLER        0x8049C910u           // the game's command-processor interrupt handler (FIFO, breakpoint)
unsigned long long hle_breakpoints;
void hle_raise_gpu_finish(void) { g_gpu_finish = 1; }
void hle_raise_gpu_token(void) { g_gpu_token = 1; }

// audio: the DSP library's interrupt handler, and the AI library's DMA handler (somewhere in the AI code)
#define DSP_HANDLER 0x804900E0u
#define AID_HANDLER_LO 0x80487A00u
#define AID_HANDLER_HI 0x80487F20u
int dsp_irq_take(void);
static u64 g_aidma_next;
static u32 g_aid_handler, g_aid_n;
unsigned long long hle_aidma;
// first interrupt-table entry whose handler lies in [lo, hi); its number in *n
static u32 find_handler(u32 lo, u32 hi, u32 *n)
{
    for (u32 i = 0; i < 32; i++) {
        u32 h = rd32(0x80003040u + 4 * i);
        if (h >= lo && h < hi) { *n = i; return h; }
    }
    return 0;
}
static const u64 FIELD_NS = 16683333ull;        // NTSC field: 59.94 Hz
unsigned long long hle_vsyncs, hle_alarms;

static void deliver(CPU *c, u32 handler, u32 number)
{
    Co *co = co_get(c);
    u32 r[32], lr = c->lr, ctr = c->ctr, msr = c->msr; u8 cr[8], ca = c->ca, so = c->so, ov = c->ov;
    memcpy(r, c->r, sizeof r); memcpy(cr, c->cr, sizeof cr);
    IrqFrame fr; fr.prev = co->irq; co->irq = &fr;
    c->msr &= ~MSR_EE;
    if (!setjmp(fr.jb)) {
        c->r[3] = number; c->r[4] = rd32(OS_CURRENT_CONTEXT);
        ppc_call_indirect(c, handler);
    }
    co->irq = fr.prev;
    memcpy(c->r, r, sizeof r); memcpy(c->cr, cr, sizeof cr);
    c->lr = lr; c->ctr = ctr; c->msr = msr; c->ca = ca; c->so = so; c->ov = ov;
}

// Delivers what is due. idle: called from the scheduler's idle loop (no reschedule needed after).
void hle_interrupt_point(CPU *c, int idle)
{
    Co *co = co_get(c);
    if (co->in_irq) return;
    // An interrupt preserves every register of the interrupted code. That matters at loop back-edges,
    // where volatile registers are live (found by co-simulation: r0 was lost in the middle of inflate).
    // Everything up to the SPR array is saved here and restored on the way out; SPRs and the host
    // pointer are left alone (handlers legitimately change them, e.g. the decrementer).
    struct { u8 bytes[offsetof(CPU, spr)]; } saved;
    memcpy(&saved, c, sizeof saved);
    u64 now = now_ns();
    int any = 0;
    hw_tick();
    co->in_irq = 1;
    if (!g_vsync_next) g_vsync_next = now + FIELD_NS;
    if (now >= g_vsync_next) {
        g_vsync_next = now - g_vsync_next > 5 * FIELD_NS ? now + FIELD_NS : g_vsync_next + FIELD_NS;
        u32 h = rd32(INTERRUPT_TABLE + 4 * 24);
        if (h && (rd16(VI_DI0) & 0x1000)) {
            wr16(VI_DI0, rd16(VI_DI0) | 0x8000);
            deliver(c, h, 24); hle_vsyncs++; any = 1;
        }
    }
    if (g_dec_deadline && now >= g_dec_deadline) {
        g_dec_deadline = 0;
        u32 h = rd32(EXCEPTION_TABLE + 4 * 8);
        if (h) { deliver(c, h, 8); hle_alarms++; any = 1; }
    }
    if (c->msr & MSR_EE || idle) {
        // CP FIFO breakpoint: the null GPU reads the FIFO instantly, so an armed breakpoint (control bits
        // 0x02 enable + 0x20 interrupt) is reached at once; the game's CP handler then calls its callback
        u32 cp = rd32(c->r[13] - 27460);                     // CP register block the SDK uses
        if (cp && (rd16(cp + 2) & 0x22) == 0x22) {
            u32 n; u32 h = find_handler(CP_HANDLER, CP_HANDLER + 1, &n);
            if (h) {
                wr16(cp, (rd16(cp) & ~0x03u) | 0x10);          // status: breakpoint reached, no over/underflow
                deliver(c, h, n); any = 1; hle_breakpoints++;
                wr16(cp, rd16(cp) & ~0x10u);
                if ((rd16(cp + 2) & 0x22) == 0x22) {          // the handler did not disarm it: do not loop on it
                    hle_note_once("CP breakpoint still armed after the game's handler ran; disarming it");
                    wr16(cp + 2, rd16(cp + 2) & ~0x22u);
                }
            } else hle_note_once("CP breakpoint armed but the game has no CP handler in the interrupt table");
        }
    }
    if (g_gpu_token && (c->msr & MSR_EE || idle)) {           // PE token: the game's draw-sync callback runs from it
        g_gpu_token = 0;
        u32 n; u32 h = find_handler(GX_TOKEN_HANDLER, GX_TOKEN_HANDLER + 1, &n);
        if (h) { deliver(c, h, n); any = 1; }
        else hle_note_once("GPU token reached but the game has no token handler in the interrupt table");
    }
    if (g_gpu_finish && (c->msr & MSR_EE || idle)) {          // PE finish: handler installed in the interrupt table
        g_gpu_finish = 0;
        u32 h = 0, n;
        for (n = 0; n < 32; n++) if ((h = rd32(INTERRUPT_TABLE + 4 * n)) == GX_FINISH_HANDLER) break;
        if (n < 32) { deliver(c, h, n); any = 1; }
        else hle_note_once("GPU finish requested but the game has no handler for it in the interrupt table");
    }
    if (c->msr & MSR_EE || idle) {
        // audio DMA: the AI asks for the next block every (length / sample rate); AX builds its frames on it
        u16 ctl = rd16(0xCC005036u);
        if (ctl & 0x8000) {
            u32 bytes = (u32)(ctl & 0x7FFF) * 32u;
            u32 rate = (rd32(0xCD006C00u) & 0x40) ? 32000u : 48000u;      // AICR.AIDFR (Wii): 1 = 32 kHz
            u64 period = bytes ? (u64)bytes / 4u * 1000000000ull / rate : 5000000ull;
            if (!g_aidma_next) g_aidma_next = now + period;
            if (now >= g_aidma_next) {
                g_aidma_next = now - g_aidma_next > 8 * period ? now + period : g_aidma_next + period;
                if (!g_aid_handler) g_aid_handler = find_handler(AID_HANDLER_LO, AID_HANDLER_HI, &g_aid_n);
                if (g_aid_handler) {
                    wr16(0xCC00500Au, rd16(0xCC00500Au) | 0x08);
                    deliver(c, g_aid_handler, g_aid_n); hle_aidma++; any = 1;
                }
            }
        } else g_aidma_next = 0;
        if (dsp_irq_take()) {
            u32 n; u32 h = find_handler(DSP_HANDLER, DSP_HANDLER + 1, &n);
            if (h) { deliver(c, h, n); any = 1; }
            else hle_note_once("DSP interrupt raised but the game has no DSP handler installed");
        }
    }
    if (ios_pending()) { ios_deliver(c); any = 1; }
    co->in_irq = 0;
    if (any && !idle) guest_call1(c, fn_804b83c0, 0);      // a handler may have woken a higher-priority thread
    memcpy(c, &saved, sizeof saved);
}

int ppc_loop_budget = 1 << 14;
void hw_tick(void);                  // rt/hw.c: registers that change with time
static unsigned long long g_backedges, g_backedges_ee;
void ppc_backedge(CPU *c)
{
    ppc_loop_budget = 1 << 14;
    hw_tick();
    g_backedges++;
    if (c->msr & MSR_EE) g_backedges_ee++;
    if (g_backedges == 20000)       // a loop that has gone around ~330 million times
        hle_log("loop budget exhausted 20000 times (%llu with interrupts enabled), msr 0x%08x, lr 0x%08x, %llu retraces, %llu alarms",
                g_backedges_ee, c->msr, c->lr, hle_vsyncs, hle_alarms);
    if (c->msr & MSR_EE) hle_interrupt_point(c, 0);
}

HLE(8048fc30) /* void PPCMtdec(u32 ticks): the alarm system arms the decrementer */
{
    u32 ticks = ARG(0);
    c->spr[22] = ticks;
    g_dec_deadline = now_ns() + (u64)ticks * 1000000000ull / 60750000ull;      // time base: 60.75 MHz
}

HLE(804b1260) /* void OSLoadContext(OSContext *ctx): only reached at the end of an interrupt handler */
{
    Co *co = co_get(c);
    if (co->irq) longjmp(co->irq->jb, 1);
    hle_log("OSLoadContext(0x%08x) outside an interrupt handler (lr 0x%08x): no native meaning", ARG(0), c->lr);
    abort();
}

// ---- the scheduler ----
static void set_run(CPU *c, u32 t)
{
    u32 pri = rd32(t + T_PRIORITY), q = RUN_QUEUE + 8 * pri, tail = rd32(q + 4);
    if (tail) wr32(tail + T_NEXT, t); else wr32(q, t);
    wr32(t + T_PREV, tail); wr32(t + T_NEXT, 0); wr32(q + 4, t);
    wr32(t + T_QUEUE, q);
    wr32(RUN_QUEUE_BITS(c), rd32(RUN_QUEUE_BITS(c)) | (1u << (31 - pri)));
}

HLE(804b8190) /* OSThread *SelectThread(BOOL yield) */
{
    u32 yield = ARG(0);
    if ((s32)rd32(RESCHEDULE(c)) > 0) RET(0);
    u32 cur = rd32(OS_CURRENT_THREAD);
    if (rd32(OS_CURRENT_CONTEXT) != cur) RET(0);           // inside a handler or the idle loop
    Co *me = co_get(c);
    if (!me->thread) me->thread = cur;
    if (cur && rd16(cur + T_STATE) == ST_RUNNING) {
        if (!yield) {
            u32 bits = rd32(RUN_QUEUE_BITS(c));
            s32 best = bits ? __builtin_clz(bits) : 32;
            if ((s32)rd32(cur + T_PRIORITY) <= best) RET(0);
        }
        wr16(cur + T_STATE, ST_READY);
        set_run(c, cur);
    }
    wr32(OS_CURRENT_THREAD, 0);
    if (rd32(RUN_QUEUE_BITS(c)) == 0) {                    // idle: wait for a handler to make a thread ready
        guest_call1(c, fn_804b1170, wii_scratch_addr);     // OSSetCurrentContext(&IdleContext)
        u32 msr = c->msr;
        u64 idle_since = now_ns(); int warned = 0;
        while (rd32(RUN_QUEUE_BITS(c)) == 0) {
            c->msr |= MSR_EE;
            u64 now = now_ns(), due = g_vsync_next ? g_vsync_next : now + FIELD_NS;
            if (g_dec_deadline && g_dec_deadline < due) due = g_dec_deadline;
            if (due > now && !ios_pending()) {
                u64 wait = due - now; if (wait > 2000000ull) wait = 2000000ull;
                struct timespec ts = {0, (long)wait}; nanosleep(&ts, NULL);
            }
            hle_interrupt_point(c, 1);
            if (!warned && now_ns() - idle_since > 3000000000ull) {
                warned = 1;
                hle_log("scheduler idle for 3 s: video handler 0x%08x (enabled %d), alarm handler 0x%08x (armed %d), %llu retraces, %llu alarms, %llu audio DMA so far",
                        rd32(INTERRUPT_TABLE + 96), (rd16(VI_DI0) & 0x1000) != 0, rd32(EXCEPTION_TABLE + 32), g_dec_deadline != 0, hle_vsyncs, hle_alarms, hle_aidma);
                for (u32 i = 0; i < 32; i++) if (rd32(INTERRUPT_TABLE + 4 * i)) hle_log("  interrupt %u -> 0x%08x", i, rd32(INTERRUPT_TABLE + 4 * i));
            }
        }
        c->msr = msr & ~MSR_EE;
    }
    wr32(RUN_QUEUE_HINT(c), 0);
    u32 bits = rd32(RUN_QUEUE_BITS(c));
    u32 pri = (u32)__builtin_clz(bits), q = RUN_QUEUE + 8 * pri;
    u32 next = rd32(q), after = rd32(next + T_NEXT);       // remove the head of the best queue
    if (after) wr32(after + T_PREV, 0); else { wr32(q + 4, 0); wr32(RUN_QUEUE_BITS(c), bits & ~(1u << (31 - pri))); }
    wr32(q, after);
    wr32(next + T_QUEUE, 0);
    wr16(next + T_STATE, ST_RUNNING);
    wr32(OS_CURRENT_THREAD, next);
    u32 cb = rd32(SWITCH_CALLBACK(c));
    if (cb && cb != DEFAULT_SWITCH_CALLBACK) { u32 lr = c->lr; c->r[3] = cur; c->r[4] = next; ppc_call_indirect(c, cb); c->lr = lr; }
    guest_call1(c, fn_804b1170, next);                     // OSSetCurrentContext(&next->context)
    if (next != me->thread) {
        Co *to = NULL;
        for (int i = 0; i < g_nco; i++) if (g_co[i].thread == next) to = &g_co[i];
        if (!to) to = co_create(c, next);
        g_cur = to;
        swapcontext(&me->uc, &to->uc);                     // ... and back here when this thread is chosen again
    }
    RET(next);
}

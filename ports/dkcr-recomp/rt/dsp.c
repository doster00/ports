// Audio DSP, as the SDK's DSP library sees it. The game keeps its whole audio stack translated (AX,
// AXFX, the DSP task manager); only the four mailbox primitives are native and talk to this model.
//
// What the console's DSP does, and this model reproduces:
//  - after reset its boot ROM posts 0x8071FEED, then takes five (command, value) pairs that describe
//    the microcode to load (0x80F3A001 RAM address, 0x80F3C002 IRAM address, 0x80F3A002 length,
//    0x80F3B002 DRAM, 0x80F3D001 entry point) and starts it;
//  - the AX microcode greets with DSP_INIT, then for every audio frame takes a command list
//    (0xBABE0000 | size, then its address), processes it, and answers DSP_YIELD; the CPU's task
//    manager replies 0xCDD10000 (resume) and the microcode confirms with DSP_RESUME.
// Each greeting/answer raises the DSP interrupt; the game's handler (fn_804900e0) reads it.
//
// STAGE A (this file): the protocol and the interrupts only. The command lists are not executed yet,
// so the output buffers stay silent and no voice changes state. STAGE B: execute them (mixer).
#include "hle.h"
#include <stdio.h>

enum { DSP_INIT = 0xDCD10000u, DSP_RESUME = 0xDCD10001u, DSP_YIELD = 0xDCD10002u, DSP_DONE = 0xDCD10003u,
       DSP_SYNC = 0xDCD10004u };
enum { MAIL_RESUME = 0xCDD10000u, MAIL_NEW_UCODE = 0xCDD10001u, MAIL_RESET = 0xCDD10002u,
       MAIL_CONTINUE = 0xCDD10003u };
enum { ST_ROM, ST_AX, ST_UPLOAD };

#define DSPCR 0xCC00500Au             // control: 0x08 AI DMA interrupt, 0x80 DSP interrupt (bits set = pending)

static u32 g_q[64]; static int g_qh, g_qn;   // DSP -> CPU mails
static int g_state = ST_ROM, g_greeted;
static u32 g_boot_cmd, g_boot[5];             // ROM / new-ucode upload: last command and the values received
static u32 g_cmdlist_size; static int g_want_addr;
static int g_irq;
unsigned long long dsp_frames;

static void push(u32 m, int irq)
{
    if (g_qn == 64) { hle_log("DSP: outgoing mailbox overflow, mail 0x%08x dropped", m); return; }
    g_q[(g_qh + g_qn++) & 63] = m;
    if (irq) { g_irq = 1; wr16(DSPCR, rd16(DSPCR) | 0x80); }
}

int dsp_irq_take(void) { int r = g_irq; g_irq = 0; return r; }

static void boot_value(u32 v)
{
    switch (g_boot_cmd) {
    case 0x80F3A001u: g_boot[0] = v; break;   // microcode in main RAM
    case 0x80F3C002u: g_boot[1] = v; break;   // destination in IRAM
    case 0x80F3A002u: g_boot[2] = v; break;   // length in bytes
    case 0x80F3B002u: g_boot[3] = v; break;   // DRAM
    case 0x80F3D001u:                         // entry point: the microcode starts
        g_boot[4] = v;
        {
            u32 sum = 0, a = g_boot[0], n = g_boot[2];
            for (u32 i = 0; i + 4 <= n && i < 0x10000; i += 4) sum = sum * 31 + rd32(a + i);
            hle_log("DSP: microcode started: %u bytes from 0x%08x to IRAM 0x%04x, entry 0x%04x, checksum 0x%08x",
                    n, a, g_boot[1], v, sum);
        }
        g_state = ST_AX;
        push(DSP_INIT, 1);
        break;
    default:
        hle_log("DSP: unexpected boot value 0x%08x after command 0x%08x", v, g_boot_cmd);
    }
    g_boot_cmd = 0;
}

static void mail_in(u32 m)
{
    if (g_state == ST_ROM || g_state == ST_UPLOAD) {
        if (g_boot_cmd) boot_value(m);
        else if ((m & 0xFFFF0000u) == 0x80F30000u) g_boot_cmd = m;
        else hle_log("DSP ROM: mail 0x%08x ignored", m);
        return;
    }
    if (g_want_addr) {                         // second half of a command list announcement
        g_want_addr = 0;
        if (dsp_frames < 3) hle_log("DSP: command list of %u bytes at 0x%08x (not executed yet)", g_cmdlist_size * 2, m);
        dsp_frames++;
        push(DSP_YIELD, 1);
        return;
    }
    if ((m & 0xFFFF0000u) == 0xBABE0000u) { g_cmdlist_size = m & 0xFFFF; g_want_addr = 1; return; }
    switch (m) {
    case MAIL_RESUME:    push(DSP_RESUME, 1); return;
    case MAIL_NEW_UCODE: hle_log("DSP: switching microcode"); g_state = ST_UPLOAD; return;
    case MAIL_RESET:     hle_log("DSP: reset to ROM"); g_state = ST_ROM; g_greeted = 0; return;
    case MAIL_CONTINUE:  return;
    }
    hle_log("DSP: unknown mail 0x%08x from the CPU", m);
}

// ---- the SDK's DSP mailbox primitives ----
HLE(8048fdf0) /* u32 DSPCheckMailToDSP(void): bit 15 = the DSP has not read the last mail yet */ { RET(0); }
HLE(8048fe00) /* u32 DSPCheckMailFromDSP(void): bit 15 = a mail is waiting */
{
    if (g_state == ST_ROM && !g_greeted && !g_qn) { g_greeted = 1; push(0x8071FEEDu, 0); }
    RET(g_qn ? (g_q[g_qh] >> 16) | 0x8000u : 0);
}
HLE(8048fe10) /* u32 DSPReadMailFromDSP(void) */
{
    if (!g_qn) { hle_note_once("DSPReadMailFromDSP with no mail waiting"); RET(0); }
    u32 m = g_q[g_qh]; g_qh = (g_qh + 1) & 63; g_qn--;
    RET(m);
}
HLE(8048fe30) /* void DSPSendMailToDSP(u32 mail) */ { mail_in(ARG(0)); }

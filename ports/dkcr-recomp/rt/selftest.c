// Build check and first smoke test: loads the DOL into guest memory and runs the compiler's own
// register save/restore helpers and a memory fill through the translated code, where the right
// answer is known without the game running.
#include "ppc.h"
#include <stdio.h>
#include <stdlib.h>

#define _GNU_SOURCE
#include <signal.h>
#include <unistd.h>

static CPU *g_cpu;
static void on_alarm(int sig)
{
    (void)sig;
    fprintf(stderr, "[selftest] still running after the time limit: lr 0x%08x ctr 0x%08x r1 0x%08x r3 0x%08x msr 0x%08x (EE %d)\n",
            g_cpu->lr, g_cpu->ctr, g_cpu->r[1], g_cpu->r[3], g_cpu->msr, (g_cpu->msr & 0x8000) != 0);
    ppc_trace_dump(48);
    // guest call stack: each PowerPC frame starts with the caller's r1 (back chain); the saved LR of
    // a frame's function sits at 4 bytes into its caller's frame
    fprintf(stderr, "[selftest] guest stack (return addresses, innermost first):");
    u32 sp = g_cpu->r[1];
    for (int i = 0; i < 40 && sp >= 0x80000000u && sp < 0x81800000u; i++) {
        u32 next = rd32(sp);
        if (next <= sp || next >= 0x81800000u) break;
        fprintf(stderr, " %08x", rd32(next + 4));
        sp = next;
    }
    fprintf(stderr, "\n");
    _exit(3);
}

#include <execinfo.h>
static void on_segv(int sig, siginfo_t *si, void *uc)
{
    (void)uc;
    fprintf(stderr, "[selftest] signal %d at host address %p (guest-mapped offset 0x%lx)\n", sig, si->si_addr,
            (unsigned long)((u8 *)si->si_addr - ppc_mem));
    if (g_cpu) fprintf(stderr, "[selftest] main thread cpu: lr 0x%08x r1 0x%08x\n", g_cpu->lr, g_cpu->r[1]);
    void *bt[24]; int n = backtrace(bt, 24);
    backtrace_symbols_fd(bt, n, 2);
    ppc_trace_dump(30);
    _exit(4);
}

int wii_boot_setup(const char *sysdir);
int di_init(const char *root);
int ppc_init(void);
ppc_fn ppc_lookup(u32 addr);
extern const unsigned ppc_func_count;

static int load_dol(const char *path, u32 *entry)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return -1; }
    u8 h[0x100];
    if (fread(h, 1, sizeof h, f) != sizeof h) { fclose(f); return -1; }
#define BE(o) (((u32)h[o] << 24) | ((u32)h[(o) + 1] << 16) | ((u32)h[(o) + 2] << 8) | h[(o) + 3])
    // the bss range of a DOL spans the small-data sections (.sdata/.sdata2): clear it first, then load
    memset(MA(BE(0xD8)), 0, BE(0xDC));
    for (int i = 0; i < 18; i++) {
        u32 off = BE(i * 4), addr = BE(0x48 + i * 4), size = BE(0x90 + i * 4);
        if (!size) continue;
        fseek(f, off, SEEK_SET);
        if (fread(MA(addr), 1, size, f) != size) { fclose(f); return -1; }
    }
    *entry = BE(0xE0);
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s main.dol [hex function address]\n", argv[0]); return 2; }
    u32 entry;
    if (ppc_init() || load_dol(argv[1], &entry)) return 1;
    {   // boot.bin, bi2.bin and fst.bin sit next to main.dol in an extracted disc
        char dir[1024];
        snprintf(dir, sizeof dir, "%s", argv[1]);
        char *slash = strrchr(dir, '/');
        if (slash) *slash = 0; else snprintf(dir, sizeof dir, ".");
        if (wii_boot_setup(dir)) { fprintf(stderr, "boot environment: missing boot.bin/bi2.bin/fst.bin in %s\n", dir); return 1; }
        char *s2 = strrchr(dir, '/');     // DATA/sys -> DATA: the partition root
        if (s2) *s2 = 0;
        if (di_init(dir)) { fprintf(stderr, "disc: cannot build the partition from %s\n", dir); return 1; }
    }
    printf("%u translated functions; entry 0x%08x %s\n", ppc_func_count, entry, ppc_lookup(entry) ? "is translated" : "MISSING");
    if (argc > 2) {      // run one function with zeroed registers and a stack, print r3
        static CPU cpu;
        u32 a = (u32)strtoul(argv[2], NULL, 16);
        ppc_fn fn = ppc_lookup(a);
        if (!fn) { printf("0x%08x is not a function\n", a); return 1; }
        cpu.r[1] = 0x80700000u;
        g_cpu = &cpu;
        {
            static char altstack[1 << 16];
            stack_t ss = { .ss_sp = altstack, .ss_size = sizeof altstack };
            sigaltstack(&ss, NULL);
            struct sigaction sa = { 0 };
            sa.sa_sigaction = on_segv; sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
            sigaction(SIGSEGV, &sa, NULL); sigaction(SIGBUS, &sa, NULL); sigaction(SIGFPE, &sa, NULL);
        }
        signal(SIGALRM, on_alarm);
        alarm(getenv("SELFTEST_SECS") ? (unsigned)atoi(getenv("SELFTEST_SECS")) : 5);
        for (int i = 3; i < argc - 3 + 3 && i < 11; i++) if (argv[i]) cpu.r[i] = (u32)strtoul(argv[i], NULL, 16);
        fn(&cpu);
        printf("fn_%08x returned: r3 = 0x%08x, r4 = 0x%08x\n", a, cpu.r[3], cpu.r[4]);
    }
    return 0;
}

// HD_TRACE=1: every function the guest imports from the host goes through a small stub that logs
// its name (the first calls only) and then jumps to the real one. Used to see where the game stops.
//
// Each table entry is replaced by a 32-byte stub:  ldr x17,[entry]; ldr x16,[common]; br x16.
// hd_trace_common saves the argument registers, calls hd_trace_log(entry, x0, x1, x2), restores
// them and tail-jumps to the real function, so the guest sees nothing (variadic and stack
// arguments are untouched: sp is the same when the real function starts).
#include "hd.h"
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>
#include <signal.h>
#include <vector>

struct TraceEnt { const char *name; uintptr_t target; int calls; int pad; };

extern "C" void hd_trace_common(void);

asm(R"(
.text
.global hd_trace_common
hd_trace_common:
    stp x29, x30, [sp, #-176]!
    mov x29, sp
    stp x0, x1, [sp, #16]
    stp x2, x3, [sp, #32]
    stp x4, x5, [sp, #48]
    stp x6, x7, [sp, #64]
    str x8, [sp, #80]
    str x17, [sp, #88]
    stp q0, q1, [sp, #96]
    stp q2, q3, [sp, #128]
    mov x3, x2
    mov x2, x1
    mov x1, x0
    mov x0, x17
    ldp x5, x4, [sp]
    bl hd_trace_log
    ldr x17, [sp, #88]
    ldp x0, x1, [sp, #16]
    ldp x2, x3, [sp, #32]
    ldp x4, x5, [sp, #48]
    ldp x6, x7, [sp, #64]
    ldr x8, [sp, #80]
    ldp q0, q1, [sp, #96]
    ldp q2, q3, [sp, #128]
    ldr x16, [x17, #8]
    ldp x29, x30, [sp], #176
    br x16
)");

// a readable C string at p, or "" (process_vm_readv fails with EFAULT instead of faulting)
static const char *peek(uint64_t p, char *out, size_t n)
{
    out[0] = 0;
    if (p < 0x10000) return out;
    size_t room = 4096 - (p & 4095);   // stay inside the page
    if (room > n - 1) room = n - 1;
    iovec l = {out, room}, r = {(void *)p, room};
    ssize_t got = process_vm_readv(getpid(), &l, 1, &r, 1, 0);
    if (got <= 0) return out;
    out[got] = 0;
    for (ssize_t i = 0; i < got; i++) {
        unsigned char c = out[i];
        if (c == 0) return out;
        if (c < 32 || c > 126) { out[i] = 0; return i >= 2 ? out : (out[0] = 0, out); }
    }
    return out;
}

static bool is_path_fn(const char *n)
{
    static const char *const names[] = {"fopen", "fopen64", "open", "open64", "openat", "access", "stat", "stat64", "lstat",
        "dlopen", "getenv", "opendir", "mkdir", "unlink", "rename", "realpath", "pthread_setname_np", "dlsym",
        "__android_log_write", "__system_property_get", "fstatat", "statfs", "readlink", "setenv", "strstr", "puts",
        "syslog", "perror", NULL};
    for (int i = 0; names[i]; i++) if (!strcmp(n, names[i])) return true;
    return false;
}
static bool always(const char *n)
{
    static const char *const names[] = {"pthread_create", "pthread_exit", "exit", "_exit", "abort", "__assert2", "raise",
        "kill", "tgkill", "longjmp", "siglongjmp", "__android_log_assert", "dlopen", "fopen", "open", "openat",
        "ANativeWindow_fromSurface", "vkCreateAndroidSurfaceKHR", "vkCreateDevice", "vkCreateSwapchainKHR",
        "AAudio_createStreamBuilder", "AAudioStreamBuilder_openStream", "AAudioStream_requestStart", NULL};
    for (int i = 0; names[i]; i++) if (!strcmp(n, names[i])) return true;
    return false;
}

static int g_lines;

// the last calls of every thread, dumped on SIGUSR1 (kill -USR1 <pid>) to see where a hang is.
// lr = the guest's return address, fp = its frame pointer (x29) at the call: the dump walks the
// frame chain from there (the iOS code always keeps frame records).
struct RingEnt { long tid; const char *name; uint64_t a0, a1, a2, lr, fp; };
static RingEnt g_ring[8192];
static unsigned g_ring_pos;

struct MapEnt { uintptr_t lo, hi, off; char path[96]; };
static MapEnt g_maps[512];
static int g_nmaps;
static void load_maps(void)
{
    g_nmaps = 0;
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f) && g_nmaps < 512) {
        unsigned long lo, hi, off; char perm[8]; int pos = 0;
        if (sscanf(line, "%lx-%lx %7s %lx %*s %*s %n", &lo, &hi, perm, &off, &pos) < 4 || perm[2] != 'x') continue;
        MapEnt &m = g_maps[g_nmaps++];
        m.lo = lo; m.hi = hi; m.off = off;
        const char *p = pos ? line + pos : "";
        const char *slash = strrchr(p, '/');
        snprintf(m.path, sizeof m.path, "%s", slash ? slash + 1 : (*p && *p != '\n' ? p : "anon"));
        m.path[strcspn(m.path, "\n")] = 0;
    }
    fclose(f);
}
// "libhades.so+0x1234" (file offset) or "anon@7f8fbac000+0x1234" (the Mach-O image is anonymous memory)
static const char *where(uint64_t a, char *out, size_t n)
{
    for (int i = 0; i < g_nmaps; i++) {
        MapEnt &m = g_maps[i];
        if (a >= m.lo && a < m.hi) {
            if (!strcmp(m.path, "anon")) snprintf(out, n, "anon@%lx+0x%lx", (unsigned long)m.lo, (unsigned long)(a - m.lo));
            else snprintf(out, n, "%s+0x%lx", m.path, (unsigned long)(a - m.lo + m.off));
            return out;
        }
    }
    snprintf(out, n, "0x%lx", (unsigned long)a);
    return out;
}
static bool peek64(uint64_t p, uint64_t *v)
{
    iovec l = {v, 8}, r = {(void *)p, 8};
    return p >= 0x10000 && !(p & 7) && process_vm_readv(getpid(), &l, 1, &r, 1, 0) == 8;
}

void hd_cond_dump(void);   // libc_extra.cpp
static void dump_ring(int)
{
    load_maps();
    char w[128];
    unsigned end = __atomic_load_n(&g_ring_pos, __ATOMIC_ACQUIRE);
    unsigned start = end > 8192 ? end - 8192 : 0;
    fprintf(HD_OUT, "[trace] ---- last calls, oldest first (%u total) ----\n", end);
    // per thread: its last 12 calls
    long tids[64]; int nt = 0;
    for (unsigned i = start; i < end; i++) {
        long t = g_ring[i % 8192].tid; bool seen = false;
        for (int k = 0; k < nt; k++) if (tids[k] == t) seen = true;
        if (!seen && nt < 64) tids[nt++] = t;
    }
    for (int k = 0; k < nt; k++) {
        fprintf(HD_OUT, "[trace] thread %ld:\n", tids[k]);
        int shown = 0; unsigned first = end;
        for (unsigned i = end; i > start && shown < 12; i--) {
            RingEnt &r = g_ring[(i - 1) % 8192];
            if (r.tid != tids[k]) continue;
            first = i - 1; shown++;
        }
        const RingEnt *last = NULL;
        for (unsigned i = first; i < end; i++) {
            RingEnt &r = g_ring[i % 8192];
            if (r.tid != tids[k]) continue;
            fprintf(HD_OUT, "[trace]    %s(0x%lx, 0x%lx, 0x%lx) from %s\n", r.name, (unsigned long)r.a0, (unsigned long)r.a1,
                    (unsigned long)r.a2, where(r.lr, w, sizeof w));
            last = &r;
        }
        if (!last) continue;
        // the frame chain above the last call: [fp] = caller's fp, [fp+8] = its return address
        fprintf(HD_OUT, "[trace]    stack: %s", where(last->lr, w, sizeof w));
        uint64_t fp = last->fp;
        for (int d = 0; d < 24; d++) {
            uint64_t next, ret;
            if (!peek64(fp, &next) || !peek64(fp + 8, &ret) || !ret) break;
            fprintf(HD_OUT, " < %s", where(ret & 0x0000ffffffffffffULL, w, sizeof w));
            if (next <= fp) break;
            fp = next;
        }
        fprintf(HD_OUT, "\n");
    }
    for (int i = 0; i < g_nmaps; i++)
        fprintf(HD_OUT, "[trace] map %lx-%lx off %lx %s\n", (unsigned long)g_maps[i].lo, (unsigned long)g_maps[i].hi,
                (unsigned long)g_maps[i].off, g_maps[i].path);
    hd_cond_dump();
    fflush(HD_OUT);
}

extern "C" void hd_trace_log(TraceEnt *e, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t lr, uint64_t fp)
{
    unsigned pos = __atomic_fetch_add(&g_ring_pos, 1, __ATOMIC_RELAXED);
    g_ring[pos % 8192] = {(long)syscall(SYS_gettid), e->name, a0, a1, a2, lr, fp};
    int n = __atomic_add_fetch(&e->calls, 1, __ATOMIC_RELAXED);
    if (n > 2 && !always(e->name)) return;
    if (__atomic_add_fetch(&g_lines, 1, __ATOMIC_RELAXED) > 30000) return;
    char s0[96], s1[96];
    peek(a0, s0, sizeof s0);
    peek(a1, s1, sizeof s1);
    if (is_path_fn(e->name))
        fprintf(HD_OUT, "[trace t%ld] %s #%d (0x%lx \"%s\", 0x%lx \"%s\")\n", (long)syscall(SYS_gettid), e->name, n,
                (unsigned long)a0, s0, (unsigned long)a1, s1);
    else
        fprintf(HD_OUT, "[trace t%ld] %s #%d (0x%lx, 0x%lx, 0x%lx)\n", (long)syscall(SYS_gettid), e->name, n,
                (unsigned long)a0, (unsigned long)a1, (unsigned long)a2);
}

struct Range { uintptr_t lo, hi; };
static std::vector<Range> exec_ranges()
{
    std::vector<Range> v;
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return v;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        unsigned long lo, hi; char perm[8];
        if (sscanf(line, "%lx-%lx %7s", &lo, &hi, perm) == 3 && perm[2] == 'x') v.push_back({lo, hi});
    }
    fclose(f);
    return v;
}

void hd_trace_install(DynLibFunction **tables)
{
    auto ranges = exec_ranges();
    auto in_exec = [&](uintptr_t p) { for (auto &r : ranges) if (p >= r.lo && p < r.hi) return true; return false; };

    size_t count = 0;
    for (int t = 0; tables[t]; t++) for (int j = 0; tables[t][j].symbol; j++) count++;
    size_t bytes = (count * 32 + 4095) & ~4095UL;
    uint8_t *mem = (uint8_t *)mmap(NULL, bytes, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    TraceEnt *ents = new TraceEnt[count]();
    if (mem == MAP_FAILED) { HD_LOG("trace: mmap failed"); return; }

    size_t k = 0, wrapped = 0;
    for (int t = 0; tables[t]; t++) for (int j = 0; tables[t][j].symbol; j++) {
        DynLibFunction &d = tables[t][j];
        if (!in_exec(d.func)) { k++; continue; }   // data symbols (stdout, stack guard...) stay as they are
        ents[k] = {d.symbol, d.func, 0, 0};
        uint32_t *c = (uint32_t *)(mem + k * 32);
        c[0] = 0x58000091;   // ldr x17, #16   (entry at +16)
        c[1] = 0x580000B0;   // ldr x16, #20   (common at +24)
        c[2] = 0xD61F0200;   // br  x16
        c[3] = 0xD503201F;   // nop
        *(uint64_t *)(mem + k * 32 + 16) = (uint64_t)&ents[k];
        *(uint64_t *)(mem + k * 32 + 24) = (uint64_t)&hd_trace_common;
        d.func = (uintptr_t)c;
        wrapped++; k++;
    }
    __builtin___clear_cache((char *)mem, (char *)mem + bytes);
    signal(SIGUSR1, dump_ring);
    HD_LOG("trace: %zu of %zu imports wrapped (kill -USR1 %d dumps the last calls)", wrapped, count, (int)getpid());
}

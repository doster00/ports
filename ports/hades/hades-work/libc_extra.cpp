// libc functions libwelldweller_loader.so imports that gmloader-next's bionic table does not
// carry (first run on the RG52 Mini, 08/11/2026: "Missing: ..."). On aarch64 the kernel ABI
// (O_* flags, ioctl numbers) and these structs (statvfs, Dl_info) are the same in bionic and
// glibc, so they go straight to glibc. dladdr answers for the guest module itself.
#include <SDL2/SDL.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/random.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <setjmp.h>
#include <signal.h>
#include <ucontext.h>
#include <zlib.h>
#include <unistd.h>

#include "platform.h"
#include "so_util.h"
#include "hd.h"
#include "sysconf_compat.h"

extern so_module *hd_loader_mod;      // main.cpp
extern const char *hd_loader_path;    // main.cpp, absolute

static ABI_ATTR int x_open(const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, flags); mode = va_arg(ap, int); va_end(ap); }
    return open(path, flags, mode);
}
static ABI_ATTR int x_openat(int dirfd, const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, flags); mode = va_arg(ap, int); va_end(ap); }
    return openat(dirfd, path, flags, mode);
}
static ABI_ATTR int x_fcntl(int fd, int cmd, ...)
{
    va_list ap; va_start(ap, cmd); uintptr_t arg = va_arg(ap, uintptr_t); va_end(ap);
    return fcntl(fd, cmd, arg);
}
static ABI_ATTR int x_ioctl(int fd, int req, ...)
{
    va_list ap; va_start(ap, req); uintptr_t arg = va_arg(ap, uintptr_t); va_end(ap);
    return ioctl(fd, (unsigned long)(unsigned int)req, arg);
}
static ABI_ATTR int x_statvfs(const char *path, struct statvfs *st) { return statvfs(path, st); }
static ABI_ATTR ssize_t x_getrandom(void *buf, size_t len, unsigned int flags) { return getrandom(buf, len, flags); }
static ABI_ATTR void x_syslog(int prio, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    fprintf(HD_OUT, "[syslog/%d] ", prio); vfprintf(HD_OUT, fmt, ap); fputc('\n', HD_OUT);
    va_end(ap);
}
static ABI_ATTR int x_register_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void), void *dso)
{
    (void)dso;
    return pthread_atfork(prepare, parent, child);
}

// bionic's strerror_r is the POSIX one (int, fills buf); glibc's plain strerror_r is the GNU one
// (returns char*, may leave buf alone). libc++ took garbage from buf and aborted (08/11/2026).
extern "C" int __xpg_strerror_r(int errnum, char *buf, size_t len);
static ABI_ATTR int x_strerror_r(int errnum, char *buf, size_t len) { return __xpg_strerror_r(errnum, buf, len); }

// Condition variables with a clock. gmloader-next bridges bionic's cond/mutex by keeping a pointer
// to a glibc object in their first word (thunks/libc/pthread.cpp), but only for pthread_cond_wait/
// timedwait: pthread_cond_clockwait went to glibc with the raw bionic struct and failed with EINVAL
// ("condition_variable timed_wait failed: Invalid argument", libc++ uses it for steady_clock).
//
// Mutexes/conds, the same representation as gmloader-next (a glibc object's address in the
// bionic struct's first word, created on first use), but any small value counts as "not created
// yet": bionic's static initializers keep the mutex type there (0x4000 recursive, 0x8000 error
// check), and pthread_mutex_trylock, which gmloader-next does not bridge, went to glibc and wrote
// its lock word (1) there - later taken for a pointer (SIGBUS, 08/11/2026). Creation is atomic.
#define NOT_A_HOST_PTR(v) ((uintptr_t)(v) < 0x100000)

// A bionic pthread_mutex_t/pthread_cond_t only needs 4-byte alignment (uint32_t[]), and the game
// puts them at such addresses (SIGBUS in ldar, 10/11/2026: cond at ...804). An 8-byte atomic on
// an address that is not 8-aligned faults on arm64, so for those the slot is read and created
// under one global lock with plain loads/stores instead.
#include <mutex>
static std::mutex g_slot_mu;
static inline bool slot_aligned(void *p) { return ((uintptr_t)p & 7) == 0; }
static inline void *slot_load(void **slot)
{
    if (slot_aligned(slot)) return __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    std::lock_guard<std::mutex> g(g_slot_mu);
    void *v; memcpy(&v, slot, sizeof v); return v;
}
// store `fresh` into *slot unless somebody did already: returns what the slot holds in the end
static inline void *slot_publish(void **slot, void *cur, void *fresh, bool *won)
{
    *won = true;
    if (slot_aligned(slot)) {
        if (!__atomic_compare_exchange_n(slot, &cur, fresh, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { *won = false; return cur; }
        return fresh;
    }
    std::lock_guard<std::mutex> g(g_slot_mu);
    void *now; memcpy(&now, slot, sizeof now);
    if (!NOT_A_HOST_PTR(now)) { *won = false; return now; }
    memcpy(slot, &fresh, sizeof fresh);
    return fresh;
}

static pthread_mutex_t *host_mutex(void *bionic)
{
    pthread_mutex_t **slot = (pthread_mutex_t **)bionic;
    pthread_mutex_t *cur = (pthread_mutex_t *)slot_load((void **)slot);
    if (!NOT_A_HOST_PTR(cur)) return cur;
    uint32_t init = (uint32_t)(uintptr_t)cur;
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    if (init & 0x4000) pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    else if (init & 0x8000) pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutex_t *m = (pthread_mutex_t *)calloc(1, sizeof(pthread_mutex_t));
    pthread_mutex_init(m, &a);
    pthread_mutexattr_destroy(&a);
    bool won;
    pthread_mutex_t *r = (pthread_mutex_t *)slot_publish((void **)slot, (void *)cur, m, &won);
    if (!won) { pthread_mutex_destroy(m); free(m); }   // another thread got there first
    return r;
}

static pthread_cond_t *host_cond(void *bionic)
{
    pthread_cond_t **slot = (pthread_cond_t **)bionic;
    pthread_cond_t *cur = (pthread_cond_t *)slot_load((void **)slot);
    if (!NOT_A_HOST_PTR(cur)) return cur;
    pthread_cond_t *c = (pthread_cond_t *)calloc(1, sizeof(pthread_cond_t));
    pthread_cond_init(c, NULL);
    bool won;
    pthread_cond_t *r = (pthread_cond_t *)slot_publish((void **)slot, (void *)cur, c, &won);
    if (!won) { pthread_cond_destroy(c); free(c); }
    return r;
}

static ABI_ATTR int x_mutex_lock(void *m) { return m ? pthread_mutex_lock(host_mutex(m)) : EINVAL; }
static ABI_ATTR int x_mutex_unlock(void *m) { return m ? pthread_mutex_unlock(host_mutex(m)) : EINVAL; }
static ABI_ATTR int x_mutex_trylock(void *m) { return m ? pthread_mutex_trylock(host_mutex(m)) : EINVAL; }
// per-condition statistics (guest address): who waits, who signals, how long the timeouts are.
// Printed by hd_cond_dump (HD_TRACE=1, kill -USR1) to find the wait a hung game is stuck in.
struct CondStat { void *c; unsigned long waits, timeouts, signals, bcasts; long rel_ms, waiter, signaler; };
static CondStat g_cs[256];
static std::mutex g_cs_mu;
static CondStat *cs_get(void *c)
{
    for (auto &s : g_cs) { if (s.c == c) return &s; if (!s.c) { s.c = c; return &s; } }
    return &g_cs[255];
}
static void cs_note(void *c, int kind, long rel_ms = 0, bool timedout = false)
{
    std::lock_guard<std::mutex> g(g_cs_mu);
    CondStat *s = cs_get(c);
    long tid = (long)syscall(SYS_gettid);
    if (kind == 0) { s->signals++; s->signaler = tid; }
    else if (kind == 1) { s->bcasts++; s->signaler = tid; }
    else { s->waits++; s->waiter = tid; s->rel_ms = rel_ms; if (timedout) s->timeouts++; }
}
void hd_cond_dump(void)
{
    std::lock_guard<std::mutex> g(g_cs_mu);
    for (auto &s : g_cs) if (s.c)
        fprintf(HD_OUT, "[cond %p] waits %lu (timeouts %lu, last timeout %ld ms, by t%ld)  signals %lu  broadcasts %lu (last by t%ld)\n",
                s.c, s.waits, s.timeouts, s.rel_ms, s.waiter, s.signals, s.bcasts, s.signaler);
}
static long rel_ms(clockid_t clk, const struct timespec *t)
{
    struct timespec now; clock_gettime(clk, &now);
    return (t->tv_sec - now.tv_sec) * 1000 + (t->tv_nsec - now.tv_nsec) / 1000000;
}

static ABI_ATTR int x_cond_signal(void *c) { if (!c) return EINVAL; cs_note(c, 0); return pthread_cond_signal(host_cond(c)); }
static ABI_ATTR int x_cond_broadcast(void *c) { if (!c) return EINVAL; cs_note(c, 1); return pthread_cond_broadcast(host_cond(c)); }
static ABI_ATTR int x_cond_wait(void *c, void *m) { cs_note(c, 2); return pthread_cond_wait(host_cond(c), host_mutex(m)); }
static ABI_ATTR int x_cond_timedwait(void *c, void *m, const struct timespec *t)
{
    long r = rel_ms(CLOCK_REALTIME, t);
    int rc = pthread_cond_timedwait(host_cond(c), host_mutex(m), t);
    cs_note(c, 2, r, rc == ETIMEDOUT);
    return rc;
}
static ABI_ATTR int x_cond_clockwait(void *cnd, void *mtx, clockid_t clk, const struct timespec *t)
{
    long r = rel_ms(clk, t);
    int rc = pthread_cond_clockwait(host_cond(cnd), host_mutex(mtx), clk, t);
    cs_note(cnd, 2, r, rc == ETIMEDOUT);
    return rc;
}
static ABI_ATTR int x_cond_timedwait_monotonic(void *cnd, void *mtx, const struct timespec *t)
{
    return x_cond_clockwait(cnd, mtx, CLOCK_MONOTONIC, t);
}
static ABI_ATTR int x_cond_timedwait_relative(void *cnd, void *mtx, const struct timespec *rel)
{
    struct timespec abs;
    clock_gettime(CLOCK_MONOTONIC, &abs);
    abs.tv_sec += rel->tv_sec;
    abs.tv_nsec += rel->tv_nsec;
    if (abs.tv_nsec >= 1000000000L) { abs.tv_sec++; abs.tv_nsec -= 1000000000L; }
    return x_cond_clockwait(cnd, mtx, CLOCK_MONOTONIC, &abs);
}

static bool in_loader(uintptr_t a)
{
    so_module *m = hd_loader_mod;
    if (!m) return false;
    uintptr_t lo = m->base, hi = m->text_base + m->text_size;
    for (int i = 0; i < m->n_data; i++)
        if (m->data_base[i] + m->data_size[i] > hi) hi = m->data_base[i] + m->data_size[i];
    return a >= lo && a < hi;
}

static ABI_ATTR int x_dladdr(const void *addr, Dl_info *info)
{
    so_module *m = hd_loader_mod;
    if (m) {
        if (in_loader((uintptr_t)addr)) {
            info->dli_fname = hd_loader_path;
            info->dli_fbase = (void *)m->base;
            info->dli_sname = NULL;
            info->dli_saddr = NULL;
            return 1;
        }
    }
    return dladdr(addr, info);
}

// gmloader-next's dlopen only knows libEGL/libGL. The guest also opens libm.so / libc.so to look
// up functions: give those the same fake handle, so its dlsym goes to our tables (so_resolve_link).
#define HD_SELF_HANDLE ((void *)0x5E1F)   // dlopen of the guest loader itself

static ABI_ATTR void *x_dlopen(const char *filename, int flags)
{
    (void)flags;
    if (!filename) return (void *)0xDEAD;
    const char *b = strrchr(filename, '/'); b = b ? b + 1 : filename;
    // the loader opens itself to look up its own exports (its shims): answer with its module
    if (!strncmp(b, "libhades", 8)) return HD_SELF_HANDLE;
    static const char *known[] = { "libvulkan", "libm.so", "libc.so", "libdl.so", "libz.so", "liblog.so", "libandroid.so", "libaaudio.so", "libOpenSLES.so" };
    for (const char *k : known)
        if (!strncmp(b, k, strlen(k))) return (void *)0xDEAD;
    HD_LOG("dlopen(\"%s\") -> NULL (not provided)", filename);
    return NULL;
}

static ABI_ATTR void *x_dlsym(void *handle, const char *name)
{
    if (handle == HD_SELF_HANDLE && hd_loader_mod) {
        uintptr_t s = so_symbol(hd_loader_mod, name);
        if (s) return (void *)s;
    }
    uintptr_t s = so_resolve_link(NULL, name);
    // A lookup in a system library (libEGL, libm...) must never land in the guest loader itself:
    // it exports wrappers under the system names, and getting those back makes it call itself.
    // Only GL/EGL names may go to the driver: SDL_GL_GetProcAddress also searches libEGL's
    // dependencies, glibc included, and a pthread_* from there skips the bionic bridges
    // (SIGBUS in pthread_cond_clockwait with a bionic mutex, 08/11/2026).
    bool gl_name = false;
    if (s && handle != HD_SELF_HANDLE && in_loader(s)) {
        void *real = gl_name ? SDL_GL_GetProcAddress(name) : NULL;
        HD_LOG("dlsym(%p, \"%s\") would return the loader's own export: %s", handle, name, real ? "using the real one" : "NULL");
        return real;
    }
    if (!s) {
        // gmloader-next's GL table is GLES2 only: the GLES3 entry points (glTexImage3D,
        // glBlitFramebuffer, glMapBufferRange...) come straight from the Mali driver
        void *real = gl_name ? SDL_GL_GetProcAddress(name) : NULL;
        if (!real) HD_LOG("dlsym(%p, \"%s\") -> NULL", handle, name);
        return real;
    }
    return (void *)s;
}

// pthread_create: gmloader-next's version drops the attributes (the game asks for a 16 MB stack for
// "hades-main") and says nothing when the thread ends. This one keeps the stack size and logs the
// start and the end of every guest thread, so that a thread that dies shows up in the log.
struct HdThreadArg { void *(*fn)(void *); void *arg; };
static void *hd_thread_main(void *p)
{
    HdThreadArg a = *(HdThreadArg *)p;
    free(p);
    long tid = (long)syscall(SYS_gettid);
    HD_LOG("thread %ld: start (entry %p)", tid, (void *)a.fn);
    void *r = a.fn(a.arg);
    HD_LOG("thread %ld: its routine returned %p", tid, r);
    return r;
}
static ABI_ATTR int x_pthread_create(pthread_t *t, const void *attr, void *(*fn)(void *), void *arg)
{
    pthread_attr_t a;
    pthread_attr_init(&a);
    size_t ss = 0;
    if (attr && pthread_attr_getstacksize((const pthread_attr_t *)attr, &ss) == 0 && ss >= (64u << 10) && ss <= (256u << 20))
        pthread_attr_setstacksize(&a, ss);
    HdThreadArg *ta = (HdThreadArg *)malloc(sizeof *ta);
    ta->fn = fn; ta->arg = arg;
    int r = pthread_create(t, &a, hd_thread_main, ta);
    pthread_attr_destroy(&a);
    if (r) { HD_LOG("pthread_create failed: %d (stack %zu)", r, ss); free(ta); }
    return r;
}

// mmap of a file at an offset that is not a multiple of the page size. The game maps its Mach-O
// image (and, probably, more) straight out of the APK at the entry's data offset, and this APK is
// not zip-aligned: the kernel says EINVAL and the game gives up without a word (RG52 Mini,
// 10/11/2026: off 0xd58df7b8). Like the Android runtime would, serve it anyway:
//  - not MAP_FIXED: map from the page below and hand back the pointer shifted by the difference
//    (munmap below undoes the shift);
//  - MAP_FIXED: an anonymous mapping at the address, filled with pread, then protected.
#include <map>
#include <mutex>
struct ShiftMap { void *base; size_t len; };
static std::map<uintptr_t, ShiftMap> g_shift;
static std::mutex g_shift_mu;

static ABI_ATTR void *x_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
    long pg = sysconf(_SC_PAGESIZE);
    size_t delta = (fd >= 0 && !(flags & MAP_ANONYMOUS)) ? (size_t)(off & (pg - 1)) : 0;
    void *r;
    const char *how = "";
    if (!delta) {
        r = mmap(addr, len, prot, flags, fd, off);
    } else if (flags & MAP_FIXED) {
        how = " [copied: offset not page aligned]";
        r = mmap(addr, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
        if (r != MAP_FAILED) {
            size_t done = 0;
            while (done < len) {
                ssize_t n = pread(fd, (char *)r + done, len - done, off + done);
                if (n <= 0) break;
                done += n;
            }
            if (prot != (PROT_READ | PROT_WRITE)) mprotect(r, len, prot);
        }
    } else {
        how = " [shifted: offset not page aligned]";
        void *base = mmap(NULL, len + delta, prot, flags & ~MAP_FIXED, fd, off - (off_t)delta);
        if (base == MAP_FAILED) r = MAP_FAILED;
        else {
            r = (char *)base + delta;
            std::lock_guard<std::mutex> g(g_shift_mu);
            g_shift[(uintptr_t)r] = {base, len + delta};
        }
    }
    static int n; if (n < 40) { n++; HD_LOG("mmap(%p, 0x%zx, prot %d, flags 0x%x, fd %d, off 0x%llx) -> %p%s%s%s", addr, len, prot, flags, fd,
        (unsigned long long)off, r, how, r == MAP_FAILED ? " errno " : "", r == MAP_FAILED ? strerror(errno) : ""); }
    return r;
}
static ABI_ATTR int x_munmap(void *addr, size_t len)
{
    {
        std::lock_guard<std::mutex> g(g_shift_mu);
        auto it = g_shift.find((uintptr_t)addr);
        if (it != g_shift.end()) { void *b = it->second.base; size_t l = it->second.len; g_shift.erase(it); return munmap(b, l); }
    }
    return munmap(addr, len);
}

// the four "Missing:" symbols of the first run (10/11/2026)
static ABI_ATTR void x_assert2(const char *file, int line, const char *func, const char *msg)
{
    HD_LOG("ASSERT FAILED: %s:%d: %s: %s", file ? file : "?", line, func ? func : "?", msg ? msg : "?");
    abort();
}
static ABI_ATTR int x_pthread_gettid_np(pthread_t t) { return pthread_equal(t, pthread_self()) ? (int)syscall(SYS_gettid) : 0; }
static ABI_ATTR unsigned long x_compressBound(unsigned long n) { return compressBound(n); }

// sigaction: bionic's arm64 struct sigaction is { handler, int flags, restorer, mask (8 bytes) },
// glibc's is { handler, mask (128 bytes), flags, restorer }: passed straight through, the guest's
// flags (SA_SIGINFO, SA_ONSTACK) were lost and its handler got called wrongly. Translate, and put
// a reporter in front of the guest's fault handlers: it logs the fault (address, pc, lr, module)
// and then calls the guest's handler as the guest asked.
struct BionicSigaction { int flags; int pad; void *handler; unsigned long mask; void *restorer; };   // bionic LP64 order
static struct { void *h; int flags; } g_guest_sig[65];

static void hd_module_of(uint64_t pc, char *out, size_t n)
{
    out[0] = 0;
    if (hd_loader_mod && pc >= hd_loader_mod->text_base && pc < hd_loader_mod->text_base + hd_loader_mod->text_size) {
        snprintf(out, n, "libhades+0x%lx", (unsigned long)(pc - hd_loader_mod->text_base));
        return;
    }
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        unsigned long lo, hi;
        if (sscanf(line, "%lx-%lx", &lo, &hi) == 2 && pc >= lo && pc < hi) {
            line[strcspn(line, "\x0a")] = 0;
            snprintf(out, n, "region +0x%lx (%.120s)", (unsigned long)(pc - lo), line);
            break;
        }
    }
    fclose(f);
}

static void hd_fault_reporter(int sig, siginfo_t *si, void *ucv)
{
    ucontext_t *uc = (ucontext_t *)ucv;
    char where[256], lrw[256];
    uint64_t pc = uc->uc_mcontext.pc, lr = uc->uc_mcontext.regs[30];
    hd_module_of(pc, where, sizeof where);
    hd_module_of(lr, lrw, sizeof lrw);
    HD_LOG("SIGNAL %d (code %d) addr %p  pc 0x%llx [%s]  lr 0x%llx [%s]  sp 0x%llx", sig, si ? si->si_code : 0, si ? si->si_addr : NULL,
           (unsigned long long)pc, where, (unsigned long long)lr, lrw, (unsigned long long)uc->uc_mcontext.sp);
    HD_LOG("  x0 %llx x1 %llx x2 %llx x3 %llx x8 %llx x19 %llx x20 %llx", (unsigned long long)uc->uc_mcontext.regs[0], (unsigned long long)uc->uc_mcontext.regs[1],
           (unsigned long long)uc->uc_mcontext.regs[2], (unsigned long long)uc->uc_mcontext.regs[3], (unsigned long long)uc->uc_mcontext.regs[8],
           (unsigned long long)uc->uc_mcontext.regs[19], (unsigned long long)uc->uc_mcontext.regs[20]);
    void *h = g_guest_sig[sig].h;
    if (h == (void *)SIG_DFL || h == (void *)SIG_IGN || !h) {   // the guest has none: do the default (die)
        signal(sig, SIG_DFL);
        return;
    }
    if (g_guest_sig[sig].flags & SA_SIGINFO) ((void (*)(int, siginfo_t *, void *))h)(sig, si, ucv);
    else ((void (*)(int))h)(sig);
}

static ABI_ATTR int x_sigaction(int sig, const BionicSigaction *act, BionicSigaction *old)
{
    if (sig <= 0 || sig > 64) { errno = EINVAL; return -1; }
    if (old) {
        memset(old, 0, sizeof *old);
        old->handler = g_guest_sig[sig].h ? g_guest_sig[sig].h : (void *)SIG_DFL;
        old->flags = g_guest_sig[sig].flags;
    }
    if (!act) return 0;
    bool fatal = sig == SIGSEGV || sig == SIGBUS || sig == SIGILL || sig == SIGFPE || sig == SIGABRT;
    HD_LOG("sigaction(%d, handler %p, flags 0x%x)%s", sig, act->handler, act->flags, fatal ? " - reported first" : "");
    g_guest_sig[sig].h = act->handler;
    g_guest_sig[sig].flags = act->flags;
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);
    for (int i = 1; i <= 64 && i < 64; i++) if (act->mask & (1ul << (i - 1))) sigaddset(&sa.sa_mask, i);
    if (fatal && act->handler != (void *)SIG_DFL && act->handler != (void *)SIG_IGN) {
        sa.sa_sigaction = hd_fault_reporter;
        sa.sa_flags = (act->flags & ~SA_RESETHAND) | SA_SIGINFO | SA_NODEFER;
    } else if (act->flags & SA_SIGINFO) {
        sa.sa_sigaction = (void (*)(int, siginfo_t *, void *))act->handler;
        sa.sa_flags = act->flags;
    } else {
        sa.sa_handler = (void (*)(int))act->handler;
        sa.sa_flags = act->flags;
    }
    return sigaction(sig, &sa, NULL);
}

DynLibFunction symtable_hd_libc[] = {
    { "sysconf", (uintptr_t)&hd_android_sysconf },
    { "sigaction", (uintptr_t)&x_sigaction },
    { "sigsetjmp", (uintptr_t)&__sigsetjmp },   // glibc has it only as a macro: the generated table lacks it
    { "__assert2", (uintptr_t)&x_assert2 },
    { "pthread_gettid_np", (uintptr_t)&x_pthread_gettid_np },
    { "compressBound", (uintptr_t)&x_compressBound },
    { "mmap", (uintptr_t)&x_mmap },
    { "mmap64", (uintptr_t)&x_mmap },
    { "munmap", (uintptr_t)&x_munmap },
    { "pthread_create", (uintptr_t)&x_pthread_create },
    { "dlopen", (uintptr_t)&x_dlopen },
    { "dlsym", (uintptr_t)&x_dlsym },
    { "open", (uintptr_t)&x_open },
    { "openat", (uintptr_t)&x_openat },
    { "fcntl", (uintptr_t)&x_fcntl },
    { "ioctl", (uintptr_t)&x_ioctl },
    { "statvfs", (uintptr_t)&x_statvfs },
    { "getrandom", (uintptr_t)&x_getrandom },
    { "syslog", (uintptr_t)&x_syslog },
    { "__register_atfork", (uintptr_t)&x_register_atfork },
    { "dladdr", (uintptr_t)&x_dladdr },
    { "strerror_r", (uintptr_t)&x_strerror_r },
    { "pthread_mutex_lock", (uintptr_t)&x_mutex_lock },
    { "pthread_mutex_unlock", (uintptr_t)&x_mutex_unlock },
    { "pthread_mutex_trylock", (uintptr_t)&x_mutex_trylock },
    { "pthread_cond_signal", (uintptr_t)&x_cond_signal },
    { "pthread_cond_broadcast", (uintptr_t)&x_cond_broadcast },
    { "pthread_cond_wait", (uintptr_t)&x_cond_wait },
    { "pthread_cond_timedwait", (uintptr_t)&x_cond_timedwait },
    { "pthread_cond_clockwait", (uintptr_t)&x_cond_clockwait },
    { "pthread_cond_timedwait_monotonic_np", (uintptr_t)&x_cond_timedwait_monotonic },
    { "pthread_cond_timedwait_monotonic", (uintptr_t)&x_cond_timedwait_monotonic },
    { "pthread_cond_timedwait_relative_np", (uintptr_t)&x_cond_timedwait_relative },
    { NULL, 0 }
};

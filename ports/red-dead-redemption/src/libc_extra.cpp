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
#include <sys/stat.h>
#include <setjmp.h>
#include <signal.h>
#include <ucontext.h>
#include <zlib.h>
#include <unistd.h>
#include <sys/prctl.h>
#include <libgen.h>
#include <limits.h>

#include "platform.h"
#include "so_util.h"
#include "hd.h"
#include "sysconf_compat.h"

extern so_module *hd_loader_mod;      // main.cpp
extern const char *hd_loader_path;    // main.cpp, absolute

// ---- everything inside the port's folder (lesson from Hades): the Android paths the game writes to
// (/sdcard/Android/data/com.netflix.NGP.Kamo/ is in librdr.so; /storage/emulated/0 and /data/data are
// the same places by other names) go to <port>/files/sdcard/..., <port>/files/data/...
static char g_here[PATH_MAX];
static void port_dirs(void)
{
    static bool done;
    if (done) return;
    done = true;
    if (!getcwd(g_here, sizeof g_here)) g_here[0] = 0;
}
// the path to use: `p` itself, or `buf` holding the redirected one
const char *hd_port_path(const char *p, char *buf, size_t n)
{
    if (!p || p[0] != '/') return p;
    static const struct { const char *from, *to; } map[] = {
        { "/sdcard/", "files/sdcard/" }, { "/storage/emulated/0/", "files/sdcard/" },
        { "/data/data/", "files/data/" }, { "/data/user/0/", "files/data/" },
    };
    const char *to = NULL; size_t l = 0;
    for (auto &m : map) { l = strlen(m.from); if (!strncmp(p, m.from, l)) { to = m.to; break; } }
    if (!to) return p;
    port_dirs();
    snprintf(buf, n, "%s/%s%s", g_here, to, p + l);
    static int said; if (said++ < 8) HD_LOG("port folder: %s -> %s", p, buf);
    return buf;
}
#define PP(p) char pp_buf_[PATH_MAX]; p = hd_port_path(p, pp_buf_, sizeof pp_buf_)

static ABI_ATTR int x_open(const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, flags); mode = va_arg(ap, int); va_end(ap); }
    PP(path);
    return open(path, flags, mode);
}
static ABI_ATTR int x_openat(int dirfd, const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, flags); mode = va_arg(ap, int); va_end(ap); }
    PP(path);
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
    if (!strncmp(b, "librdr", 6)) return HD_SELF_HANDLE;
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
    if (handle != HD_SELF_HANDLE && name && name[0] == 'v' && name[1] == 'k' && name[2] >= 'A' && name[2] <= 'Z') {
        void *p = hd_vk_export(name);   // vk_bridge.cpp
        if (!p) { static int said; if (said++ < 32) HD_LOG("dlsym(\"%s\") -> NULL (host Vulkan lacks it)", name); }
        return p;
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
// prctl (librdr.so: thread names, PR_SET_NAME 15) - same numbers on Linux
static ABI_ATTR int x_prctl(int op, unsigned long a, unsigned long b, unsigned long c, unsigned long d)
{
    return prctl(op, a, b, c, d);
}
// bionic's dirname/basename never modify their argument (glibc's libgen dirname does): work on a copy,
// the answer in a per-thread buffer, as bionic does
static ABI_ATTR char *x_dirname(const char *p)
{
    static thread_local char buf[PATH_MAX];
    snprintf(buf, sizeof buf, "%s", p ? p : ".");
    char *r = dirname(buf);
    if (r != buf) memmove(buf, r, strlen(r) + 1);
    return buf;
}
static ABI_ATTR char *x_basename(const char *p)
{
    static thread_local char buf[PATH_MAX];
    snprintf(buf, sizeof buf, "%s", p ? p : ".");
    char *r = __xpg_basename(buf);
    if (r != buf) memmove(buf, r, strlen(r) + 1);
    return buf;
}
extern "C" void so_tls_init_thread(void);   // so_util.cpp: the guests' .tdata into this thread's TLS
static void *hd_thread_main(void *p)
{
    HdThreadArg a = *(HdThreadArg *)p;
    free(p);
    so_tls_init_thread();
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
        snprintf(out, n, "librdr+0x%lx", (unsigned long)(pc - hd_loader_mod->text_base));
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

// funopen: gmloader-next's is a stub that answers NULL ("TODO"), and libhades.so opens every file it
// serves out of the APK (the iOS bundle: Info.plist, Content/...) with funopen over its own reader.
// Without it the bundle's Info.plist reads as missing, UIApplicationMain makes no window and the
// splash view controller never appears (no frame drawn, 14/11/2026). glibc's fopencookie does the same
// job: the guest's callbacks have the plain AAPCS64 ABI, so they are called straight.
#include "libc/bionic_file.h"
struct HdFun {
    void *cookie;
    int (*readfn)(void *, char *, int);
    int (*writefn)(void *, const char *, int);
    off_t (*seekfn)(void *, off_t, int);
    int (*closefn)(void *);
};
static ssize_t hdfun_read(void *c, char *buf, size_t n)
{
    HdFun *f = (HdFun *)c;
    if (!f->readfn) { errno = EBADF; return -1; }
    if (n > 0x40000000) n = 0x40000000;
    int r = f->readfn(f->cookie, buf, (int)n);
    return r < 0 ? -1 : r;
}
static ssize_t hdfun_write(void *c, const char *buf, size_t n)
{
    HdFun *f = (HdFun *)c;
    if (!f->writefn) { errno = EBADF; return 0; }
    if (n > 0x40000000) n = 0x40000000;
    int r = f->writefn(f->cookie, buf, (int)n);
    return r < 0 ? 0 : r;
}
static int hdfun_seek(void *c, off64_t *pos, int whence)
{
    HdFun *f = (HdFun *)c;
    if (!f->seekfn) { errno = ESPIPE; return -1; }
    off_t r = f->seekfn(f->cookie, (off_t)*pos, whence);
    if (r < 0) return -1;
    *pos = r;
    return 0;
}
static int hdfun_close(void *c)
{
    HdFun *f = (HdFun *)c;
    int r = f->closefn ? f->closefn(f->cookie) : 0;
    free(f);
    return r;
}
static ABI_ATTR BIONIC_FILE *x_funopen(void *cookie, int (*readfn)(void *, char *, int),
                                       int (*writefn)(void *, const char *, int),
                                       off_t (*seekfn)(void *, off_t, int), int (*closefn)(void *))
{
    if (!readfn && !writefn) { errno = EINVAL; return NULL; }
    HdFun *h = (HdFun *)calloc(1, sizeof *h);
    if (!h) return NULL;
    *h = { cookie, readfn, writefn, seekfn, closefn };
    cookie_io_functions_t io = { hdfun_read, hdfun_write, hdfun_seek, hdfun_close };
    const char *mode = readfn && writefn ? "r+" : readfn ? "r" : "w";
    FILE *f = fopencookie(h, mode, io);
    if (!f) { free(h); return NULL; }
    BIONIC_FILE *bridge = (BIONIC_FILE *)calloc(1, sizeof(BIONIC_FILE));
    if (!bridge) { fclose(f); return NULL; }
    bridge->_cookie = f;
    return bridge;
}

// HD_BIGALLOC=N: heap blocks of N MB or more are logged with their caller and the running total of those
// still held (where the memory goes on a 1 GB console). Off: the wrappers only test a flag.
#include <unordered_map>
#include <map>
#include <string>
#include <malloc.h>
static int big_min = -1;   // bytes; 0 = off
static std::mutex big_mu;
static std::unordered_map<void *, std::pair<size_t, uintptr_t>> big_map;
static size_t big_total;
static bool big_on(void)
{
    if (big_min < 0) { const char *e = getenv("HD_BIGALLOC"); big_min = e && atoi(e) > 0 ? atoi(e) << 20 : 0; }
    return big_min > 0;
}
static void big_note(void *p, size_t n, uintptr_t lr)
{
    if (!p || n < (size_t)big_min) return;
    std::lock_guard<std::mutex> g(big_mu);
    big_map[p] = std::make_pair(n, lr);
    big_total += n;
}
void hd_big_report(void)
{
    std::map<uintptr_t, std::pair<size_t, int>> by;
    size_t total;
    {
        std::lock_guard<std::mutex> g(big_mu);
        for (auto &e : big_map) { auto &b = by[e.second.second]; b.first += e.second.first; b.second++; }
        total = big_total;
    }
    std::string s;
    for (auto &b : by) {
        Dl_info di = {}; char one[160];
        const char *lib = dladdr((void *)b.first, &di) && di.dli_fname ? strrchr(di.dli_fname, '/') : NULL;
        snprintf(one, sizeof one, " %p%s%s+%lx: %zu MB/%d;", (void *)b.first, lib ? " " : "", lib ? lib + 1 : "",
                 lib ? (unsigned long)(b.first - (uintptr_t)di.dli_fbase) : 0ul, b.second.first >> 20, b.second.second);
        s += one;
    }
    HD_LOG("bigalloc held %zu MB (librdr.so at %p):%s", total >> 20, hd_loader_mod ? (void *)hd_loader_mod->base : NULL, s.c_str());
}
static void big_forget(void *p)
{
    if (!p) return;
    std::lock_guard<std::mutex> g(big_mu);
    auto it = big_map.find(p);
    if (it == big_map.end()) return;
    big_total -= it->second.first;
    big_map.erase(it);
}
// ---- filemap: blocks of 4 MB or more asked for by chosen call sites (img offsets of the return address,
// hd.cfg filemap=eb58c,...) are a MAP_SHARED mapping of an unlinked file in fmap/ on the card. The kernel
// writes their pages out and drops them when memory runs short, as swap that zram cannot give (the FMOD
// sample data barely compresses), and reads them back on use.
static uintptr_t fm_sites[16]; static int fm_n;
static std::mutex fm_mu;
static std::unordered_map<void *, size_t> fm_map;
static size_t fm_total;
static int fm_live;   // mappings alive
void hd_filemap_config(const char *list)
{
    fm_n = 0;
    for (const char *p = list; *p && fm_n < 16;) {
        char *e; unsigned long v = strtoul(p, &e, 16);
        if (e == p) break;
        fm_sites[fm_n++] = v;
        p = *e == ',' ? e + 1 : e;
    }
    HD_LOG("filemap: %d call site(s)", fm_n);
}
static void *fm_alloc(size_t n, uintptr_t lr)
{
    if (!fm_n || n < (4u << 20)) return NULL;
    uintptr_t img = hd_game_img();
    if (!img || lr < img) return NULL;
    bool hit = false;
    for (int i = 0; i < fm_n; i++) if (lr - img == fm_sites[i]) hit = true;
    if (!hit) return NULL;
    static int seq;
    mkdir("fmap", 0755);
    char path[64]; snprintf(path, sizeof path, "fmap/b%d-%d", (int)getpid(), __atomic_add_fetch(&seq, 1, __ATOMIC_RELAXED));
    int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return NULL;
    unlink(path);
    size_t len = (n + 4095) & ~(size_t)4095;
    void *p = MAP_FAILED;
    if (ftruncate(fd, (off_t)len) == 0) p = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) { HD_LOG("filemap: %zu MB not mapped (%s), heap instead", n >> 20, strerror(errno)); return NULL; }
    std::lock_guard<std::mutex> g(fm_mu);
    fm_map[p] = len; fm_total += len; __atomic_add_fetch(&fm_live, 1, __ATOMIC_RELAXED);
    HD_LOG("filemap: +%zu MB for img+0x%lx, %zu MB in files", n >> 20, (unsigned long)(lr - img), fm_total >> 20);
    return p;
}
// free() is hot: ours are page-aligned mappings, and none may exist at all; malloc's blocks never start a page
static inline bool fm_maybe(void *p) { return p && fm_n && __atomic_load_n(&fm_live, __ATOMIC_RELAXED) && !((uintptr_t)p & 4095); }
static size_t fm_size(void *p)   // 0: not ours
{
    if (!fm_maybe(p)) return 0;
    std::lock_guard<std::mutex> g(fm_mu);
    auto it = fm_map.find(p);
    return it == fm_map.end() ? 0 : it->second;
}
static bool fm_free(void *p)
{
    if (!fm_maybe(p)) return false;
    size_t len;
    {
        std::lock_guard<std::mutex> g(fm_mu);
        auto it = fm_map.find(p);
        if (it == fm_map.end()) return false;
        len = it->second; fm_total -= len; fm_map.erase(it);
        __atomic_sub_fetch(&fm_live, 1, __ATOMIC_RELAXED);
    }
    munmap(p, len);
    return true;
}

#define LR ((uintptr_t)__builtin_return_address(0))
static ABI_ATTR void *b_malloc(size_t n)
{
    void *p = fm_n ? fm_alloc(n, LR) : NULL;
    if (!p) p = malloc(n);
    if (big_on()) big_note(p, n, LR);
    return p;
}
static ABI_ATTR void *b_calloc(size_t a, size_t b)
{
    void *p = fm_n ? fm_alloc(a * b, LR) : NULL;   // a new file reads as zeros
    if (!p) p = calloc(a, b);
    if (big_on()) big_note(p, a * b, LR);
    return p;
}
static ABI_ATTR void *b_realloc(void *o, size_t n)
{
    size_t old = fm_size(o);
    if (!old && !big_on() && !fm_n) return realloc(o, n);
    if (big_on()) big_forget(o);
    void *p;
    if (old) {   // one of ours: move it
        p = n ? fm_alloc(n, LR) : NULL;
        if (!p && n) p = malloc(n);
        if (p) memcpy(p, o, old < n ? old : n);
        fm_free(o);
    } else {
        p = fm_alloc(n, LR);
        if (p) { if (o) { memcpy(p, o, malloc_usable_size(o) < n ? malloc_usable_size(o) : n); free(o); } }
        else p = realloc(o, n);
    }
    if (big_on()) big_note(p, n, LR);
    return p;
}
static ABI_ATTR void b_free(void *p)
{
    if (big_min > 0) big_forget(p);
    if (fm_n && fm_free(p)) return;
    free(p);
}
static ABI_ATTR int b_posix_memalign(void **pp, size_t al, size_t n)
{
    void *p = (fm_n && al <= 4096) ? fm_alloc(n, LR) : NULL;
    int r = 0;
    if (p) *pp = p; else r = posix_memalign(pp, al, n);
    if (!r && big_on()) big_note(*pp, n, LR);
    return r;
}
static ABI_ATTR void *b_memalign(size_t al, size_t n)
{
    void *p = (fm_n && al <= 4096) ? fm_alloc(n, LR) : NULL;
    if (!p) p = memalign(al, n);
    if (big_on()) big_note(p, n, LR);
    return p;
}
#undef LR

// path functions gmloader-next's table answers: the same entry, with the path through hd_port_path
extern DynLibFunction symtable_libc[];
static void *libc_orig(const char *name)
{
    for (DynLibFunction *f = symtable_libc; f->symbol; f++) if (!strcmp(f->symbol, name)) return (void *)f->func;
    return dlsym(RTLD_DEFAULT, name);
}
#define ORIG(type, name) static auto o = (type)libc_orig(name)
typedef ABI_ATTR void *(*pf_ps)(const char *, const char *);
typedef ABI_ATTR void *(*pf_p)(const char *);
typedef ABI_ATTR int (*pf_pi)(const char *, int);
typedef ABI_ATTR int (*pf_pv)(const char *, void *);
typedef ABI_ATTR int (*pf_p0)(const char *);
typedef ABI_ATTR int (*pf_pp)(const char *, const char *);
typedef ABI_ATTR char *(*pf_rp)(const char *, char *);
typedef ABI_ATTR int (*pf_ipvi)(int, const char *, void *, int);
typedef ABI_ATTR int (*pf_ipii)(int, const char *, int, int);
typedef ABI_ATTR int (*pf_scan)(const char *, void *, void *, void *);
static ABI_ATTR void *p_fopen(const char *p, const char *m) { ORIG(pf_ps, "fopen"); PP(p); return o(p, m); }
static ABI_ATTR void *p_fopen64(const char *p, const char *m) { ORIG(pf_ps, "fopen64"); PP(p); return o(p, m); }
static ABI_ATTR void *p_opendir(const char *p) { ORIG(pf_p, "opendir"); PP(p); return o(p); }
static ABI_ATTR int p_open_2(const char *p, int f) { ORIG(pf_pi, "__open_2"); PP(p); return o(p, f); }
static ABI_ATTR int p_access(const char *p, int m) { ORIG(pf_pi, "access"); PP(p); return o(p, m); }
static ABI_ATTR int p_mkdir(const char *p, int m) { ORIG(pf_pi, "mkdir"); PP(p); return o(p, m); }
static ABI_ATTR int p_stat(const char *p, void *b) { ORIG(pf_pv, "stat"); PP(p); return o(p, b); }
static ABI_ATTR int p_stat64(const char *p, void *b) { ORIG(pf_pv, "stat64"); PP(p); return o(p, b); }
static ABI_ATTR int p_lstat(const char *p, void *b) { ORIG(pf_pv, "lstat"); PP(p); return o(p, b); }
static ABI_ATTR int p_lstat64(const char *p, void *b) { ORIG(pf_pv, "lstat64"); PP(p); return o(p, b); }
static ABI_ATTR int p_statfs(const char *p, void *b) { ORIG(pf_pv, "statfs"); PP(p); return o(p, b); }
static ABI_ATTR int p_unlink(const char *p) { ORIG(pf_p0, "unlink"); PP(p); return o(p); }
static ABI_ATTR int p_remove(const char *p) { ORIG(pf_p0, "remove"); PP(p); return o(p); }
static ABI_ATTR int p_rmdir(const char *p) { ORIG(pf_p0, "rmdir"); PP(p); return o(p); }
static ABI_ATTR int p_rename(const char *a, const char *b)
{
    ORIG(pf_pp, "rename");
    char b2[PATH_MAX]; const char *nb = hd_port_path(b, b2, sizeof b2);
    PP(a);
    return o(a, nb);
}
static ABI_ATTR char *p_realpath(const char *p, char *r) { ORIG(pf_rp, "realpath"); PP(p); return o(p, r); }
static ABI_ATTR int p_fstatat(int d, const char *p, void *b, int f) { ORIG(pf_ipvi, "fstatat"); PP(p); return o(d, p, b, f); }
static ABI_ATTR int p_faccessat(int d, const char *p, int m, int f) { ORIG(pf_ipii, "faccessat"); PP(p); return o(d, p, m, f); }
static ABI_ATTR int p_scandir(const char *p, void *l, void *fl, void *c) { ORIG(pf_scan, "scandir"); PP(p); return o(p, l, fl, c); }

DynLibFunction symtable_hd_libc[] = {
    { "fopen", (uintptr_t)&p_fopen }, { "fopen64", (uintptr_t)&p_fopen64 }, { "opendir", (uintptr_t)&p_opendir },
    { "__open_2", (uintptr_t)&p_open_2 }, { "access", (uintptr_t)&p_access }, { "mkdir", (uintptr_t)&p_mkdir },
    { "stat", (uintptr_t)&p_stat }, { "stat64", (uintptr_t)&p_stat64 }, { "lstat", (uintptr_t)&p_lstat },
    { "lstat64", (uintptr_t)&p_lstat64 }, { "statfs", (uintptr_t)&p_statfs }, { "unlink", (uintptr_t)&p_unlink },
    { "remove", (uintptr_t)&p_remove }, { "rmdir", (uintptr_t)&p_rmdir }, { "rename", (uintptr_t)&p_rename },
    { "realpath", (uintptr_t)&p_realpath }, { "fstatat", (uintptr_t)&p_fstatat }, { "faccessat", (uintptr_t)&p_faccessat },
    { "scandir", (uintptr_t)&p_scandir },
    { "malloc", (uintptr_t)&b_malloc },
    { "calloc", (uintptr_t)&b_calloc },
    { "realloc", (uintptr_t)&b_realloc },
    { "free", (uintptr_t)&b_free },
    { "posix_memalign", (uintptr_t)&b_posix_memalign },
    { "memalign", (uintptr_t)&b_memalign },
    { "funopen", (uintptr_t)&x_funopen },
    { "funopen64", (uintptr_t)&x_funopen },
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
    { "prctl", (uintptr_t)&x_prctl },
    { "dirname", (uintptr_t)&x_dirname },
    { "basename", (uintptr_t)&x_basename },
    { NULL, 0 }
};

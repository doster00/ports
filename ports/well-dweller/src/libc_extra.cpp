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
#include <unistd.h>

#include "platform.h"
#include "so_util.h"
#include "wd.h"

extern so_module *wd_loader_mod;      // main.cpp
extern const char *wd_loader_path;    // main.cpp, absolute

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
    fprintf(WD_OUT, "[syslog/%d] ", prio); vfprintf(WD_OUT, fmt, ap); fputc('\n', WD_OUT);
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

static pthread_mutex_t *host_mutex(void *bionic)
{
    pthread_mutex_t **slot = (pthread_mutex_t **)bionic;
    pthread_mutex_t *cur = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    if (!NOT_A_HOST_PTR(cur)) return cur;
    uint32_t init = (uint32_t)(uintptr_t)cur;
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    if (init & 0x4000) pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    else if (init & 0x8000) pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutex_t *m = (pthread_mutex_t *)calloc(1, sizeof(pthread_mutex_t));
    pthread_mutex_init(m, &a);
    pthread_mutexattr_destroy(&a);
    if (!__atomic_compare_exchange_n(slot, &cur, m, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        pthread_mutex_destroy(m); free(m);   // another thread got there first
        return cur;
    }
    return m;
}

static pthread_cond_t *host_cond(void *bionic)
{
    pthread_cond_t **slot = (pthread_cond_t **)bionic;
    pthread_cond_t *cur = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    if (!NOT_A_HOST_PTR(cur)) return cur;
    pthread_cond_t *c = (pthread_cond_t *)calloc(1, sizeof(pthread_cond_t));
    pthread_cond_init(c, NULL);
    if (!__atomic_compare_exchange_n(slot, &cur, c, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        pthread_cond_destroy(c); free(c);
        return cur;
    }
    return c;
}

static ABI_ATTR int x_mutex_lock(void *m) { return m ? pthread_mutex_lock(host_mutex(m)) : EINVAL; }
static ABI_ATTR int x_mutex_unlock(void *m) { return m ? pthread_mutex_unlock(host_mutex(m)) : EINVAL; }
static ABI_ATTR int x_mutex_trylock(void *m) { return m ? pthread_mutex_trylock(host_mutex(m)) : EINVAL; }
static ABI_ATTR int x_cond_signal(void *c) { return c ? pthread_cond_signal(host_cond(c)) : EINVAL; }
static ABI_ATTR int x_cond_broadcast(void *c) { return c ? pthread_cond_broadcast(host_cond(c)) : EINVAL; }
static ABI_ATTR int x_cond_wait(void *c, void *m) { return pthread_cond_wait(host_cond(c), host_mutex(m)); }
static ABI_ATTR int x_cond_timedwait(void *c, void *m, const struct timespec *t)
{
    return pthread_cond_timedwait(host_cond(c), host_mutex(m), t);
}
static ABI_ATTR int x_cond_clockwait(void *cnd, void *mtx, clockid_t clk, const struct timespec *t)
{
    return pthread_cond_clockwait(host_cond(cnd), host_mutex(mtx), clk, t);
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
    so_module *m = wd_loader_mod;
    if (!m) return false;
    uintptr_t lo = m->base, hi = m->text_base + m->text_size;
    for (int i = 0; i < m->n_data; i++)
        if (m->data_base[i] + m->data_size[i] > hi) hi = m->data_base[i] + m->data_size[i];
    return a >= lo && a < hi;
}

static ABI_ATTR int x_dladdr(const void *addr, Dl_info *info)
{
    so_module *m = wd_loader_mod;
    if (m) {
        if (in_loader((uintptr_t)addr)) {
            info->dli_fname = wd_loader_path;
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
#define WD_SELF_HANDLE ((void *)0x5E1F)   // dlopen of the guest loader itself

static ABI_ATTR void *x_dlopen(const char *filename, int flags)
{
    (void)flags;
    if (!filename) return (void *)0xDEAD;
    const char *b = strrchr(filename, '/'); b = b ? b + 1 : filename;
    // the loader opens itself to look up its own exports (its shims): answer with its module
    if (!strncmp(b, "libwelldweller_loader", 21)) return WD_SELF_HANDLE;
    static const char *known[] = { "libEGL", "libGL", "libm.so", "libc.so", "libdl.so", "libz.so", "liblog.so", "libandroid.so", "libaaudio.so", "libOpenSLES.so" };
    for (const char *k : known)
        if (!strncmp(b, k, strlen(k))) return (void *)0xDEAD;
    WD_LOG("dlopen(\"%s\") -> NULL (not provided)", filename);
    return NULL;
}

static ABI_ATTR void *x_dlsym(void *handle, const char *name)
{
    if (handle == WD_SELF_HANDLE && wd_loader_mod) {
        uintptr_t s = so_symbol(wd_loader_mod, name);
        if (s) return (void *)s;
    }
    uintptr_t s = so_resolve_link(NULL, name);
    // A lookup in a system library (libEGL, libm...) must never land in the guest loader itself:
    // it exports wrappers under the system names, and getting those back makes it call itself.
    // Only GL/EGL names may go to the driver: SDL_GL_GetProcAddress also searches libEGL's
    // dependencies, glibc included, and a pthread_* from there skips the bionic bridges
    // (SIGBUS in pthread_cond_clockwait with a bionic mutex, 08/11/2026).
    bool gl_name = !strncmp(name, "gl", 2) || !strncmp(name, "egl", 3);
    if (s && handle != WD_SELF_HANDLE && in_loader(s)) {
        void *real = gl_name ? SDL_GL_GetProcAddress(name) : NULL;
        WD_LOG("dlsym(%p, \"%s\") would return the loader's own export: %s", handle, name, real ? "using the real one" : "NULL");
        return real;
    }
    if (!s) {
        // gmloader-next's GL table is GLES2 only: the GLES3 entry points (glTexImage3D,
        // glBlitFramebuffer, glMapBufferRange...) come straight from the Mali driver
        void *real = gl_name ? SDL_GL_GetProcAddress(name) : NULL;
        if (!real) WD_LOG("dlsym(%p, \"%s\") -> NULL", handle, name);
        return real;
    }
    return (void *)s;
}

DynLibFunction symtable_wd_libc[] = {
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

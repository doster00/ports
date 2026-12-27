/* Substituto mínimo do <switch.h> (libnx) para compilar a camada do FZeroGX-nx no Linux.
 * Só o que game_run.c, gx_game.c, gx_dk.h e log.c usam. Não define __SWITCH__. */
#ifndef FZLINUX_NXSHIM_SWITCH_H
#define FZLINUX_NXSHIM_SWITCH_H
#define _GNU_SOURCE 1
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
typedef u32 Handle;
typedef u32 Result;
#define R_FAILED(r) ((r) != 0)
#define R_SUCCEEDED(r) ((r) == 0)
#define INVALID_HANDLE ((Handle)0xFFFFFFFFu)
#define CUR_PROCESS_HANDLE ((Handle)0xFFFF8001u)
enum { InfoType_TotalMemorySize = 6 };

typedef struct Thread {
    Handle handle;
    pthread_t pt;
    void (*entry)(void *);
    void *arg;
    size_t stack;
} Thread;

static void *fzlinux_thread_tramp(void *p) { Thread *t = p; t->entry(t->arg); return NULL; }
static inline Result threadCreate(Thread *t, void (*entry)(void *), void *arg, void *stack_mem, size_t stack_sz, int prio, int core)
{
    (void)stack_mem; (void)prio; (void)core;
    t->entry = entry; t->arg = arg; t->stack = stack_sz; t->handle = 1;
    return 0;
}
static inline Result threadStart(Thread *t)
{
    pthread_attr_t a;
    pthread_attr_init(&a);
    if (t->stack) pthread_attr_setstacksize(&a, t->stack < (1u << 20) ? (1u << 20) : t->stack);
    int r = pthread_create(&t->pt, &a, fzlinux_thread_tramp, t);
    pthread_attr_destroy(&a);
    return r ? 1 : 0;
}
static inline Result threadWaitForExit(Thread *t) { return pthread_join(t->pt, NULL) ? 1 : 0; }
static inline Result threadClose(Thread *t) { t->handle = INVALID_HANDLE; return 0; }
static inline Handle threadGetCurHandle(void) { return 1; }
static inline u32 svcGetCurrentProcessorNumber(void) { int c = sched_getcpu(); return c < 0 ? 0 : (u32)c; }
static inline void svcSleepThread(s64 ns)
{
    if (ns <= 0) { sched_yield(); return; }
    struct timespec d = { (time_t)(ns / 1000000000), (long)(ns % 1000000000) };
    nanosleep(&d, NULL);
}
static inline Result svcGetInfo(u64 *out, u32 type, Handle h, u64 sub)
{
    (void)type; (void)h; (void)sub;
    *out = 0;
    return 0;
}
static inline Result svcOutputDebugString(const char *s, u64 len) { (void)s; (void)len; return 0; }
typedef pthread_mutex_t Mutex;
static inline void mutexInit(Mutex *m) { pthread_mutex_init(m, NULL); }
static inline void mutexLock(Mutex *m) { pthread_mutex_lock(m); }
static inline void mutexUnlock(Mutex *m) { pthread_mutex_unlock(m); }
/* "ticks" em nanossegundos do CLOCK_MONOTONIC */
static inline u64 armGetSystemTick(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (u64)t.tv_sec * 1000000000u + (u64)t.tv_nsec; }
static inline u64 armTicksToNs(u64 t) { return t; }
static inline u64 armGetSystemTickFreq(void) { return 1000000000u; }
#endif

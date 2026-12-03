#pragma once
/* Ponte mínima POSIX. Backends SDL2/EGL/ALSA ainda não pertencem a esta fase. */
#if !defined(__linux__)
#error "plat_linux.h é exclusivo do runtime Linux"
#endif
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <pthread.h>
#include <unistd.h>
static inline uint64_t plat_monotonic_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + ts.tv_nsec;
}
static inline void plat_unsupported(const char *what) {
    fprintf(stderr, "[plat-linux] indisponível sem backend SDL2/ALSA: %s\\n", what);
    errno = ENOSYS;
}
#define clock_gettime_nsec_np(_clock) plat_monotonic_ns()
#define CLOCK_UPTIME_RAW CLOCK_MONOTONIC
static inline int pthread_main_np(void) { return 0; }
static inline int plat_pthread_setname_np(const char *name) { (void)name; return 0; }
#define pthread_setname_np(name) plat_pthread_setname_np(name)

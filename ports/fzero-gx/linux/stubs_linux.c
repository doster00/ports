/* O que o launcher do Switch fornecia e o Linux não precisa (clock, watchdog, perfil, pilha). */
#include <execinfo.h>
#include <stdbool.h>
#include <stdint.h>
#include <switch.h>
#include "log.h"

void fzgx_clock_start(int boost) { (void)boost; }
void fzgx_clock_poll(void) {}
void fzgx_clock_stop(void) {}
void fzgx_watchdog_start(Handle game, Handle render) { (void)game; (void)render; }
void fzgx_watchdog_stop(void) {}
void fzgx_cpuprof_start(Handle game, Handle decode, Handle render) { (void)game; (void)decode; (void)render; }
void fzgx_cpuprof_stop(void) {}

void fzgx_log_frame_chain(void)
{
    void *pc[32];
    int n = backtrace(pc, 32);
    for (int i = 0; i < n; i++) fzgx_log("  %p", pc[i]);
}

bool fzgx_frame_at(uint64_t fp, uint64_t prev, uint64_t sp, uint64_t *ra, uint64_t *next)
{
    (void)fp; (void)prev; (void)sp; (void)ra; (void)next;
    return false;
}

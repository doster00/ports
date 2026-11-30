/* pgodump.so (LD_PRELOAD): SIGUSR1 grava o perfil PGO do binário instrumentado.
 * __llvm_profile_write_file é oculta no binário: o endereço vem de PGODUMP_ADDR
 * (valor do símbolo no ELF), somado ao deslocamento de carga do executável. */
#define _GNU_SOURCE
#include <link.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <pthread.h>
#include <unistd.h>

static volatile sig_atomic_t want;
static int (*write_file)(void);
static void on_usr1(int s) { (void)s; want = 1; }

static int first_bias(struct dl_phdr_info *i, size_t n, void *out) {
    (void)n;
    *(uintptr_t *)out = i->dlpi_addr; /* o primeiro é o executável */
    return 1;
}

static void *writer(void *arg) {
    (void)arg;
    for (;;) {
        if (want) {
            want = 0;
            int r = write_file ? write_file() : -100;
            fprintf(stderr, "[pgodump] __llvm_profile_write_file -> %d\n", r);
        }
        usleep(100000);
    }
    return 0;
}

__attribute__((constructor)) static void init(void) {
    const char *a = getenv("PGODUMP_ADDR");
    if (!a) return;
    uintptr_t bias = 0;
    dl_iterate_phdr(first_bias, &bias);
    write_file = (int (*)(void))(bias + strtoull(a, 0, 16));
    struct sigaction sa = {0};
    sa.sa_handler = on_usr1;
    sa.sa_flags = SA_RESTART;
    sigaction(SIGUSR1, &sa, 0);
    pthread_t t;
    pthread_create(&t, 0, writer, 0);
    pthread_detach(t);
    fprintf(stderr, "[pgodump] pronto, bias %#lx, SIGUSR1 grava o perfil\n", (unsigned long)bias);
}

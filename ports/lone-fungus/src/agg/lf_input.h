/* Entrada agendada, só para teste sem controle (qemu no PC). LF_INPUT="12-12.3:0x1,14-15:0x4000": segundos desde o início e
 * máscara do Switch (A 1, B 2, X 4, Y 8, L 40, R 80, + 400, - 800, esq 1000, cima 2000, dir 4000, baixo 8000, hex).
 * LF_INPUT_SALA: mesma forma, em segundos de LÓGICA (passos/60) desde a entrada na sala do jogo; enquanto não entra, vale a LF_INPUT.
 * Sem a variável não faz nada. Devolve 1 se a agenda está ativa (publica o controle como conectado). */
#ifndef LF_INPUT_H
#define LF_INPUT_H
static volatile int lf_sala_passos; /* passos desde a entrada na primeira sala do jogo (lf_ev.h) */
static int lf_input_apply(uint64_t *buttons) {
    static int n = -1;
    static struct { double a, b; uint64_t m; } ev[1024];
    static int ns; static struct timespec t0;
    struct timespec t;
    if (n < 0) {
        const char *p = getenv("LF_INPUT"), *p2 = getenv("LF_INPUT_SALA");
        n = 0; if (!p && p2) { p = p2; p2 = NULL; }
        clock_gettime(CLOCK_MONOTONIC, &t0);
        while (p && *p && n < 1024) {
            char *e;
            ev[n].a = strtod(p, &e); if (*e != '-') break;
            ev[n].b = strtod(e + 1, &e); if (*e != ':') break;
            ev[n].m = strtoull(e + 1, &e, 16); n++;
            p = *e == ',' ? e + 1 : NULL; if (!p && p2) { p = p2; p2 = NULL; ns = n; }
        }
        if (n) printf("LF_INPUT events=%d\n", n);
    }
    if (!n) return 0;
    clock_gettime(CLOCK_MONOTONIC, &t);
    double s = (double)(t.tv_sec - t0.tv_sec) + (double)(t.tv_nsec - t0.tv_nsec) / 1e9;
    int i0 = 0, i1 = n; if (ns) { if (lf_sala_passos) { i0 = ns; s = lf_sala_passos / 60.0; } else i1 = ns; }
    for (int i = i0; i < i1; i++) if (s >= ev[i].a && s < ev[i].b) *buttons |= ev[i].m;
    return 1;
}
#endif

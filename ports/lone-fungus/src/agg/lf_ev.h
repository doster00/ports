/* Lone Fungus: laço de eventos do Clickteam (computeEventList, main+0xdac80) em C no host, para medir e acelerar (R36S: ~31 ms por quadro).
 * Tradução fiel do ARM64 original; as condições e ações continuam sendo as funções do jogo, chamadas pela mesma tabela.
 * LF_EV=0 deixa o original. LF_EVSTAT=1 imprime a cada 120 quadros quem custa. Lista: pares {u32 grupo, u32 parte-OU}, fim -1. */
#ifndef LF_EV_H
#define LF_EV_H
#include <strings.h>
#define LF_MAIN 0x8005000ULL
#define LF_EV_SITE (LF_MAIN + 0xdac80)
#define LF_SDK_MEMSET (LC2_SDK_BASE + 0x522af0ULL)
#define LF_RHP (*(uint8_t **)(LF_MAIN + 0x3aa0b58))
#define U8(p, o) (*(uint8_t *)((p) + (o)))
#define U16(p, o) (*(uint16_t *)((p) + (o)))
#define S16(p, o) (*(int16_t *)((p) + (o)))
#define U32(p, o) (*(uint32_t *)((p) + (o)))
#define PTR(p, o) (*(uint8_t **)((p) + (o)))
static void *xx_native_memset(void *destination, int value, size_t size); /* megaman_memory.h */
typedef int (*lf_cond_t)(uint8_t *);
#define LF_CONDS ((lf_cond_t *)(LF_MAIN + 0x2106e8 + 0x38)) /* índice com sinal, a partir de -7 */
#define lf_or_end ((void (*)(void))(LF_MAIN + 0xdab00))
#define lf_actions ((void (*)(uint8_t *))(LF_MAIN + 0xda110))

static int lf_ev_stat;
static struct { uint64_t n, ok, t; } lf_ec[16384];
static uint64_t lf_eg, lf_eact, lf_eact_t, lf_eor, lf_elists, lf_e_nest, lf_e_total;
static inline uint64_t lf_tick(void) { uint64_t v; __asm__ volatile("mrs %0, cntvct_el0" : "=r"(v)); return v; }
/* ---- Atalhos (LF_EVFAST=0 desliga; LF_EVCHK=1 roda original e atalho em ordem alternada e acusa diferença) ----
 * Só as formas que dominam as listas; qualquer outra volta -1 e cai na função do jogo. Símbolos: {s16 tipo, s16 num, s16 tamanho, dado em +6}; em símbolo de objeto, +6 é o número no .dat e +8 o índice em execução. */
static int lf_ev_fast = 1, lf_ev_chk;
#define lf_first ((uint8_t *(*)(unsigned, uint32_t *))(LF_MAIN + 0xddb20))
#define LF_INT 0x0000ffffU
#define LF_STR 0x0003ffffU
static inline int lf_tok_end(const uint8_t *t) { return U32(t, 0) - 1U > 0x13fffeU; } /* não é operador: fim da expressão */
static inline int lf_cmp(int a, int b, int op) { switch (op) { case 0: return a == b; case 1: return a != b; case 2: return a <= b; case 3: return a < b; case 4: return a >= b; case 5: return a > b; } return 0; }
/* Objeto que uma expressão lê (main+0xde370), só tipo simples e fora de ação. */
static inline uint8_t *lf_expr_obj(uint8_t *rh, unsigned oi) {
    uint8_t *L = PTR(rh, 0x40) + (size_t)oi * 0x88; int k = -1;
    if (U32(L, 8) == U32(rh, 0x15c)) k = S16(L, 2);
    if (k < 0) k = S16(L, 0x12);
    return k < 0 ? NULL : *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)(uint16_t)k * 16);
}
/* vetor[x, y] == N: KcArray (tipo 36, expressão 86, main+0x1055b0) com x constante ou valor alterável do objeto, y constante. */
static int lf_f_array(uint8_t *rh, uint8_t *c) {
    uint8_t *t = c + 0x16; if (U32(t, 0) != 0x00560024U || S16(t, 8) < 0 || U8(rh, 0x15a)) return -1;
    uint8_t *p2 = c + 0x10 + S16(c, 0x10), *a = t + S16(t, 4); int x, y;
    if (U32(p2, 6) != LF_INT || !lf_tok_end(p2 + 6 + S16(p2, 10))) return -1;
    if (U32(a, 0) == LF_INT) x = (int)U32(a, 6);
    else if (U32(a, 0) == 0x00100002U && S16(a, 8) >= 0) {
        uint8_t *o = lf_expr_obj(rh, U16(a, 8)); int off, n = S16(a, 10); x = 0;
        if (o && (off = (int)U32(o, 0x90)) != 0 && n >= 0 && (int)U32(o + off, 8) > n) { uint8_t *v = PTR(o + off, 0) + (size_t)n * 16; if (U32(v, 0)) return -1; x = (int)U32(v, 8); }
    } else return -1;
    a += S16(a, 4); if (U32(a, 0) != 0xfffdffffU) return -1;
    a += S16(a, 4); if (U32(a, 0) != LF_INT) return -1;
    y = (int)U32(a, 6); a += S16(a, 4); if (U32(a, 0) != 0xfffeffffU || !lf_tok_end(a + S16(a, 4))) return -1;
    uint8_t *o = lf_expr_obj(rh, U16(t, 8)), *arr; int v = 0;
    if (o && (arr = PTR(o, 0xc8))) { int f = (int)U32(arr, 12), b = f >> 2 & 1, z = (int)U32(arr, 0x18); x -= b; y -= b;
        if ((x | y | z) >= 0 && (f & 1) && x < (int)U32(arr, 0) && y < (int)U32(arr, 4) && z < (int)U32(arr, 8)) v = *(int32_t *)(arr + 0x20 + 4 * (size_t)((uint32_t)((int)U32(arr, 4) * z + y) * U32(arr, 0) + (uint32_t)x)); }
    return lf_cmp(v, (int)U32(p2, 12), S16(p2, 4));
}
/* Laço comum das condições de objeto: tira da seleção o objeto atual e passa ao próximo (inclusive qualificadores, main+0xb5dd4). */
static inline void lf_unlink(uint8_t *rh) { uint8_t *o = PTR(rh, 0x168), *ant = PTR(rh, 0x178); U32(PTR(o, 0x20), 4)--; PTR(rh, 0x168) = ant; U16(ant, 2) = U16(o, 2); }
static inline uint8_t *lf_next(uint8_t *rh) {
    uint8_t *o = PTR(rh, 0x168); int k = S16(o, 2);
    if (k >= 0) PTR(rh, 0x178) = o;
    else {
        if (o == PTR(rh, 0x1ca8) && U32(rh, 0x1ca0) == U32(rh, 0x15c)) return NULL;
        uint8_t *q = PTR(rh, 0x160), *L; if (!q) return NULL;
        do { int j = S16(q, 0x20); if (j < 0) return NULL; L = PTR(rh, 0x40) + (size_t)(uint16_t)j * 0x88; q += 4; } while ((k = S16(L, 2)) < 0);
        PTR(rh, 0x160) = q; PTR(rh, 0x178) = L;
    }
    o = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)(uint16_t)k * 16); if (o) { PTR(rh, 0x168) = o; int j = S16(o, 2); if (j >= 0) { uint8_t *z = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)j * 16); __builtin_prefetch(z, 1, 3); __builtin_prefetch(z + 0x90, 0, 3); } }
    return o;
}
/* Texto alterável do objeto comparado com constante (2/35, main+0xb5ca0). */
static int lf_f_text(uint8_t *rh, uint8_t *c) {
    uint8_t *p2 = c + 0x10 + S16(c, 0x10); int op = S16(p2, 4), n = S16(c, 0x14); uint32_t q = 0;
    if (U16(c, 0x12) == 0x3e || n < 0 || U32(p2, 6) != LF_STR || !lf_tok_end(p2 + 6 + S16(p2, 10)) || (unsigned)op > 1) return -1;
    const char *k = (const char *)p2 + 12; uint8_t *o = lf_first(U16(c, 8), &q); if (!o) return 0;
    for (; o; o = lf_next(rh)) {
        int off = (int)U32(o, 0x90), ok = 0;
        if (off) { const char *v = NULL; if (n < (int)U32(o + off, 0x18) && PTR(o + off, 0x10)) v = ((const char **)PTR(o + off, 0x10))[n]; if (!v) v = ""; ok = (*v == *k && !strcmp(v, k)) == !op; }
        if (!ok) { q--; lf_unlink(rh); }
    }
    return q != 0;
}
/* Valor alterável comparado com inteiro constante (2/41, main+0xb6660). */
static int lf_f_val(uint8_t *rh, uint8_t *c) {
    uint8_t *p1 = c + 0x10, *p2 = p1 + S16(p1, 0); int op = S16(p2, 4), n = S16(p1, 4), k; uint32_t q = 0;
    if (n < 0 || U32(p2, 6) != LF_INT || (unsigned)op > 5) return -1;
    k = (int)U32(p2, 12); uint8_t *o = lf_first(U16(c, 8), &q); if (!o) return 0;
    for (; o; o = lf_next(rh)) {
        int off = (int)U32(o, 0x90), ok = 0;
        if (off) { if ((int)U32(o + off, 8) > n) { uint8_t *v = PTR(o + off, 0) + (size_t)n * 16; uint32_t t = U32(v, 0);
                if (!t) ok = lf_cmp((int)U32(v, 8), k, op);
                else if (t == 2) ok = ((int (*)(void *, int, int))(LF_MAIN + 0x9b2a8))(v, k, op); }
            else ok = lf_cmp(0, k, op); }
        if (!ok) { q--; lf_unlink(rh); }
    }
    return q != 0;
}
/* Camada visível pelo nome (33/91, main+0x12c590): o jogo compara o nome com o de todas as camadas, centenas de vezes por passo com a mesma
 * pergunta. Aqui a posição da camada fica guardada e a visibilidade é lida na hora. Só responde "não"; o "sim" passa pela função do jogo, que
 * também cuida da seleção. */
static int lf_f_layer(uint8_t *rh, uint8_t *c) {
    static int pos; uint8_t *t = c + 0x16, *L, *o, *y; if (S16(c, 8) < 0 || U8(c, 12) != 1 || U32(t, 0) != LF_STR || !lf_tok_end(t + S16(t, 4))) return -1;
    L = PTR(rh, 0x40) + (size_t)U16(c, 8) * 0x88; if (U32(L, 8) == U32(rh, 0x15c) || (int)U32(L, 0x1c) < 1 || S16(L, 0x12) < 0) return -1;
    o = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)U16(L, 0x12) * 16); if (!o) return -1;
    y = PTR(PTR(o, 8), 0x10); const int n = (int)U32(y, 0x38); uint8_t *a = PTR(y, 0x40); const char *k = (const char *)t + 6;
    if (pos >= n || !PTR(a, (size_t)pos * 0x88) || strcmp((const char *)PTR(a, (size_t)pos * 0x88), k)) {
        for (pos = 0; pos < n; pos++) { const char *m = (const char *)PTR(a, (size_t)pos * 0x88); if (m && !strcasecmp(m, k)) break; }
        if (pos >= n) { pos = 0; return -1; }
    }
    uint32_t f = U32(a + (size_t)pos * 0x88, 0x3c); const int vis = (f & 0x3fff0 & 0xfffe001fU) == 0x10 || (f >> 18 & 1); return vis == (U8(c, 11) & 1) ? 0 : -1; /* igual para todos os objetos de camada; bit 0 de +11 = negada */
}
static inline int lf_fast(uint8_t *c) {
    switch (U32(c, 2)) {
        case 0xfffdffffU: return lf_f_array(LF_RHP, c);
        case 0xffdc0002U: return lf_f_text(LF_RHP, c);
        case 0xffd60002U: return lf_f_val(LF_RHP, c);
    }
    return -1;
}
static uint64_t lf_chk_n[4], lf_chk_bad, lf_chk_or;
static int lf_cond_chk(uint8_t *c, lf_cond_t f) {
    static unsigned vez; const int tipo = S16(c, 2), obj = tipo >= 2, cam = U32(c, 2) == 0xffa40021U; uint32_t n1 = 0, n2 = 0; int a, b;
    if (cam) { a = lf_f_layer(LF_RHP, c); b = f(c) != 0; if (a < 0) return b; lf_chk_n[3]++; }
    else if (++vez & 1) { a = lf_fast(c); if (a < 0) return f(c); if (obj) lf_first(U16(c, 8), &n1); b = f(c) != 0; if (obj) lf_first(U16(c, 8), &n2); }
    else { b = f(c) != 0; if (obj) lf_first(U16(c, 8), &n1); a = lf_fast(c); if (a < 0) return b; if (obj) lf_first(U16(c, 8), &n2); }
    if (!cam) lf_chk_n[tipo < 0 ? 0 : S16(c, 4) == -36 ? 1 : 2]++;
    if (a != b || n1 != n2) { if (lf_chk_bad++ < 20) { printf("LF_EVCHK_DIF tipo=%d num=%d oi=%u atalho=%d original=%d n=%u/%u ordem=%u\n", tipo, S16(c, 4), U16(c, 8), a, b, n1, n2, vez & 1); fflush(stdout); } }
    return b;
}
/* Avaliador de expressões (main+0x9b500): expressão de uma constante só responde na hora; o resto segue no original. */
extern uint8_t *lf_expr_orig(void);
__asm__(".text\n.p2align 2\nlf_expr_orig:\n stp x29,x30,[sp,#-0x40]!\n stp x24,x23,[sp,#0x10]\n stp x22,x21,[sp,#0x20]\n stp x20,x19,[sp,#0x30]\n ldr x16,1f\n br x16\n .p2align 3\n1: .quad 0x80a0510\n");
static uint8_t *lf_expr(void) {
    uint8_t *rh = LF_RHP, *t = PTR(rh, 0x810); const uint32_t k = U32(t, 0);
    if (k == LF_INT || k == LF_STR) { uint8_t *q = t + S16(t, 4);
        if (lf_tok_end(q)) { int d = (int)U32(rh, 0x808); uint8_t *v = rh + 0x818 + ((ptrdiff_t)d + 1) * 16; U32(rh + (ptrdiff_t)d * 4, 0x1818) = 0; PTR(rh, 0x810) = q;
            if (k == LF_INT) { U32(v, 0) = 0; U32(v, 8) = U32(t, 6); } else { U32(v, 0) = 1; PTR(v, 8) = t + 6; } return v; } }
    return lf_expr_orig();
}
/* ou = 1 dentro de grupo OU: ali a seleção de uma condição falsa ainda vale, então não usa o atalho da camada. */
static inline int lf_eval(uint8_t *c, lf_cond_t f, int ou) {
    if (!lf_ev_fast) return f(c);
    if (U32(c, 2) == 0xffa40021U && !ou) return lf_f_layer(LF_RHP, c) ? f(c) : 0;
    int r = lf_fast(c); return r >= 0 ? r : f(c);
}
static inline int lf_cond(uint8_t *c, int ou) {
    int code = S16(c, 2); lf_cond_t f = LF_CONDS[code];
    if (lf_ev_chk) return ou && U32(c, 2) == 0xffa40021U ? f(c) : lf_cond_chk(c, f);
    if (!lf_ev_stat) return lf_eval(c, f, ou);
    uint64_t t = lf_tick(); int r = lf_eval(c, f, ou); t = lf_tick() - t;
    unsigned k = ((unsigned)(code + 7) & 63) << 8 | ((unsigned)~S16(c, 4) & 255); lf_ec[k].n++; lf_ec[k].ok += r != 0; lf_ec[k].t += t;
    return r;
}
static void lf_ev_dump(void) {
    static uint64_t last; uint64_t f = xx_gl.total_frames;
    if (f < last + 120) return;
    double q = (double)(f - last), ms = 1000.0 / 24000000.0; last = f;
    printf("LF_EV f=%llu listas/q=%.1f grupos/q=%.0f ou/q=%.1f acoes/q=%.0f acoes-ms/q=%.2f total-ms/q=%.2f\n", (unsigned long long)f, lf_elists / q, lf_eg / q, lf_eor / q, lf_eact / q, lf_eact_t * ms / q, lf_e_total * ms / q);
    for (int j = 0; j < 22; j++) { unsigned b = 0; for (unsigned i = 1; i < 16384; i++) if (lf_ec[i].t > lf_ec[b].t) b = i;
        if (!lf_ec[b].t) break;
        int cod = (int)(b >> 8) - 7, num = (int)(b & 255); uint64_t fn = 0;
        if (cod == -1) fn = *(uint64_t *)(LF_MAIN + 0x1fe038 + num * 8); else if (cod >= 2 && num < 0x50) fn = *(uint64_t *)(LF_MAIN + 0x1fcfa0 + num * 8);
        printf("LF_EVC cod=%d num=%d fn=main+0x%llx n/q=%.0f ok/q=%.0f ms/q=%.2f ns=%.0f\n", cod, num, (unsigned long long)(fn ? fn - LF_MAIN : 0), lf_ec[b].n / q, lf_ec[b].ok / q, lf_ec[b].t * ms / q, lf_ec[b].t * 41.67 / lf_ec[b].n);
        lf_ec[b].t = 0; }
    memset(lf_ec, 0, sizeof(lf_ec)); lf_eg = lf_eact = lf_eact_t = lf_eor = lf_elists = lf_e_total = 0; fflush(stdout);
}
static inline void lf_run_actions(uint8_t *a) {
    if (!lf_ev_stat) { lf_actions(a); return; }
    uint64_t t = lf_tick(); lf_actions(a); lf_eact++; lf_eact_t += lf_tick() - t;
}
/* Depois de um grupo OU verdadeiro: refaz a seleção de cada tipo marcado com os objetos sinalizados (bit 0x1000 de +0x8c). */
/* O original varre os ~800 tipos (110 KB) a cada grupo OU verdadeiro: 6,6% da thread no R36S. lf_or_end só marca os que estão na pilha
 * 0x1c80..0x1c88, então basta guardá-los. Mais de LF_OR_MAX tipos: varredura completa. */
#define LF_OR_MAX 64
typedef struct { int n; uint8_t *t[LF_OR_MAX]; } lf_or_set;
static void lf_or_close(uint8_t *rh, lf_or_set *q) {
    uint8_t **a = (uint8_t **)PTR(rh, 0x1c80), **b = (uint8_t **)PTR(rh, 0x1c88);
    if (!b) q->n = LF_OR_MAX + 1;
    else for (; a < b; a++) if (U32(*a, 0xc) != U32(rh, 0x6b8)) { int i = 0; if (q->n > LF_OR_MAX) break; while (i < q->n && q->t[i] != *a) i++; if (i < q->n) continue; if (q->n == LF_OR_MAX) { q->n++; break; } q->t[q->n++] = *a; }
    lf_or_end();
}
static void lf_or_rebuild(const lf_or_set *q) {
    uint8_t *rh = LF_RHP; const int todos = q->n > LF_OR_MAX; int j = 0;
    for (uint8_t *p = todos ? PTR(rh, 0x40) : NULL; todos ? S16(p, 0) != -1 : j < q->n; p += 0x88, j++) {
        if (!todos) p = q->t[j];
        if (U32(p, 0xc) != U32(rh, 0x6b8)) continue;
        U32(p, 8) = U32(rh, 0x15c);
        uint8_t *prev = p;
        for (int i = S16(p, 0x12); i >= 0;) {
            uint8_t *o = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)(uint16_t)i * 16);
            if (!o) return;
            if (U8(o, 0x8d) & 0x10) { U16(prev, 2) = (uint16_t)i; prev = o; U16(o, 2) = 0xffff; }
            i = S16(o, 0x16);
        }
    }
}
/* ---- Tabela de rejeição (LF_EVTAB=0 desliga) ----
 * Os dados dos ~3.700 grupos de um passo passam de 1 MB e o L2 do A35 tem 256 KB: o custo é buscar memória só para dizer "não".
 * Cada grupo simples (sem OU) ganha 16 bytes com uma das condições iniciais sem efeito colateral; se ela é falsa, o grupo inteiro é falso e
 * o dado dele nem é tocado. Condições antes dela também têm de ser puras. Refeita a cada sala. */
typedef struct { uint8_t k, b; uint16_t oi; int16_t x; uint16_t oi2; int32_t n; uint32_t off; } lf_rec;
enum { LF_K_NADA, LF_K_VETOR, LF_K_CAMADA, LF_K_VALOR, LF_K_VETOR_VAR, LF_K_VAZIO };
static int lf_ev_tab = 1; static lf_rec lf_pool[49152]; static unsigned lf_pool_n; static uint64_t lf_tab_rej;
static struct { uint32_t *l; lf_rec *r; uint32_t usos, n; } lf_tabs[512]; static const char *lf_nomes[16]; static unsigned lf_nomes_n;
static int lf_kcval(uint8_t *o, int x, int y) {
    uint8_t *arr = o ? PTR(o, 0xc8) : NULL; if (!arr) return 0;
    int f = (int)U32(arr, 12), b = f >> 2 & 1, z = (int)U32(arr, 0x18); x -= b; y -= b;
    if ((x | y | z) < 0 || !(f & 1) || x >= (int)U32(arr, 0) || y >= (int)U32(arr, 4) || z >= (int)U32(arr, 8)) return 0;
    return *(int32_t *)(arr + 0x20 + 4 * (size_t)((uint32_t)((int)U32(arr, 4) * z + y) * U32(arr, 0) + (uint32_t)x));
}
static int lf_layer_vis(uint8_t *rh, unsigned oi, const char *k) { /* 1/0, ou -1 se não sabe */
    static int pos; uint8_t *L = PTR(rh, 0x40) + (size_t)oi * 0x88, *o, *y; if ((int)U32(L, 0x1c) < 1 || S16(L, 0x12) < 0) return -1;
    o = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)U16(L, 0x12) * 16); if (!o) return -1;
    y = PTR(PTR(o, 8), 0x10); const int n = (int)U32(y, 0x38); uint8_t *a = PTR(y, 0x40);
    if (pos >= n || !PTR(a, (size_t)pos * 0x88) || strcmp((const char *)PTR(a, (size_t)pos * 0x88), k)) {
        for (pos = 0; pos < n; pos++) { const char *m = (const char *)PTR(a, (size_t)pos * 0x88); if (m && !strcasecmp(m, k)) break; }
        if (pos >= n) { pos = 0; return -1; } }
    uint32_t f = U32(a + (size_t)pos * 0x88, 0x3c); return (f & 0x3fff0 & 0xfffe001fU) == 0x10 || (f >> 18 & 1);
}
static inline int lf_rejeita(uint8_t *rh, const lf_rec *q) { /* 1 = o grupo é falso com certeza */
    switch (q->k) {
        case LF_K_VETOR: return lf_kcval(lf_expr_obj(rh, q->oi), q->x, q->b) != q->n;
        case LF_K_CAMADA: return lf_layer_vis(rh, q->oi, lf_nomes[q->n]) == q->b;
        case LF_K_VAZIO: return S16(PTR(rh, 0x40) + (size_t)q->oi * 0x88, 0x12) < 0;
        case LF_K_VALOR: { int i = S16(PTR(rh, 0x40) + (size_t)q->oi * 0x88, 0x12);
            for (int lim = 0; i >= 0; lim++) { uint8_t *o = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)(uint16_t)i * 16); if (!o) return 0; if (lim > 40) return 0;
                int off = (int)U32(o, 0x90); if (off) { int v = 0; if ((int)U32(o + off, 8) > q->x) { uint8_t *e = PTR(o + off, 0) + (size_t)q->x * 16; if (U32(e, 0)) return 0; v = (int)U32(e, 8); } if (lf_cmp(v, q->n, q->b)) return 0; }
                i = S16(o, 0x16); }
            return 1; }
        case LF_K_VETOR_VAR: { uint8_t *o = lf_expr_obj(rh, q->oi2); int off, x = 0;
            if (o && (off = (int)U32(o, 0x90)) != 0 && (int)U32(o + off, 8) > q->x) { uint8_t *v = PTR(o + off, 0) + (size_t)q->x * 16; if (U32(v, 0)) return 0; x = (int)U32(v, 8); }
            return lf_kcval(lf_expr_obj(rh, q->oi), x, q->b) != q->n; }
    }
    return 0;
}
/* Classifica uma condição. 0 = não pura (para); 1 = pura; preenche o registro se servir. */
static int lf_classe(uint8_t *c, lf_rec *q) {
    memset(q, 0, sizeof(*q)); uint8_t *t = c + 0x16, *p2 = c + 0x10 + S16(c, 0x10);
    switch (U32(c, 2)) {
        case 0xfffdffffU: {
            if (U32(t, 0) != 0x00560024U || S16(t, 8) < 0 || S16(p2, 4) || U32(p2, 6) != LF_INT || !lf_tok_end(p2 + 6 + S16(p2, 10))) return 0;
            uint8_t *a = t + S16(t, 4), *y = a + S16(a, 4); if (U32(y, 0) != 0xfffdffffU) return 0;
            y += S16(y, 4); if (U32(y, 0) != LF_INT || U32(y, 6) > 255) return 0;
            uint8_t *f = y + S16(y, 4); if (U32(f, 0) != 0xfffeffffU || !lf_tok_end(f + S16(f, 4))) return 0;
            q->oi = U16(t, 8); q->b = (uint8_t)U32(y, 6); q->n = (int32_t)U32(p2, 12);
            if (U32(a, 0) == LF_INT && U32(a, 6) < 32768) { q->k = LF_K_VETOR; q->x = (int16_t)U32(a, 6); return 1; }
            if (U32(a, 0) == 0x00100002U && S16(a, 8) >= 0 && S16(a, 10) >= 0) { q->k = LF_K_VETOR_VAR; q->oi2 = U16(a, 8); q->x = S16(a, 10); return 1; }
            return 0; }
        case 0xffa40021U: {
            if (S16(c, 8) < 0 || U8(c, 12) != 1 || U32(t, 0) != LF_STR || !lf_tok_end(t + S16(t, 4))) return 0;
            const char *k = (const char *)t + 6; unsigned i = 0; while (i < lf_nomes_n && strcmp(lf_nomes[i], k)) i++;
            if (i == lf_nomes_n) { if (i == 16) return 1; lf_nomes[lf_nomes_n++] = k; }
            q->k = LF_K_CAMADA; q->oi = U16(c, 8); q->b = U8(c, 11) & 1; q->n = (int32_t)i; return 1; }
        case 0xffd60002U: {
            if (S16(c, 8) < 0) return 0;
            q->oi = U16(c, 8); q->k = LF_K_VAZIO;
            if (S16(c, 0x14) >= 0 && U32(p2, 6) == LF_INT && (unsigned)S16(p2, 4) <= 5) { q->k = LF_K_VALOR; q->x = S16(c, 0x14); q->b = (uint8_t)S16(p2, 4); q->n = (int32_t)U32(p2, 12); }
            return 1; }
        case 0xffdc0002U: if (S16(c, 8) < 0) return 0; q->oi = U16(c, 8); q->k = LF_K_VAZIO; return 1; /* texto: só sabe rejeitar se não há objeto */
        case 0xffd30002U: if (S16(c, 8) < 0) return 0; q->oi = U16(c, 8); q->k = LF_K_VAZIO; return 0; /* 2/44: idem, e não deixa olhar adiante */
        case 0xfffc0002U: if (S16(c, 8) < 0 || (U8(c, 11) & 1)) return 0; q->oi = U16(c, 8); q->k = LF_K_VAZIO; return 0; /* colisão 2/3 */
    }
    return 0;
}
static lf_rec *lf_tabela(uint8_t *rh, uint32_t *l) {
    static uint8_t *a98, *a40; static uint32_t passo; uint32_t p = U32(rh, 0x108);
    if (PTR(rh, 0x98) != a98 || PTR(rh, 0x40) != a40 || p < passo) { a98 = PTR(rh, 0x98); a40 = PTR(rh, 0x40); memset(lf_tabs, 0, sizeof(lf_tabs)); lf_pool_n = lf_nomes_n = 0; }
    passo = p; if (p < 2) return NULL;
    unsigned h = (unsigned)(((uintptr_t)l >> 2) * 2654435761U >> 23) & 511, i = 0;
    while (lf_tabs[h].l && lf_tabs[h].l != l) { if (++i == 8) return NULL; h = (h + 1) & 511; }
    lf_tabs[h].l = l; if (lf_tabs[h].r || lf_tabs[h].usos == 0xffffffffU) return lf_tabs[h].r;
    if (++lf_tabs[h].usos < 3) return NULL;
    unsigned n = 0; while (l[2 * n] != 0xffffffffU) n++;
    if (n < 4 || lf_pool_n + n + 1 > sizeof(lf_pool) / sizeof(*lf_pool)) { lf_tabs[h].usos = 0xffffffffU; return NULL; }
    lf_rec *t = lf_pool + lf_pool_n; lf_pool_n += n + 1; unsigned uso = 0; static const uint8_t ordem[] = {0, 5, 4, 2, 3, 1};
    for (unsigned j = 0; j < n; j++) {
        uint8_t *g = PTR(rh, 0xa0) + l[2 * j], *c = g + 0x10; lf_rec m = {0}, q;
        if (!(U8(g, 5) & 4)) for (; S16(c, 4) < 0; c += S16(c, 0)) { int pura = lf_classe(c, &q); if (ordem[q.k] > ordem[m.k]) m = q; if (!pura) break; }
        m.off = l[2 * j]; t[j] = m; uso += m.k != 0; }
    memset(t + n, 0, sizeof(*t)); t[n].off = 0xffffffffU;
    if (n > 500) { printf("LF_EVTAB lista=%u com-regra=%u total=%u\n", n, uso, lf_pool_n); fflush(stdout); }
    lf_tabs[h].n = n; return lf_tabs[h].r = t;
}
/* Prefetch em estágios: cada grupo, cada tipo (oiList) e cada primeiro objeto é uma falta de L2 (~150 ns no A35). LF_EVPF=0 desliga. */
static int lf_ev_pf = 1;
#define PF(p) __builtin_prefetch((const void *)(p), 0, 3)
static inline void lf_ev_ahead(uint8_t *rh, uint32_t *l, uint32_t **pf, const lf_rec *t, const uint32_t *l0) {
    uint32_t *f = *pf; uint8_t *base = PTR(rh, 0xa0);
    if (f < l) f = l;
    if (t) { /* com tabela: adianta só os grupos que vão mesmo ser avaliados */
        while (f < l + 2 * 8 && f[0] != 0xffffffffU) { const lf_rec *q = t + (f - l0) / 2; PF(q + 6); if (!q->k || !lf_rejeita(rh, q)) { uint8_t *g = base + f[0]; PF(g); PF(g + 48); } f += 2; }
        *pf = f; return; }
    while (f < l + 2 * 10 && f[0] != 0xffffffffU) { uint8_t *g = base + f[0]; PF(g); PF(g + 48);
        if (f >= l + 2 * 5) { uint32_t o = f[-10]; if (o != 0xffffffffU) { uint8_t *c = base + o + 0x10; if (S16(c, 2) >= 2 && S16(c, 8) >= 0) PF(PTR(rh, 0x40) + (size_t)U16(c, 8) * 0x88); } }
        if (f >= l + 2 * 8) { uint32_t o = f[-16]; uint8_t *c = base + o + 0x10; if (S16(c, 2) >= 2 && S16(c, 8) >= 0) { int k = S16(PTR(rh, 0x40) + (size_t)U16(c, 8) * 0x88, 0x12); if (k >= 0) { uint8_t *ob = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)k * 16); PF(ob); PF(ob + 0x80); } } }
        f += 2; }
    *pf = f;
}
static void lf_tab_confere(uint8_t *rh, uint8_t *g, const lf_rec *q) { /* LF_EVCHK: o grupo rejeitado é falso também pelo original? */
    U16(rh, 0x6bc) = 0; U32(rh, 0x15c)++; uint8_t *c = g + 0x10; if (U16(g, 4) & 0x4000) return;
    do { if (!LF_CONDS[S16(c, 2)](c)) return; c += S16(c, 0); } while (S16(c, 4) < 0);
    if (lf_chk_bad++ < 20) { printf("LF_EVTAB_DIF regra=%d oi=%u x=%d b=%d n=%d\n", q->k, q->oi, q->x, q->b, q->n); fflush(stdout); }
}
static void lf_ev_list(uint32_t *l) {
    uint8_t *rh = LF_RHP;
    uint64_t t0 = 0; if (lf_ev_stat) { lf_elists++; if (!lf_e_nest++) { lf_ev_dump(); t0 = lf_tick(); } }
    U8(rh, 0x206) = 0;
    uint32_t off = l[0], *pf = l, *const l0 = l; const lf_rec *tab = lf_ev_tab ? lf_tabela(rh, l) : NULL;
    for (;; off = l[0]) {
        if (off == 0xffffffffU) break;
        if (tab) { const lf_rec *q = tab + (l - l0) / 2; if (q->off == off && q->k && lf_rejeita(rh, q)) { lf_tab_rej++; if (lf_ev_chk) lf_tab_confere(rh, PTR(rh, 0xa0) + off, q); l += 2; continue; } }
        if (lf_ev_pf) lf_ev_ahead(rh, l, &pf, tab, l0);
        uint8_t *g = PTR(rh, 0xa0) + off;
        if (U16(g, 4) & 0x4000) { do { l += 2; } while (l[0] != 0xffffffffU && l[0] == off); continue; }
        PTR(rh, 0x118) = g; PTR(rh, 0x730) = NULL; PTR(rh, 0x738) = NULL;
        lf_eg++;
        if (!(U8(g, 5) & 4)) {
            U16(rh, 0x6bc) = 0; U32(rh, 0x15c)++;
            uint8_t *c = g + 0x10; int ok;
            do { ok = lf_cond(c, 0); if (!ok) break; c += S16(c, 0); } while (S16(c, 4) < 0);
            if (ok && !U8(rh, 0x206)) { lf_run_actions(c); if (U16(g, 4) & 0x80) break; }
            l += 2; continue;
        }
        lf_eor++;
        U32(rh, 0x6b8)++;
        const int logico = (U16(g, 4) & 0x1000) != 0; const uint32_t sep = logico ? 0xffe7ffffU : 0xffe8ffffU;
        int any = 0; uint8_t *c; lf_or_set tocados; tocados.n = 0;
        do {
            U16(rh, 0x6bc) = 0; U32(rh, 0x15c)++; PTR(rh, 0x1c88) = PTR(rh, 0x1c80);
            c = PTR(rh, 0xa0) + l[1]; int ok = 1;
            do { int r = lf_cond(c, 1); if (!r) { if (logico) { ok = 0; break; } U16(rh, 0x6bc) = 1; } c += S16(c, 0); } while (S16(c, 4) < 0 && *(uint32_t *)(c + 2) != sep);
            if (logico) { if (ok) { lf_or_close(rh, &tocados); any = 1; } }
            else { lf_or_close(rh, &tocados); if (!U16(rh, 0x6bc)) any = 1; }
            l += 2;
        } while (l[0] != 0xffffffffU && PTR(rh, 0xa0) + l[0] == PTR(rh, 0x118));
        PTR(rh, 0x1c88) = NULL;
        if (!any) continue;
        if (lf_ev_chk && tocados.n <= LF_OR_MAX) { int m = 0; for (uint8_t *p = PTR(rh, 0x40); S16(p, 0) != -1; p += 0x88) m += U32(p, 0xc) == U32(rh, 0x6b8); lf_chk_or++; if (m != tocados.n && lf_chk_bad++ < 20) printf("LF_OR_DIF %d/%d\n", m, tocados.n); }
        U32(rh, 0x15c)++;
        lf_or_rebuild(&tocados);
        while (S16(c, 4) < 0) c += S16(c, 0);
        uint16_t fl = U16(PTR(rh, 0x118), 4);
        lf_run_actions(c);
        PTR(rh, 0x1c88) = NULL;
        if (fl & 0x80) break;
    }
    if (lf_ev_stat && !--lf_e_nest) lf_e_total += lf_tick() - t0;
}
/* Ritmo: o motor tem pulo de quadro próprio (main+0xd67fc: rh[0x7ac] >= 2 roda a lógica e não desenha), que este jogo não usa.
 * Se a lógica está atrasada em relação a 60 passos/s, pula o desenho, no máximo LF_SKIP seguidos (0 desliga). */
static int lf_skip_max = 3;
static void lf_pace(uint8_t *rh) {
    static uint64_t alvo, t0; static int seguidos; static unsigned passos, desenhos;
    const uint64_t passo = 24000000 / 60; uint64_t t = lf_tick();
    if (!alvo || t > alvo + 6 * passo || alvo > t + 2 * passo) alvo = t; /* sem dívida acumulada além de 6 passos */
    int atrasado = t > alvo + passo; alvo += passo; passos++;
    if (atrasado && seguidos < lf_skip_max && U16(rh, 0x28) == 0) { U32(rh, 0x7ac) = 2; seguidos++; } else { seguidos = 0; desenhos++; }
    if (!t0) t0 = t;
    if (t - t0 >= 48000000 && lf_ev_chk) { printf("LF_EVCHK vetor=%llu texto=%llu valor=%llu camada=%llu tabela=%llu ou=%llu diferencas=%llu\n", (unsigned long long)lf_chk_n[0], (unsigned long long)lf_chk_n[1], (unsigned long long)lf_chk_n[2], (unsigned long long)lf_chk_n[3], (unsigned long long)lf_tab_rej, (unsigned long long)lf_chk_or, (unsigned long long)lf_chk_bad); }
    if (t - t0 >= 48000000) { double s = (double)(t - t0) / 24e6; printf("LF_PASSO logica/s=%.1f desenhos/s=%.1f\n", passos / s, desenhos / s); fflush(stdout); passos = desenhos = 0; t0 = t; }
}
/* Diagnóstico (LF_WINSCAN=1): onde o motor guarda a janela 640x360 e o tamanho do quadro. */
static void lf_winscan(uint8_t *rh) {
    static int on = -1, n; static uint8_t *ant; if (on < 0) { const char *e = getenv("LF_WINSCAN"); on = e && *e == '1'; }
    if (!on || PTR(rh, 0x98) == ant || ++n > 12) return;
    ant = PTR(rh, 0x98); printf("LF_SALA quadro=%ux%u janela=%ux%u\n", U32(rh, 0xe0), U32(rh, 0xe4), U32(rh, 0x210), U32(rh, 0x214));
    struct { const char *n; uint8_t *p; size_t t; } a[] = {{"rh", rh, 0x1d00}, {"b48", *(uint8_t **)(LF_MAIN + 0x3aa0b48), 0x600}, {"b50", *(uint8_t **)(LF_MAIN + 0x3aa0b50), 0x400}};
    for (unsigned i = 0; i < 3; i++) { printf("LF_WIN %s=%p", a[i].n, (void *)a[i].p); if (a[i].p) for (size_t o = 0; o + 4 <= a[i].t; o += 4) { uint32_t v = U32(a[i].p, o); float f; memcpy(&f, &v, 4);
        if (v == 640 || v == 360 || v == 1280 || v == 720 || v == 432 || v == 768 || v == 1568 || v == 0x1680280 || f == 640.f || f == 360.f || f == 1280.f || f == 720.f) printf(" %zx:%s%g", o, v < 100000 ? "" : v == 0x1680280 ? "par" : "f", v < 100000 ? (double)v : f); }
        printf("\n"); }
    fflush(stdout);
}
/* Objetos de tela cheia feitos para 640x360 (vinhetas, sombras, fades: 894, 201, 895, 920, 1042, 2255, 7215...): no modo 4:3 esticam na vertical
 * até a altura da janela. Regra: 640x360 já com escala e canto igual ao da janela. Mesmos campos das ações do jogo "definir escala Y"
 * (main+0xc1bf0) e "definir Y" (main+0xc29e0). Depois de esticado mede 640x480 e não entra de novo na regra.
 * Nem toda imagem de 640x360 é só efeito: algumas trazem a moldura onde o jogo põe texto e ícones na posição original. Essas não esticam:
 *   1052 caixa de diálogo, 3044 caixa das estátuas (terminam transparentes embaixo) e 7151 pausa (os botões são a própria imagem);
 *   895 menu, 1042 mapa, 7200 configurações, 7116 assistência: páginas inteiras; enquanto abertas, a tela vira 640x360 centrada (lf_pagina).
 *   6974 moldura do item encontrado: cobre a tela até embaixo, então estica, e o ícone (964), que é a âncora dos textos, desce junto. */
static volatile int lf_sala_passos; /* lf_input.h */
static volatile int lf_pagina; /* agg_present.h */
static int lf_view_h;
static const int16_t lf_layout[] = {1052, 3044, 7151, 895, 1042, 7200, 7116};
static int lf_view_grow(uint8_t *rh, uint8_t *o, int h, int livre) { /* livre: tipo conhecido nos primeiros passos, ainda sem a rolagem certa */
    if (U32(o, 0x70) != 640 || U32(o, 0x74) != 360) return 0;
    const int nova = U8(rh, 0x207) & 1, vx = (int)U32(rh, nova ? 0x208 : 0xe8), vy = (int)U32(rh, nova ? 0x20c : 0xec), hy = (int)U32(o, 0x6c), y = (int)U32(o, 0x64);
    if (!livre && ((int)U32(o, 0x5c) - (int)U32(o, 0x68) != (vx < 0 ? 0 : vx) || y - hy != (vy < 0 ? 0 : vy))) return 0;
    float *sx = (float *)(o + 0x100), *sy = (float *)(o + 0x104); if (!(*sy > 0.f)) return 0;
    if (*(uint64_t *)(o + 0xa0) == LF_MAIN + 0xf6b30) { *(uint64_t *)(o + 0xa0) = LF_MAIN + 0xf6b50; *(uint64_t *)(o + 0xa8) = LF_MAIN + 0xf6ae0; }
    *sy *= (float)h / 360.f; int16_t cx[16] = {0};
    if (!(U32(o, 0x8c) & 1) && ((int (*)(void *, uint32_t, void *, float, float, float))(LF_MAIN + 0x91730))(*(void **)PTR(o, 8), U32(o, 0xfc), cx, *(float *)(o + 0x108), *sx, *sy)) {
        U32(o, 0x70) = (uint32_t)(int32_t)cx[6]; U32(o, 0x74) = (uint32_t)(int32_t)cx[7]; U32(o, 0x68) = (uint32_t)(int32_t)cx[10]; U32(o, 0x6c) = (uint32_t)(int32_t)cx[11]; }
    else U32(o, 0x74) = (uint32_t)h;
    if ((int)U32(o, 0x6c) != hy) { U32(o, 0x64) = (uint32_t)(y + (int)U32(o, 0x6c) - hy); U32(o, 0x174) = 0xffffffffU; U32(o, 0x120) = 1; }
    U32(o, 0x11c) = 1; return 1;
}
static void lf_view_full(uint8_t *rh) {
    static uint8_t *sala; static int passo, nk = 4; static int16_t conhecidos[32] = {201, 894, 920, 2255};
    int h = (int)U32(rh, 0x214); if (lf_view_h <= 360 || h <= 360 || h > lf_view_h) { lf_pagina = 0; return; }
    int pagina = 0, desce = 0;
    if (PTR(rh, 0x98) != sala) { sala = PTR(rh, 0x98); passo = 0; }
    const int tudo = passo < 64 || !(passo & 15), inicio = passo < 4; passo++;
    for (uint8_t *p = PTR(rh, 0x40); S16(p, 0) != -1; p += 0x88) {
        int i = S16(p, 0x12), k = 0; if (i < 0) continue;
        const int id = S16(p, 0); unsigned z = 0; while (z < sizeof(lf_layout) / sizeof(*lf_layout) && lf_layout[z] != id) z++;
        if (z < sizeof(lf_layout) / sizeof(*lf_layout)) {
            if (id == 7200 || id == 7116) pagina = 1;
            else if (id == 895) { uint8_t *o = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)(uint16_t)i * 16); int off = o ? (int)U32(o, 0x90) : 0; if (off && (int)U32(o + off, 8) > 0 && *(uint64_t *)(PTR(o + off, 0) + 8)) pagina = 1; } /* v0 = página aberta */
            continue; }
        while (k < nk && conhecidos[k] != S16(p, 0)) k++;
        if (!tudo && k == nk) continue;
        for (int lim = 0; i >= 0 && lim < 4096; lim++) {
            uint8_t *o = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)(uint16_t)i * 16); if (!o) break;
            i = S16(o, 0x16);
            const int cresceu = lf_view_grow(rh, o, h, inicio && k < nk); if (cresceu && id == 6974) desce = (80 * (h - 360) + 180) / 360; /* 80 = centro da moldura do título */
            if (cresceu && k == nk && nk < 32) { conhecidos[nk++] = S16(p, 0); printf("LF_VIEW_FULL oi=%d h=%d\n", S16(p, 0), h); fflush(stdout); }
        }
    }
    lf_pagina = pagina ? 1 + (h - 360) / 2 : 0;
    if (desce) for (uint8_t *p = PTR(rh, 0x40); S16(p, 0) != -1; p += 0x88) if (S16(p, 0) == 964)
        for (int i = S16(p, 0x12), lim = 0; i >= 0 && lim < 64; lim++) { uint8_t *o = *(uint8_t **)(PTR(rh, 0x1c78) + (size_t)(uint16_t)i * 16); if (!o) break; i = S16(o, 0x16); U32(o, 0x64) += (uint32_t)desce; U32(o, 0x174) = 0xffffffffU; U32(o, 0x120) = 1; U32(o, 0x11c) = 1; }
}
/* Só para teste (LF_TESTE_ITEM=segundos de sala[:item]): cria a janela de item com a ação do próprio jogo que cria a moldura 6974, trocando o objeto. */
static void lf_teste_item(uint8_t *rh) {
    static int em = -1, item; if (em < 0) { const char *e = getenv("LF_TESTE_ITEM"); em = e ? atoi(e) * 60 : 0; if (e && (e = strchr(e, ':'))) item = atoi(e + 1); }
    if (em && item && lf_sala_passos == em + 5) { /* ação do jogo "forçar quadro 0 da animação de 964", com o quadro pedido */
        static uint8_t g[128]; for (uint32_t *l = (uint32_t *)PTR(rh, 0x98); l[0] != 0xffffffffU; l += 2) { uint8_t *b = PTR(rh, 0xa0) + l[0], *a = b + 0x10; int n = -S16(b, 0);
            for (; a + 32 <= b + n; a += 2) if (S16(a, 0) >= 30 && S16(a, 0) < 64 && U32(a, 2) == 0x00280002U && S16(a, 6) == 964 && U32(a, 20) == LF_INT) {
                memcpy(g, b, 16); g[2] = 0; g[3] = 1; memcpy(g + 16, a, (size_t)S16(a, 0)); U32(g, 16 + 26) = (uint32_t)item; U32(rh, 0x15c)++;
                uint8_t *ant = PTR(rh, 0x118); PTR(rh, 0x118) = g; lf_actions(g + 16); PTR(rh, 0x118) = ant; printf("LF_TESTE_ITEM quadro=%d\n", item); fflush(stdout); return; } }
    }
    if (!em || lf_sala_passos != em) return;
    static const uint8_t cab[6] = {0x32, 0, 0xfb, 0xff, 0, 0}, fim[4] = {0xa8, 0x0f, 0x3e, 0x1b}; static uint8_t g[256]; uint32_t *l = (uint32_t *)PTR(rh, 0x98);
    for (; l[0] != 0xffffffffU; l += 2) { uint8_t *b = PTR(rh, 0xa0) + l[0], *a = b + 0x10; int n = -S16(b, 0);
        for (; a + 50 <= b + n; a += 2) if (!memcmp(a, cab, 6) && !memcmp(a + 40, fim, 4)) {
            memcpy(g, b, 16); g[2] = 0; g[3] = 1; memcpy(g + 16, a, 50); uint8_t *p = g + 16 + 14 + 4; S16(p, 0) = -1; S16(p, 4) = (int16_t)U32(rh, 0xe8); S16(p, 6) = (int16_t)U32(rh, 0xec); S16(p, 20) = 12;
            U16(g, 16 + 40) = 0x76; U16(g, 16 + 42) = 964; uint8_t *ant = PTR(rh, 0x118); PTR(rh, 0x118) = g; lf_actions(g + 16); PTR(rh, 0x118) = ant; printf("LF_TESTE_ITEM criado\n"); fflush(stdout); return; } }
    printf("LF_TESTE_ITEM acao nao achada\n"); fflush(stdout);
}
static void lf_ev_entry(uint32_t *l) {
    uint8_t *rh = LF_RHP; int principal = l == (uint32_t *)PTR(rh, 0x98) && __builtin_return_address(0) == (void *)(LF_MAIN + 0xd6654);
    if (principal) { lf_winscan(rh); if (lf_sala_passos || U32(rh, 0xe0) > 640) lf_sala_passos++; }
    lf_ev_list(l);
    if (principal) { lf_teste_item(LF_RHP); lf_view_full(LF_RHP); lf_pace(LF_RHP); }
}
/* Desvia a entrada de uma função do jogo para o host: ldr x16,#8; br x16; .quad alvo */
static void lf_hook_entry(uint64_t site, uint32_t expect, void *to, const char *name) {
    uint32_t *s = (uint32_t *)(uintptr_t)site;
    if (s[0] != expect) stop("LF_HOOK_OPCODE", site, s[0], 24);
    uint8_t *pg = (uint8_t *)(uintptr_t)(site & ~4095ULL); size_t n = ((site + 16 - 1) & ~4095ULL) - (site & ~4095ULL) + 4096;
    if (mprotect(pg, n, PROT_READ | PROT_WRITE)) stop("LF_HOOK_RW", site, (uint64_t)errno, 21);
    s[0] = 0x58000050U; s[1] = 0xd61f0200U; memcpy(s + 2, &to, 8);
    __builtin___clear_cache((char *)s, (char *)s + 16);
    if (mprotect(pg, n, PROT_READ | PROT_EXEC)) stop("LF_HOOK_RX", site, (uint64_t)errno, 21);
    printf("LF_HOOK %s main+0x%llx\n", name, (unsigned long long)(site - LF_MAIN));
}
/* 4:3 sem distorcer (LF_VIEW_H=480): o motor calcula a janela de cada quadro como min(tamanho do quadro, janela do aplicativo = 640x360).
 * Aqui a altura do aplicativo passa a LF_VIEW_H, então a sala mostra mais cenário em cima e embaixo; sala baixa fica com a própria altura e o
 * motor a centra. Só o menu (640x768, páginas empilhadas) fica em 360. Exige AGG_DISPLAY_H e XX_RENDER_H na mesma proporção. */
__attribute__((used)) int32_t lf_view_alt;
__asm__(".text\n.p2align 2\nlf_view_stub:\n mov w9,#360\n cmp w10,#640\n mov w16,#768\n ccmp w11,w16,#0,eq\n b.eq 1f\n"
        " adrp x9,lf_view_alt\n ldr w9,[x9,#:lo12:lf_view_alt]\n1: ret\n");
extern void lf_view_stub(void);
static void lf_view_site(uint64_t site, uint32_t expect, uint32_t novo) { /* novo = 0: bl para lf_view_stub */
    uint32_t *s = (uint32_t *)(uintptr_t)site; if (s[0] != expect) stop("LF_VIEW_OPCODE", site, s[0], 24);
    int64_t d = (int64_t)((uint64_t)(uintptr_t)lf_view_stub - site); if (d < -(1LL << 27) || d >= (1LL << 27)) stop("LF_VIEW_RANGE", site, (uint64_t)d, 24);
    void *pg = (void *)(uintptr_t)(site & ~4095ULL);
    if (mprotect(pg, 4096, PROT_READ | PROT_WRITE)) stop("LF_VIEW_RW", site, (uint64_t)errno, 21);
    s[0] = novo ? novo : 0x94000000U | ((uint32_t)(d >> 2) & 0x3ffffffU); __builtin___clear_cache((char *)s, (char *)(s + 1));
    if (mprotect(pg, 4096, PROT_READ | PROT_EXEC)) stop("LF_VIEW_RX", site, (uint64_t)errno, 21);
}
static void lf_view_install(void) {
    const char *e = getenv("LF_VIEW_H"); lf_view_h = e ? atoi(e) : 0; if (lf_view_h <= 360 || lf_view_h > 640) return;
    lf_view_alt = lf_view_h; lf_view_site(LF_MAIN + 0x1494e8, 0x79c03f89U, 0); lf_view_site(LF_MAIN + 0x14ae14, 0x79c03e69U, 0);
    lf_view_site(LF_MAIN + 0x14e410, 0x79c03d08U, 0x52800008U | (uint32_t)lf_view_h << 5); /* superfície final: min(janela, aplicativo) */
    lf_view_site(LF_MAIN + 0x4ee9c, 0xf2c05a09U, 0xf2c00009U | (uint32_t)(2 * lf_view_h) << 5); /* tela 1280x720 fixa -> 1280x(2*altura) */
    printf("LF_VIEW_H %d\n", lf_view_h);
}
static void lf_ev_install(void) {
    lf_view_install();
    const char *e = getenv("LF_EV"), *s = getenv("LF_EVSTAT");
    lf_ev_stat = s && *s == '1';
    if (e && *e == '0') return;
    { const char *p = getenv("LF_EVPF"); lf_ev_pf = !(p && *p == '0'); p = getenv("LF_SKIP"); if (p && *p) lf_skip_max = atoi(p); }
    { const char *p = getenv("LF_EVFAST"); lf_ev_fast = !(p && *p == '0'); p = getenv("LF_EVTAB"); lf_ev_tab = lf_ev_fast && !(p && *p == '0'); p = getenv("LF_EVCHK"); lf_ev_chk = p && *p == '1'; if (lf_ev_chk) lf_ev_stat = 0; }
    if (lf_ev_fast) lf_hook_entry(LF_SDK_MEMSET, 0xd421a000U, (void *)xx_native_memset, "memset"); /* o runtime trocava a entrada por uma armadilha (sinal): ~2,5% da thread; esta mantém o zero preguiçoso */
    if (lf_ev_fast) lf_hook_entry(LF_MAIN + 0x9b500, 0xa9bc7bfdU, (void *)lf_expr, "expressoes");
    lf_hook_entry(LF_EV_SITE, 0xa9ba7bfdU, (void *)lf_ev_entry, "eventos");
}
#endif

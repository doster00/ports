/* Aggelos: motor de eventos mais rápido na vila da floresta (experiments/2026-12-03-evfast.md).
 *
 * Três peças, todas com a mesma semântica do código original do main:
 *  1. Seleção de grupo qualificador (0x8161570, ramo de oi negativo, gancho em 0x8161614): reimplementada em C.
 *     Tipos com >= AGG_TC_MIN objetos têm uma lista compacta (ponteiros e números do encadeamento +0x1e).
 *     A lista só serve para prefetch com antecedência: o percurso continua seguindo o encadeamento real, e cada
 *     elo é conferido (número esperado e objl[num] == ponteiro guardado). Divergência → segue o percurso simples
 *     do original a partir daquele ponto e regrava a lista. Logo o resultado é o do original em qualquer caso.
 *  2. Condição "valor alterável [idx] compara com constante inteira" (0x813b450, gancho na entrada): laço em C,
 *     com prefetch em três estágios (objeto, bloco de valores, entrada do valor) guiado pela lista compacta.
 *     Constante não inteira ou índice negativo → código original.
 *  3. Laço de candidatos da condição "colide com" (0x81388a8): prefetch do objeto 8 posições adiante por tabela
 *     (agg_pft[num], preenchida junto com a lista compacta; prfm não falha com ponteiro velho).
 *
 * AGG_EVFAST: 0 = desligado, 1 = ligado, 2 = ligado + verificação: em cada chamada (nível externo) roda primeiro o
 * caminho original, guarda o estado que ele escreve (e+2/+4/+8 dos tipos, o+2 de todos os objetos, rh+0x180/188/198,
 * fila rh+0x1c98, contagem e retorno), restaura, roda o caminho novo e compara. Divergência → fica o do original
 * e registra AGG_EVFAST_MISMATCH. Estatística a cada 120 quadros com AGG_EVFAST >= 2 (ou AGG_EVFAST_STATS=1). */
#ifndef AGG_EVFAST_H
#define AGG_EVFAST_H

#define AGG_EV_RH() (*(uint8_t **)(*(uint8_t **)(uintptr_t)0x8587118ULL + 0xe8))
#define AGG_EV_SEL_SITE 0x8161614ULL /* mvn w9, w0 (oi negativo) */
#define AGG_EV_ALT_SITE 0x813b450ULL /* str d8, [sp, #-0x50]! */
#define AGG_EV_COL_SITE 0x81388a8ULL /* ldr x23, [x9, x8] */
#define AGG_G_SEL ((void *(*)(uint32_t, int32_t *))(uintptr_t)0x8161570ULL)
#define AGG_G_ALT ((uint64_t(*)(uint8_t *))(uintptr_t)0x813b450ULL)

#define AGG_TC_MIN 64
#define AGG_TC_MAX 4096
#define AGG_TC_SLOTS 4
#define AGG_PF_D_WALK 16 /* antecedência na reconstrução da seleção */
#define AGG_PF_D_TAB 8   /* antecedência da tabela do laço de colisão */

static unsigned agg_ev_mode, agg_ev_stats;
static int agg_ev_force_orig, agg_ev_depth;
static uint64_t agg_pft[32768];
enum { EV_SEL, EV_SEL_ORIG, EV_WALK_HIT, EV_WALK_PART, EV_WALK_PLAIN, EV_ALT, EV_ALT_FB, EV_VERIFY, EV_MISMATCH, EV_NST };
static uint64_t agg_ev_st[EV_NST], agg_ev_lastf;

struct agg_tc {
    uint8_t *e;
    uint64_t use;
    uint32_t stamp; /* carimbo do evento (rh+0x17c) do último percurso conferido */
    int32_t n;
    uint8_t *obj[AGG_TC_MAX];
    int16_t num[AGG_TC_MAX];
};
static struct agg_tc agg_tcs[AGG_TC_SLOTS];
static uint64_t agg_tc_clock;
static struct agg_tc *agg_tc_find(const uint8_t *e) {
    for (unsigned i = 0; i < AGG_TC_SLOTS; i++) if (agg_tcs[i].e == e) return &agg_tcs[i];
    return NULL;
}
static struct agg_tc *agg_tc_get(uint8_t *e) {
    struct agg_tc *c = agg_tc_find(e);
    if (c) { c->use = ++agg_tc_clock; return c; }
    c = &agg_tcs[0];
    for (unsigned i = 1; i < AGG_TC_SLOTS; i++) if (agg_tcs[i].use < c->use) c = &agg_tcs[i];
    c->e = e; c->n = 0; c->stamp = 0; c->use = ++agg_tc_clock;
    return c;
}
static void agg_tc_pft(const struct agg_tc *c, int32_t from) {
    for (int32_t k = from < 0 ? 0 : from; k < c->n; k++)
        agg_pft[(uint16_t)c->num[k] & 0x7fff] = k + AGG_PF_D_TAB < c->n ? (uint64_t)(uintptr_t)c->obj[k + AGG_PF_D_TAB] : 0;
}

static void agg_ev_tick(void) {
    uint64_t f = xx_gl.total_frames;
    if (!agg_ev_stats || f == agg_ev_lastf || f % 120) return;
    agg_ev_lastf = f;
    printf("AGG_EVFAST frame=%llu sel=%llu sel_orig=%llu walk_hit=%llu walk_part=%llu walk_plain=%llu alt=%llu alt_fb=%llu "
           "verify=%llu mismatch=%llu\n", (unsigned long long)f, (unsigned long long)agg_ev_st[EV_SEL],
           (unsigned long long)agg_ev_st[EV_SEL_ORIG], (unsigned long long)agg_ev_st[EV_WALK_HIT],
           (unsigned long long)agg_ev_st[EV_WALK_PART], (unsigned long long)agg_ev_st[EV_WALK_PLAIN],
           (unsigned long long)agg_ev_st[EV_ALT], (unsigned long long)agg_ev_st[EV_ALT_FB],
           (unsigned long long)agg_ev_st[EV_VERIFY], (unsigned long long)agg_ev_st[EV_MISMATCH]);
    for (unsigned i = 0; i < AGG_TC_SLOTS; i++)
        if (agg_tcs[i].e) printf("AGG_EVFAST tc oi=%d n=%d count=%d\n", *(int16_t *)agg_tcs[i].e, agg_tcs[i].n,
                                 *(int32_t *)(agg_tcs[i].e + 0x1c));
}

/* Refaz a seleção de um tipo (e = entrada de 128 B da lista de oi), já com carimbo gravado e rh+0x6dc == 0.
 * Igual a 0x81618b8..0x81618fc: e+2 = primeiro; o+2 = o+0x1e para todo o encadeamento; e+4 = e+0x1c.
 * Objeto nulo no meio: contagem 0 e e+4 intocado (como o original). */
static int32_t agg_ev_walk(uint8_t *e, uint8_t *objl, uint32_t stamp) {
    int16_t num = *(int16_t *)(e + 0x12);
    *(int16_t *)(e + 2) = num;
    if (num < 0) { *(int32_t *)(e + 4) = 0; return 0; }
    struct agg_tc *c = *(int32_t *)(e + 0x1c) >= AGG_TC_MIN ? agg_tc_get(e) : NULL;
    int32_t i = 0;
    if (c) {
        const int32_t n = c->n;
        while (i < n) {
            if (i + AGG_PF_D_WALK < n) __builtin_prefetch(c->obj[i + AGG_PF_D_WALK], 1, 3);
            if (c->num[i] != num) break;
            uint8_t *o = *(uint8_t **)(objl + (int64_t)c->num[i] * 16);
            if (o != c->obj[i]) break;
            int16_t nx = *(int16_t *)(o + 0x1e);
            *(int16_t *)(o + 2) = nx;
            num = nx;
            i++;
            if (nx < 0) break;
        }
        if (num < 0) {
            if (i != n) { c->n = i; agg_tc_pft(c, i - AGG_PF_D_TAB); agg_ev_st[EV_WALK_PART]++; }
            else agg_ev_st[EV_WALK_HIT]++;
            c->stamp = stamp;
            int32_t cnt = *(int32_t *)(e + 0x1c);
            *(int32_t *)(e + 4) = cnt;
            return cnt;
        }
        agg_ev_st[EV_WALK_PART]++;
    } else agg_ev_st[EV_WALK_PLAIN]++;
    /* percurso simples do original a partir de num (com c: regrava a lista dali em diante) */
    int32_t j = i, over = 0;
    while (num >= 0) {
        uint8_t *o = *(uint8_t **)(objl + (int64_t)num * 16);
        if (!o) {
            if (c) { c->n = over ? 0 : j; agg_tc_pft(c, i - AGG_PF_D_TAB); c->stamp = 0; }
            return 0;
        }
        if (c) {
            if (j < AGG_TC_MAX) { c->obj[j] = o; c->num[j] = num; j++; }
            else over = 1;
        }
        int16_t nx = *(int16_t *)(o + 0x1e);
        *(int16_t *)(o + 2) = nx;
        num = nx;
    }
    if (c) { c->n = over ? 0 : j; agg_tc_pft(c, i - AGG_PF_D_TAB); c->stamp = over ? 0 : stamp; }
    int32_t cnt = *(int32_t *)(e + 0x1c);
    *(int32_t *)(e + 4) = cnt;
    return cnt;
}

/* AGG_EVSKIP=1 (opcional, muda a semântica): em tipos com >= 128 objetos só entram na seleção os objetos com sprite
 * ativo (+0x110, os da tela). Critério do teste de 20 FPS de 03/12; pedido do doster00 para testar jogando. */
static unsigned agg_ev_skip;
static int32_t agg_ev_walk_skip(uint8_t *e, uint8_t *objl) {
    uint8_t *prev = e;
    int32_t kept = 0, i = 0;
    const struct agg_tc *c = agg_tc_find(e);
    for (int16_t num = *(int16_t *)(e + 0x12); num >= 0; i++) {
        uint8_t *o = *(uint8_t **)(objl + (int64_t)num * 16);
        if (!o) break;
        if (c && i + AGG_PF_D_WALK < c->n) __builtin_prefetch(c->obj[i + AGG_PF_D_WALK] + 0x100, 0, 3);
        int16_t nx = *(int16_t *)(o + 0x1e);
        if (*(void **)(o + 0x110)) { *(int16_t *)(prev + 2) = num; prev = o; kept++; }
        num = nx;
    }
    *(int16_t *)(prev + 2) = -1;
    *(int32_t *)(e + 4) = kept;
    return kept;
}

/* Ramo de grupo qualificador de 0x8161570 (0x8161614 em diante; [x1] = 0 e rh+0x180 = 0 já feitos na entrada).
 * Variante 0x81616e0 (rh+0x1c98 != 0) empilha cada tipo refeito na fila rh+0x1c98. */
static int64_t agg_gsel_fast(uint32_t oi, int32_t *pn) {
    if ((oi & 0xffff) == 0xffff) return 0;
    uint8_t *rh = AGG_EV_RH();
    *pn = 0;
    const int queue = *(uint8_t **)(rh + 0x1c98) != NULL;
    uint8_t *x11 = *(uint8_t **)(rh + 0xd0) + (oi & 0x7fff);
    uint8_t **p180 = (uint8_t **)(rh + 0x180);
    int32_t total = 0;
    if (*(int16_t *)(x11 + 0x1c) >= 0) {
        const uint32_t stamp = *(uint32_t *)(rh + 0x17c);
        for (;;) {
            uint8_t *e = *(uint8_t **)(rh + 0x60) + (int64_t)*(int16_t *)(x11 + 0x1c) * 128;
            int32_t c;
            if (*(uint32_t *)(e + 8) == stamp) {
                if (*(int16_t *)(e + 2) < 0) c = 0;
                else { c = *(int32_t *)(e + 4); if (!*p180) *p180 = x11; }
            } else {
                if (queue) { uint8_t **l = *(uint8_t ***)(rh + 0x1c98); *(uint8_t ***)(rh + 0x1c98) = l + 1; *l = e; }
                *(uint32_t *)(e + 8) = stamp;
                if (*(uint16_t *)(rh + 0x6dc)) { c = 0; *(int16_t *)(e + 2) = -1; *(int32_t *)(e + 4) = 0; }
                else {
                    if (agg_ev_skip && *(int32_t *)(e + 0x1c) >= 128) {
                        c = agg_ev_walk_skip(e, *(uint8_t **)(rh + 0x1c88));
                        if (*(int16_t *)(e + 2) >= 0 && !*p180) *p180 = x11;
                    } else {
                        if (*(int16_t *)(e + 0x12) >= 0 && !*p180) *p180 = x11;
                        c = agg_ev_walk(e, *(uint8_t **)(rh + 0x1c88), stamp);
                    }
                }
            }
            total += c;
            if (*(int16_t *)(x11 + 0x20) < 0) break;
            x11 += 4;
        }
    }
    uint8_t *g = *p180;
    if (!g) return 0;
    uint8_t *e = *(uint8_t **)(rh + 0x60) + (int64_t)*(int16_t *)(g + 0x1c) * 128;
    *(uint8_t **)(rh + 0x198) = e;
    uint8_t *o = *(uint8_t **)(*(uint8_t **)(rh + 0x1c88) + (int64_t)*(int16_t *)(e + 2) * 16);
    if (o) { *(uint8_t **)(rh + 0x188) = o; *pn = total; }
    return (int64_t)(uintptr_t)o;
}

/* Comparações de 0x81231c0 (valor tipo 0 = int, 2 = double; op 0..5 = == != <= < >= >; outro → falso).
 * Double segue os códigos de condição após fcmp: le/lt/ne verdadeiros com NaN. */
static int agg_ev_icmp(int32_t v, int32_t k, int32_t op) {
    switch (op) {
    case 0: return v == k;
    case 1: return v != k;
    case 2: return v <= k;
    case 3: return v < k;
    case 4: return v >= k;
    case 5: return v > k;
    }
    return 0;
}
static int agg_ev_vcmp(const uint8_t *v, int32_t k, int32_t op) {
    int32_t ty = *(const int32_t *)v;
    if (ty == 0) return agg_ev_icmp(*(const int32_t *)(v + 8), k, op);
    if (ty != 2) return 0;
    double d = *(const double *)(v + 8), kd = (double)k;
    switch (op) {
    case 0: return d == kd;
    case 1: return !(d == kd);
    case 2: return !(d > kd);
    case 3: return !(d >= kd);
    case 4: return d >= kd;
    case 5: return d > kd;
    }
    return 0;
}

/* Prefetch do laço do valor alterável: objeto em i+16, bloco de valores em i+8, entrada idx em i+4.
 * Só lê memória de objetos de uma lista conferida neste mesmo evento (carimbo igual). */
static inline void agg_alt_pf(const struct agg_tc *c, int32_t i, int32_t idx) {
    const int32_t n = c->n;
    if (i + 16 < n) { const uint8_t *o = c->obj[i + 16]; __builtin_prefetch(o, 1, 3); __builtin_prefetch(o + 0x98, 0, 3); }
    if (i + 8 < n) {
        const uint8_t *o = c->obj[i + 8];
        uint32_t off = (uint32_t)*(const int32_t *)(o + 0x98);
        if (off && off < 0x10000U) __builtin_prefetch(o + off, 0, 3);
    }
    if (i + 4 < n) {
        const uint8_t *o = c->obj[i + 4];
        uint32_t off = (uint32_t)*(const int32_t *)(o + 0x98);
        if (off && off < 0x10000U) {
            const uint8_t *blk = o + off;
            if (*(const int32_t *)(blk + 8) > idx) __builtin_prefetch(*(uint8_t *const *)blk + (int64_t)idx * 16, 0, 3);
        }
    }
}

/* 0x813b450 com constante inteira (kind 0xffff) e idx >= 0; o resto volta ao original (-1). */
static int64_t agg_alt_fast(uint8_t *p) {
    uint8_t *q = p + 0x10 + *(int16_t *)(p + 0x10);
    const int32_t idx = *(int16_t *)(p + 0x14);
    if (idx < 0 || *(uint32_t *)(q + 6) != 0xffffU) return -1;
    const int32_t op = *(int16_t *)(q + 4), K = *(int32_t *)(q + 0xc);
    const int def = agg_ev_icmp(0, K, op);
    int32_t n = 0;
    uint8_t *o = (uint8_t *)AGG_G_SEL(*(uint16_t *)(p + 8), &n);
    if (!o) return 0;
    uint8_t *rh = AGG_EV_RH();
    const uint32_t stamp = *(uint32_t *)(rh + 0x17c);
    const struct agg_tc *c = NULL;
    const uint8_t *ce = NULL;
    int32_t ci = 0;
    for (;;) {
        const uint8_t *oe = *(uint8_t *const *)(o + 0x28);
        if (oe != ce) {
            ce = oe; ci = 0;
            c = agg_tc_find(oe);
            if (c && c->stamp != stamp) c = NULL;
        }
        if (c) {
            int32_t lim = ci + 64 < c->n ? ci + 64 : c->n, k = ci;
            while (k < lim && c->obj[k] != o) k++;
            if (k < lim) { agg_alt_pf(c, k, idx); ci = k + 1; }
        }
        int pass;
        int32_t off = *(int32_t *)(o + 0x98);
        if (!off) pass = 0;
        else {
            uint8_t *blk = o + off;
            pass = *(int32_t *)(blk + 8) > idx ? agg_ev_vcmp(*(uint8_t **)blk + (int64_t)idx * 16, K, op) : def;
        }
        if (!pass) {
            n--;
            uint8_t *cur = *(uint8_t **)(rh + 0x188);
            *(int32_t *)(*(uint8_t **)(cur + 0x28) + 4) -= 1;
            uint8_t *prev = *(uint8_t **)(rh + 0x198);
            *(uint8_t **)(rh + 0x188) = prev;
            *(uint16_t *)(prev + 2) = *(uint16_t *)(cur + 2);
        }
        /* avanço = 0x813b578.. */
        uint8_t *cur = *(uint8_t **)(rh + 0x188);
        int16_t nx = *(int16_t *)(cur + 2);
        if (nx < 0) {
            if (cur == *(uint8_t **)(rh + 0x1cb8) && *(uint32_t *)(rh + 0x1cb0) == *(uint32_t *)(rh + 0x17c)) break;
            uint8_t *g = *(uint8_t **)(rh + 0x180);
            if (!g) break;
            uint8_t *e;
            for (;;) {
                int16_t t = *(int16_t *)(g + 0x20);
                if (t < 0) goto out;
                e = *(uint8_t **)(rh + 0x60) + (int64_t)t * 128;
                nx = *(int16_t *)(e + 2);
                g += 4;
                if (nx >= 0) break;
            }
            *(uint8_t **)(rh + 0x180) = g;
            *(uint8_t **)(rh + 0x198) = e;
        } else {
            *(uint8_t **)(rh + 0x198) = cur;
        }
        o = *(uint8_t **)(*(uint8_t **)(rh + 0x1c88) + (int64_t)nx * 16);
        if (!o) break;
        *(uint8_t **)(rh + 0x188) = o;
    }
out:
    return n != 0;
}

/* ---- verificação contra o original ---- */
#define AGG_SNAP_OBJ 16384
#define AGG_SNAP_T 64
struct agg_ev_where {
    int ne, no, nl;
    uint8_t *e[AGG_SNAP_T];
    uint16_t *o2[AGG_SNAP_OBJ];
    uint64_t *lst; /* fila rh+0x1c98 no estado anterior (pode ser nula) */
};
struct agg_ev_vals {
    uint8_t eb[AGG_SNAP_T][16];
    uint16_t ov[AGG_SNAP_OBJ];
    uint64_t r180, r188, r198, r1c98, lst[AGG_SNAP_T];
};
static struct agg_ev_where agg_ev_w;
static struct agg_ev_vals agg_ev_pre, agg_ev_po, agg_ev_pf;
static int agg_ev_gather(uint32_t oi) {
    struct agg_ev_where *w = &agg_ev_w;
    uint8_t *rh = AGG_EV_RH(), *oil = *(uint8_t **)(rh + 0x60), *objl = *(uint8_t **)(rh + 0x1c88);
    w->ne = w->no = 0;
    int16_t types[AGG_SNAP_T];
    int nt = 0;
    if ((oi & 0xffff) == 0xffff) return 1;
    if (!(oi & 0x8000)) types[nt++] = (int16_t)oi;
    else {
        uint8_t *g = *(uint8_t **)(rh + 0xd0) + (oi & 0x7fff);
        for (int k = 0; k < AGG_SNAP_T; k++) { int16_t t = *(int16_t *)(g + 0x1c + 4 * k); if (t < 0) break; types[nt++] = t; }
        if (nt == AGG_SNAP_T) return 0;
    }
    for (int k = 0; k < nt; k++) {
        uint8_t *e = oil + (int64_t)types[k] * 128;
        w->e[w->ne++] = e;
        for (int16_t num = *(int16_t *)(e + 0x12); num >= 0;) {
            uint8_t *o = *(uint8_t **)(objl + (int64_t)num * 16);
            if (!o) break;
            if (w->no >= AGG_SNAP_OBJ) return 0;
            w->o2[w->no++] = (uint16_t *)(o + 2);
            num = *(int16_t *)(o + 0x1e);
        }
    }
    w->lst = *(uint64_t **)(rh + 0x1c98);
    w->nl = w->lst ? w->ne : 0;
    return 1;
}
static void agg_ev_read(struct agg_ev_vals *v) {
    const struct agg_ev_where *w = &agg_ev_w;
    uint8_t *rh = AGG_EV_RH();
    for (int i = 0; i < w->ne; i++) memcpy(v->eb[i], w->e[i], 16);
    for (int i = 0; i < w->no; i++) v->ov[i] = *w->o2[i];
    v->r180 = *(uint64_t *)(rh + 0x180); v->r188 = *(uint64_t *)(rh + 0x188);
    v->r198 = *(uint64_t *)(rh + 0x198); v->r1c98 = *(uint64_t *)(rh + 0x1c98);
    for (int i = 0; i < w->nl; i++) v->lst[i] = w->lst[i];
}
static void agg_ev_write(const struct agg_ev_vals *v) {
    const struct agg_ev_where *w = &agg_ev_w;
    uint8_t *rh = AGG_EV_RH();
    for (int i = 0; i < w->ne; i++) memcpy(w->e[i], v->eb[i], 16);
    for (int i = 0; i < w->no; i++) *w->o2[i] = v->ov[i];
    *(uint64_t *)(rh + 0x180) = v->r180; *(uint64_t *)(rh + 0x188) = v->r188;
    *(uint64_t *)(rh + 0x198) = v->r198; *(uint64_t *)(rh + 0x1c98) = v->r1c98;
    for (int i = 0; i < w->nl; i++) w->lst[i] = v->lst[i];
}
static int agg_ev_diff(const struct agg_ev_vals *a, const struct agg_ev_vals *b, char *why, size_t nwhy) {
    const struct agg_ev_where *w = &agg_ev_w;
    for (int i = 0; i < w->ne; i++)
        if (memcmp(a->eb[i], b->eb[i], 16)) { snprintf(why, nwhy, "e[%d] oi=%d", i, *(int16_t *)w->e[i]); return 1; }
    for (int i = 0; i < w->no; i++)
        if (a->ov[i] != b->ov[i]) { snprintf(why, nwhy, "o2[%d] %d!=%d", i, (int16_t)a->ov[i], (int16_t)b->ov[i]); return 1; }
    if (a->r180 != b->r180) { snprintf(why, nwhy, "rh180"); return 1; }
    if (a->r188 != b->r188) { snprintf(why, nwhy, "rh188"); return 1; }
    if (a->r198 != b->r198) { snprintf(why, nwhy, "rh198"); return 1; }
    if (a->r1c98 != b->r1c98) { snprintf(why, nwhy, "rh1c98"); return 1; }
    for (int i = 0; i < w->nl; i++) if (a->lst[i] != b->lst[i]) { snprintf(why, nwhy, "lst[%d]", i); return 1; }
    return 0;
}
static void agg_ev_mismatch(const char *what, uint32_t oi, int64_t ro, int64_t rf, int32_t no, int32_t nf, const char *why) {
    agg_ev_st[EV_MISMATCH]++;
    if (agg_ev_st[EV_MISMATCH] <= 20)
        printf("AGG_EVFAST_MISMATCH %s oi=0x%x ret=%llx/%llx n=%d/%d objs=%d %s\n", what, oi, (unsigned long long)ro,
               (unsigned long long)rf, no, nf, agg_ev_w.no, why);
}

/* Chamados pelos trampolins (via agg_ev_stub). Retorno -1 = seguir no código original. */
__attribute__((used)) int64_t agg_gsel_hook(uint64_t oi64, int32_t *pn) {
    const uint32_t oi = (uint32_t)oi64 & 0xffff;
    if (agg_ev_force_orig) { agg_ev_st[EV_SEL_ORIG]++; return -1; }
    agg_ev_tick();
    agg_ev_st[EV_SEL]++;
    if (agg_ev_mode < 2 || agg_ev_depth || !agg_ev_gather(oi)) return agg_gsel_fast(oi, pn);
    agg_ev_st[EV_VERIFY]++;
    agg_ev_depth++;
    agg_ev_read(&agg_ev_pre);
    int32_t no = 0, nf = 0;
    agg_ev_force_orig = 1;
    int64_t ro = (int64_t)(uintptr_t)AGG_G_SEL(oi, &no);
    agg_ev_force_orig = 0;
    agg_ev_read(&agg_ev_po);
    agg_ev_write(&agg_ev_pre);
    int64_t rf = agg_gsel_fast(oi, &nf);
    agg_ev_read(&agg_ev_pf);
    char why[64] = "";
    if (ro != rf || no != nf || agg_ev_diff(&agg_ev_po, &agg_ev_pf, why, sizeof why)) {
        agg_ev_mismatch("sel", oi, ro, rf, no, nf, why);
        agg_ev_write(&agg_ev_po);
        nf = no; rf = ro;
    }
    agg_ev_depth--;
    *pn = nf;
    return rf;
}
__attribute__((used)) int64_t agg_alt_hook(uint8_t *p) {
    if (agg_ev_force_orig) return -1;
    agg_ev_tick();
    const uint32_t oi = *(uint16_t *)(p + 8);
    if (agg_ev_mode < 2 || agg_ev_depth) {
        int64_t r = agg_alt_fast(p);
        agg_ev_st[r < 0 ? EV_ALT_FB : EV_ALT]++;
        return r;
    }
    { /* forma não atendida: original direto, sem verificar */
        uint8_t *q = p + 0x10 + *(int16_t *)(p + 0x10);
        if (*(int16_t *)(p + 0x14) < 0 || *(uint32_t *)(q + 6) != 0xffffU) { agg_ev_st[EV_ALT_FB]++; return -1; }
    }
    if (!agg_ev_gather(oi)) { agg_ev_st[EV_ALT]++; return agg_alt_fast(p); }
    agg_ev_st[EV_ALT]++;
    agg_ev_st[EV_VERIFY]++;
    agg_ev_depth++;
    agg_ev_read(&agg_ev_pre);
    agg_ev_force_orig = 1;
    int64_t ro = (int64_t)(AGG_G_ALT(p) & 0xffffffffU);
    agg_ev_force_orig = 0;
    agg_ev_read(&agg_ev_po);
    agg_ev_write(&agg_ev_pre);
    int64_t rf = agg_alt_fast(p);
    agg_ev_read(&agg_ev_pf);
    char why[64] = "";
    if (ro != rf || agg_ev_diff(&agg_ev_po, &agg_ev_pf, why, sizeof why)) {
        agg_ev_mismatch("alt", oi, ro, rf, 0, 0, why);
        agg_ev_write(&agg_ev_po);
        rf = ro;
    }
    agg_ev_depth--;
    return rf;
}

/* Ponte guest → host: preserva x0–x15, x18, x30; resultado em x16. */
#define AGG_EV_STUB(name, fn)                                                                                              \
    __asm__(".text\n.p2align 4\n.globl " #name "\n" #name ":\n"                                                             \
            " sub sp, sp, #160\n stp x0, x1, [sp]\n stp x2, x3, [sp, #16]\n stp x4, x5, [sp, #32]\n"                       \
            " stp x6, x7, [sp, #48]\n stp x8, x9, [sp, #64]\n stp x10, x11, [sp, #80]\n stp x12, x13, [sp, #96]\n"          \
            " stp x14, x15, [sp, #112]\n stp x18, x30, [sp, #128]\n bl " #fn "\n mov x16, x0\n"                             \
            " ldp x0, x1, [sp]\n ldp x2, x3, [sp, #16]\n ldp x4, x5, [sp, #32]\n ldp x6, x7, [sp, #48]\n"                   \
            " ldp x8, x9, [sp, #64]\n ldp x10, x11, [sp, #80]\n ldp x12, x13, [sp, #96]\n ldp x14, x15, [sp, #112]\n"       \
            " ldp x18, x30, [sp, #128]\n add sp, sp, #160\n ret\n");
AGG_EV_STUB(agg_gsel_stub, agg_gsel_hook)
AGG_EV_STUB(agg_alt_stub, agg_alt_hook)
extern void agg_gsel_stub(void), agg_alt_stub(void);

static unsigned agg_ev_env_mode(void) {
    const char *e = getenv("AGG_EVFAST");
    return e ? (unsigned)strtoul(e, NULL, 0) : 0;
}
static uint32_t *agg_ev_page(void) {
    for (uint64_t a = 0x1000000ULL; a < 0x10000000ULL; a += 0x10000ULL) {
        if (a >= 0x8000000ULL && a < 0x8800000ULL) continue; /* imagem do main */
        void *p = mmap((void *)(uintptr_t)a, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        if (p == (void *)(uintptr_t)a) return (uint32_t *)p;
        if (p != MAP_FAILED) munmap(p, 4096);
    }
    return NULL;
}
static void agg_ev_patch(uint64_t site, uint32_t insn) {
    void *sp = (void *)(uintptr_t)(site & ~4095ULL);
    if (mprotect(sp, 4096, PROT_READ | PROT_WRITE)) stop("AGG_EVFAST_MPROTECT_RW", site, errno, 21);
    *(uint32_t *)(uintptr_t)site = insn;
    __builtin___clear_cache((char *)(uintptr_t)site, (char *)(uintptr_t)(site + 4));
    if (mprotect(sp, 4096, PROT_READ | PROT_EXEC)) stop("AGG_EVFAST_MPROTECT_RX", site, errno, 21);
}
/* Trampolim de gancho com retorno: chama stub; x16 == -1 → instrução original + volta; senão x0 = x16; ret. */
static void agg_ev_hook_tramp(uint32_t *t, uint64_t site, uint32_t orig, void *stub) {
    uint64_t tb = (uint64_t)(uintptr_t)t;
    t[0] = 0xa9bf7bfdU; /* stp x29, x30, [sp, #-16]! */
    t[1] = 0x58000131U; /* ldr x17, t+40 */
    t[2] = 0xd63f0220U; /* blr x17 */
    t[3] = 0xa8c17bfdU; /* ldp x29, x30, [sp], #16 */
    t[4] = 0xb100061fU; /* cmn x16, #1 */
    t[5] = 0x54000060U; /* b.eq t+32 */
    t[6] = 0xaa1003e0U; /* mov x0, x16 */
    t[7] = 0xd65f03c0U; /* ret */
    t[8] = orig;
    t[9] = agg_pf_branch(tb + 36, site + 4);
    uint64_t a = (uint64_t)(uintptr_t)stub;
    memcpy(&t[10], &a, 8);
}
static void agg_evfast_install(void) {
    agg_ev_mode = agg_ev_env_mode();
    const char *st = getenv("AGG_EVFAST_STATS");
    agg_ev_stats = agg_ev_mode >= 2 || (st && strtoul(st, NULL, 0));
    if (!agg_ev_mode) return;
    { const char *k = getenv("AGG_EVSKIP"); agg_ev_skip = agg_ev_mode == 1 && k && strtoul(k, NULL, 0); }
    uint32_t *page = agg_ev_page();
    if (!page) { printf("AGG_EVFAST skip: sem página perto do texto\n"); agg_ev_mode = 0; return; }
    uint32_t *sel = (uint32_t *)(uintptr_t)AGG_EV_SEL_SITE, *alt = (uint32_t *)(uintptr_t)AGG_EV_ALT_SITE,
             *col = (uint32_t *)(uintptr_t)AGG_EV_COL_SITE;
    if (sel[0] != 0x2a2003e9U) stop("AGG_EVFAST_OPCODE_MISMATCH", AGG_EV_SEL_SITE, sel[0], 24);
    if (alt[0] != 0xfc1b0fe8U) stop("AGG_EVFAST_OPCODE_MISMATCH", AGG_EV_ALT_SITE, alt[0], 24);
    if (col[0] != 0xf8686937U) stop("AGG_EVFAST_OPCODE_MISMATCH", AGG_EV_COL_SITE, col[0], 24);
    agg_ev_hook_tramp(page, AGG_EV_SEL_SITE, 0x2a2003e9U, (void *)agg_gsel_stub);
    agg_ev_hook_tramp(page + 16, AGG_EV_ALT_SITE, 0xfc1b0fe8U, (void *)agg_alt_stub);
    /* laço de colisão: x8 = num << 4, x9 morto depois do ldr original */
    uint32_t *t = page + 32;
    uint64_t tb = (uint64_t)(uintptr_t)t;
    t[0] = 0xf8686937U; /* ldr x23, [x9, x8] (original) */
    t[1] = 0x58000129U; /* ldr x9, t+40 (agg_pft) */
    t[2] = 0xd3444908U; /* ubfx x8, x8, #4, #15 */
    t[3] = 0x8b080d29U; /* add x9, x9, x8, lsl #3 */
    t[4] = 0xf9400129U; /* ldr x9, [x9] */
    t[5] = 0xf9800120U; /* prfm pldl1keep, [x9] */
    t[6] = 0xf9804120U; /* prfm pldl1keep, [x9, #0x80] */
    t[7] = 0xf9808120U; /* prfm pldl1keep, [x9, #0x100] */
    t[8] = agg_pf_branch(tb + 32, AGG_EV_COL_SITE + 4);
    t[9] = 0xd503201fU; /* nop */
    uint64_t a = (uint64_t)(uintptr_t)agg_pft;
    memcpy(&t[10], &a, 8);
    __builtin___clear_cache((char *)page, (char *)(page + 48));
    if (mprotect(page, 4096, PROT_READ | PROT_EXEC)) stop("AGG_EVFAST_MPROTECT_RX", (uint64_t)(uintptr_t)page, errno, 21);
    agg_ev_patch(AGG_EV_SEL_SITE, agg_pf_branch(AGG_EV_SEL_SITE, (uint64_t)(uintptr_t)page));
    agg_ev_patch(AGG_EV_ALT_SITE, agg_pf_branch(AGG_EV_ALT_SITE, (uint64_t)(uintptr_t)(page + 16)));
    agg_ev_patch(AGG_EV_COL_SITE, agg_pf_branch(AGG_EV_COL_SITE, tb));
    printf("AGG_EVFAST mode=%u page=%p stats=%u\n", agg_ev_mode, (void *)page, agg_ev_stats);
}

#endif

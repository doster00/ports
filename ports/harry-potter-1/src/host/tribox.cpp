// Busca de triangulos da malha de colisao que tocam uma caixa: 0x176C40 (arvore, recursiva) e 0x173FC0 (teste triangulo contra caixa, 13 eixos).
// So o caminho sem efeito e nativo; cada triangulo aceito passa pelas funcoes originais (0x1754F0, 0x160B90, 0x1750B0) com a pilha no mesmo lugar.
// Resultado identico em bits: mesmas contas em float na mesma ordem; a ordem dos eixos muda, mas basta um recusar. Sem FMA (ver o pragma).
// HP_COLIS=0 usa o codigo original; 1 = nativo; HP_COLIS=2 faz os dois, compara e fica com o original.
// Tirar CRONO(176C40) e CRONO(173FC0), se houver, de hooks.cpp: aqui sao definidos os mesmos ganchos.
#include <time.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "kernel/kernel.h"
#ifdef __aarch64__
#include <arm_neon.h>
#endif
using namespace kernel;
#pragma STDC FP_CONTRACT OFF
extern "C" void __imp__sub_00173FC0(X86Context& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_00176C40(X86Context& __restrict ctx, uint8_t* base);
X86_EXTERN_FUNC(sub_001754F0); X86_EXTERN_FUNC(sub_00160B90); X86_EXTERN_FUNC(sub_001750B0);
typedef float V4 __attribute__((vector_size(16)));
typedef int32_t I4 __attribute__((vector_size(16)));
static const int g_mode = getenv("HP_COLIS") ? atoi(getenv("HP_COLIS")) : 1;
#define M8(a) (base[uint32_t(a)])
#define M16(a) (*reinterpret_cast<x86_u16u*>(base + uint32_t(a)))
#define M32(a) (*reinterpret_cast<x86_u32u*>(base + uint32_t(a)))
#define SHUF(v, a, b, c, d) __builtin_shufflevector(v, v, a, b, c, d)

static inline bool Any(I4 m) {
#ifdef __aarch64__
    return vmaxvq_u32(reinterpret_cast<uint32x4_t>(m)) != 0;
#else
    return __builtin_reduce_or(m) != 0;
#endif
}
static inline V4 Splat(float f) { return V4{f, f, f, f}; }
static inline V4 Abs(V4 v) { return reinterpret_cast<V4>(reinterpret_cast<I4>(v) & 0x7FFFFFFF); }
static inline V4 Load(const uint8_t* p) { V4 v; memcpy(&v, p, 16); return v; }
static inline V4 Load3(const uint8_t* p) {  // le so 12 bytes: o vertice pode ser o ultimo da pagina
    double d; float z; memcpy(&d, p, 8); memcpy(&z, p + 8, 4); typedef double D2 __attribute__((vector_size(16)));
    V4 v = reinterpret_cast<V4>(D2{d, 0}); v[2] = z; return v;
}
struct Box { V4 m[3], t; float h[3]; V4 hx, hy, hz; };  // matriz da caixa (linhas), posicao, meias medidas
static inline void LoadBox(Box& b, const uint8_t* mat, const uint8_t* ext) {
    for (int i = 0; i < 3; i++) b.m[i] = Load(mat + i * 16);
    b.t = Load(mat + 48); memcpy(b.h, ext, 12); b.hx = Splat(b.h[0]); b.hy = Splat(b.h[1]); b.hz = Splat(b.h[2]);
}
// recusa se os dois extremos passam de r ou os dois ficam abaixo de -r
static inline I4 Out(V4 p, V4 q, V4 r) { V4 n = -r; return ((p > r) & (q > r)) | ((n > p) & (n > q)); }

// 0 = nao toca, 1 = passou nos eixos e no plano, -1 = numeros fora do comum (usar o original). plane: chegou ao teste do plano.
static inline int TriBox(X86Context& ctx, const Box& b, const uint8_t* a0, const uint8_t* a1, const uint8_t* a2, bool& plane) {
    V4 p0 = Load3(a0) - b.t, p1 = Load3(a1) - b.t, p2 = Load3(a2) - b.t;
    // transposta: dx = {v0, v1, v2, v2}
    V4 l = __builtin_shufflevector(p0, p1, 0, 4, 1, 5), h = __builtin_shufflevector(p0, p1, 2, 6, 3, 7);
    V4 dx = __builtin_shufflevector(l, p2, 0, 1, 4, 4), dy = __builtin_shufflevector(l, p2, 2, 3, 5, 5), dz = __builtin_shufflevector(h, p2, 0, 1, 6, 6);
    // a ordem das somas difere por eixo, como no original
    V4 x = (dx * b.m[0][0] + dy * b.m[0][1]) + dz * b.m[0][2];
    V4 y = (dy * b.m[1][1] + dz * b.m[1][2]) + dx * b.m[1][0];
    V4 z = (dy * b.m[2][1] + dz * b.m[2][2]) + dx * b.m[2][0];
#ifdef __aarch64__
    #define SIDE(v, r) (vminvq_u32(reinterpret_cast<uint32x4_t>(v > r)) | vminvq_u32(reinterpret_cast<uint32x4_t>(-r > v)))
    if (SIDE(x, b.hx) | SIDE(y, b.hy) | SIDE(z, b.hz)) return 0;
#else
    #define SIDE(v, r) (__builtin_reduce_and(I4(v > r)) | __builtin_reduce_and(I4(-r > v)))
    if (SIDE(x, b.hx) | SIDE(y, b.hy) | SIDE(z, b.hz)) return 0;
#endif
    // arestas {v1-v0, v2-v1, v0-v2, v0-v2}; os tres produtos vetoriais por eixo da caixa de uma vez
    V4 ex = SHUF(x, 1, 2, 0, 0) - SHUF(x, 0, 1, 2, 2), ey = SHUF(y, 1, 2, 0, 0) - SHUF(y, 0, 1, 2, 2), ez = SHUF(z, 1, 2, 0, 0) - SHUF(z, 0, 1, 2, 2);
    V4 ax = Abs(ex), ay = Abs(ey), az = Abs(ez);
    V4 x0 = SHUF(x, 0, 0, 0, 0), y0 = SHUF(y, 0, 0, 0, 0), z0 = SHUF(z, 0, 0, 0, 0), xb = SHUF(x, 2, 2, 1, 1), yb = SHUF(y, 2, 2, 1, 1), zb = SHUF(z, 2, 2, 1, 1);
    I4 o = Out(ez * y0 - ey * z0, ez * yb - ey * zb, b.hy * az + b.hz * ay);
    o |= Out(ex * z0 - ez * x0, ex * zb - ez * xb, b.hx * az + b.hz * ax);
    V4 xc = SHUF(x, 1, 0, 1, 1), yc = SHUF(y, 1, 0, 1, 1), xd = SHUF(x, 2, 1, 2, 2), yd = SHUF(y, 2, 1, 2, 2);
    o |= Out(ey * xc - ex * yc, ey * xd - ex * yd, b.hx * ay + b.hy * ax);
    if (Any(o)) return 0;
    // uma recusa acima nunca envolve NaN; ja uma aceitacao poderia, entao fora da faixa comum decide o original
    V4 lim = Splat(1e15f);
    if (Any(~((Abs(x) < lim) & (Abs(y) < lim) & (Abs(z) < lim))) || !(std::fabs(b.h[0]) < 1e15f && std::fabs(b.h[1]) < 1e15f && std::fabs(b.h[2]) < 1e15f)) return -1;
    plane = true;
    float n[3] = {ez[1] * ey[0] - ey[1] * ez[0], ex[1] * ez[0] - ez[1] * ex[0], ey[1] * ex[0] - ex[1] * ey[0]};
    // x87: double, ou arredondado para float a cada conta se o jogo pediu (fcw)
    #define P(v) x87_prec(ctx, v)
    #define DOT(a, c) P(P(P(double(a[2]) * double(c[2])) + P(double(a[1]) * double(c[1]))) + P(double(a[0]) * double(c[0])))
    float v0[3] = {x[0], y[0], z[0]}, lo[3], hi[3]; float d = float(-DOT(v0, n));
    for (int i = 0; i < 3; i++) { float k = b.h[i], m = 0.0f - k; if (n[i] > 0.0f) { lo[i] = m; hi[i] = k; } else { lo[i] = k; hi[i] = m; } }
    if (P(DOT(n, lo) + double(d)) > 0.0) return 0;
    return P(DOT(n, hi) + double(d)) >= 0.0;
}

// O original deixa na pilha 3 palavras que o quadro de baixo copia, sem uso, para +30..+38 da lista de triangulos; repetidas para a lista sair igual.
static inline void Residue(uint8_t* base, uint32_t t, uint32_t esi, bool plane) { M32(t) = esi; if (plane) { M32(t - 4) = t + 0x4C; M32(t - 8) = t + 0x58; } }

// conferencia: anota cada item; se a lista for crescer (aloca memoria, nao da para desfazer), dali em diante o 0x1750B0 e so imitado
static bool g_check = false, g_grow = false; static std::vector<uint8_t> g_out;
static void Imitate(uint8_t* base) { if (!M8(0x36EA18) || ++M32(0x36EA14) == M32(0x36D9D0)) M8(0x36E9FC) = 1; }
struct Query { uint32_t half, mat, ext, a10, mesh, xform; };

// indices de uma folha: 4 u16 por triangulo (3 vertices e marcas), direto na malha ou compactados (0x173620)
static uint32_t Indices(uint8_t* base, uint32_t node, uint32_t out) {
    uint32_t src = M32(node + 0x1C); if (!(M32(node + 0xC) & 0x8000)) return src;
    uint16_t pal[66]; memset(pal, 0, sizeof pal); uint32_t c = src, head = M8(c++), n = head & 0x3F; uint16_t mark = M16(node + 0xE);
    if (head & 0x80) {
        uint32_t v = M8(c) << 8 | M8(c + 1); c += 2; pal[0] = uint16_t(v);
        for (uint32_t i = 1; i < n; i++) { v += M8(c++) + 1; pal[i] = uint16_t(v); }
    } else for (uint32_t i = 0; i < n; i++, c += 2) pal[i] = uint16_t(M8(c) << 8 | M8(c + 1));
    uint32_t o = out; bool low = false;
    auto next = [&] { uint32_t b = M8(c); if (low) { c++; low = false; return b & 15; } low = true; return b >> 4; };
    for (uint32_t k = M32(node + 0xC) & 0x7FFF; k; k--, o += 8) { M16(o) = pal[next()]; M16(o + 2) = pal[next()]; M16(o + 4) = pal[next()]; M16(o + 6) = mark; }
    return out;
}

static bool Accept(X86Context& ctx, uint8_t* base, const Query& q, uint32_t f, uint32_t esi, const uint32_t* v);

// e = esp na entrada da funcao original (aponta para o retorno)
static bool Walk(X86Context& ctx, uint8_t* base, const Query& q, uint32_t node, uint32_t e) {
    if (M8(0x36E9FC)) return true;  // lista cheia
    V4 c = Load(base + node), h = Load(base + node + 0x10), a = Load3(base + q.half), d = Load(base + q.mat + 0x30) - c;
    I4 far = ((d - a) > h) | ((-h) > (a + d)); far &= I4{-1, -1, -1, 0};
    if (Any(far)) return false;
    uint32_t f = e - 0xAC, count = M32(node + 0xC) & 0x7FFF; bool hit = false;
    if (!count) {
        uint32_t kids = M32(node + 0x1C);
        if (Walk(ctx, base, q, kids, f - 0x20)) hit = true;
        if (Walk(ctx, base, q, M32(node + 0x1C) + 0x20, f - 0x20)) hit = true;
        return hit;
    }
    uint32_t verts = M32(q.mesh + 0xC), idx = Indices(base, node, f + 0x68); Box b; LoadBox(b, base + q.mat, base + q.ext);
    for (uint32_t i = 0; i < count; i++, idx += 8) {
        uint32_t v[3] = {verts + M16(idx) * 12u, verts + M16(idx + 2) * 12u, verts + M16(idx + 4) * 12u}; bool plane = false;
        int r = TriBox(ctx, b, base + v[0], base + v[1], base + v[2], plane);
        if (!r && i + 1 < count && !plane) continue;
        Residue(base, f - 0x6C, idx + 4, plane);
        if (!r) continue;
        if (r < 0) {
            for (int k = 0; k < 3; k++) memcpy(base + f + 0x28 + k * 16, base + v[k], 12);
            X86Context s = ctx; ctx.ecx = f + 0x28; ctx.eax = q.mat; ctx.esp = f - 4; M32(f - 4) = q.ext; X86_PUSH32(0x176DF0u); __imp__sub_00173FC0(ctx, base);
            r = uint8_t(ctx.eax); ctx.ebx = s.ebx; ctx.esi = s.esi; ctx.edi = s.edi; ctx.ebp = s.ebp; if (!r) continue;
        }
        hit = Accept(ctx, base, q, f, idx + 4, v);
        if (i + 1 < count) { if (M8(0x36E9FC)) return true; LoadBox(b, base + q.mat, base + q.ext); }  // 0x1754F0 empurra a caixa
    }
    return hit;
}

static __attribute__((noinline)) bool Accept(X86Context& ctx, uint8_t* base, const Query& q, uint32_t f, uint32_t esi, const uint32_t* v) {
    uint32_t s[4] = {ctx.ebx, ctx.esi, ctx.edi, ctx.ebp}; bool ok = true;
    for (int k = 0; k < 3; k++) memcpy(base + f + 0x28 + k * 16, base + v[k], 12);
    M32(f + 0x64) = M16(esi + 2);
    ctx.ebx = q.mat; ctx.esi = esi; ctx.edi = M32(q.mesh + 0xC); ctx.ebp = q.ext; ctx.esp = f;
    if (M8(0x36D9D4)) {
        X86_PUSH32(f + 0x28); X86_PUSH32(q.a10); X86_PUSH32(q.mat); X86_PUSH32(0x176E18u); sub_001754F0(ctx, base); ok = uint8_t(ctx.eax) != 0; ctx.esp = f;
    }
    if (ok) {
        for (int k = 0; k < 3; k++) { X86_PUSH32(q.xform); X86_PUSH32(f + 0x28 + k * 16); X86_PUSH32(0x176E35u + (k ? k == 1 ? 0x12 : 0x24 : 0)); sub_00160B90(ctx, base); }
        if (g_check) { g_out.insert(g_out.end(), base + f + 0x28, base + f + 0x68); if (M8(0x36EA18) && M32(0x36EA14) == M32(0x36EA0C) * 50) g_grow = true; }
        if (g_check && g_grow) Imitate(base);
        else { X86_PUSH32(f + 0x28); X86_PUSH32(0x176E63u); sub_001750B0(ctx, base); }
    }
    ctx.ebx = s[0]; ctx.esi = s[1]; ctx.edi = s[2]; ctx.ebp = s[3];
    return ok;  // como no original, vale o ultimo triangulo que passou no teste
}

static bool Run(X86Context& ctx, uint8_t* base) {
    uint32_t e = ctx.esp; Query q{M32(e + 4), M32(e + 8), M32(e + 0xC), M32(e + 0x10), M32(e + 0x14), M32(e + 0x1C)};
    bool r = Walk(ctx, base, q, M32(e + 0x18), e);
    ctx.eax = (ctx.eax & 0xFFFFFF00u) | r; ctx.esp = e + 4; return r;
}

// --- conferencia (HP_COLIS=2)
static double Now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e6 + t.tv_nsec / 1e3; }
static uint64_t g_tris, g_tribad, g_hits, g_planes, g_odd, g_q, g_qbad, g_qgrow, g_items, g_waste, g_timed; static double g_tn, g_to; static bool g_inside, g_pure;
static void Compare(X86Context& ctx, uint8_t* base) {
    static const struct { uint32_t a, n; } G[] = {{0x36D9C0, 0x40}, {0x36E9E0, 0x40}};
    uint32_t e = ctx.esp, mat = M32(e + 8), cnt0 = M32(0x36EA14), list = M32(0x36EA10), stk = e - 0x8000; const X86Context c0 = ctx;
    static std::vector<uint8_t> st, l0; static uint8_t g0[2][64], g1[2][64], m0[64], m1[64], up[0x200];
    uint32_t cap = M8(0x36EA18) ? M32(0x36EA0C) * 50 * 64 : 0;
    auto save = [&](uint8_t (*g)[64], uint8_t* m) { for (int i = 0; i < 2; i++) memcpy(g[i], base + G[i].a, G[i].n); memcpy(m, base + mat, 64); };
    st.assign(base + stk, base + e + 0x200); save(g0, m0); l0.assign(base + list, base + list + cap);
    g_check = true; g_grow = false; g_out.clear(); double t0 = Now(); Run(ctx, base); double t1 = Now(); g_check = false; const X86Context c1 = ctx;
    save(g1, m1); memcpy(up, base + e, 0x200);
    ctx = c0; memcpy(base + stk, st.data(), st.size()); for (int i = 0; i < 2; i++) memcpy(base + G[i].a, g0[i], G[i].n); memcpy(base + mat, m0, 64); if (cap) memcpy(base + list, l0.data(), cap);
    g_pure = ++g_q & 1; g_inside = true; double t2 = Now(); __imp__sub_00176C40(ctx, base); double t3 = Now(); g_inside = false;
    if (g_pure && !g_grow) { g_timed++; g_tn += t1 - t0; g_to += t3 - t2; }  // sem alocacao, senao a comparacao de tempo e injusta
    if (g_grow) { g_qgrow++; memcpy(g1[1] + 0x2C, base + 0x36EA0C, 8); }  // contagem de blocos e endereco: so o original alocou
    uint32_t why = 0, items = M8(0x36EA18) ? M32(0x36EA14) - cnt0 : 0;
    if (uint8_t(ctx.eax) != uint8_t(c1.eax)) why |= 1;
    if (ctx.esp != c1.esp || ctx.ebx != c1.ebx || ctx.esi != c1.esi || ctx.edi != c1.edi || ctx.ebp != c1.ebp || ctx.top != c1.top || ctx.fcw != c1.fcw || ctx.df != c1.df) why |= 2;
    for (int i = 0; i < 2; i++) if (memcmp(g1[i], base + G[i].a, G[i].n)) why |= 4;
    if (memcmp(m1, base + mat, 64)) why |= 8;
    if (memcmp(up, base + e, 0x200)) why |= 16;
    if (M8(0x36EA18) && g_out.size() != items * 64ull) why |= 32;
    else if (M8(0x36EA18)) for (uint32_t i = 0; i < items * 16; i++) {
        uint32_t x; memcpy(&x, &g_out[i * 4], 4); if (x == M32(M32(0x36EA10) + cnt0 * 64 + i * 4)) continue;
        // +30..+38 e sobra de pilha; com alocacao no meio so o original suja a pilha com o alocador
        if (g_grow && i % 16 >= 12 && i % 16 <= 14) g_waste++; else why |= 64;
    }
    g_items += items;
    if (why && g_qbad++ < 10) fprintf(stderr, "[tri] DIVERGE busca %llu motivo %X al %u/%u\n", (unsigned long long)g_q, why, uint8_t(c1.eax), uint8_t(ctx.eax));
    if (g_q % 5000 == 0) fprintf(stderr, "[tri] buscas %llu (com lista crescendo %llu) divergentes %llu, itens na lista %llu (palavras de sobra diferentes com alocacao: %llu) | triangulos %llu divergentes %llu, no plano %llu, aceitos %llu, fora da faixa %llu | us por busca sem alocacao: original %.3f nativo %.3f\n",
        (unsigned long long)g_q, (unsigned long long)g_qgrow, (unsigned long long)g_qbad, (unsigned long long)g_items, (unsigned long long)g_waste, (unsigned long long)g_tris, (unsigned long long)g_tribad, (unsigned long long)g_planes, (unsigned long long)g_hits, (unsigned long long)g_odd,
        g_to / (g_timed + 1e-9), g_tn / (g_timed + 1e-9));
}

X86_FUNC(sub_00176C40) {
    if (g_mode == 1) { Run(ctx, base); return; }
    if (g_mode != 2 || g_inside) { __imp__sub_00176C40(ctx, base); return; }
    Compare(ctx, base);
}
X86_FUNC(sub_00173FC0) {
    if (!g_mode || (g_mode == 2 && g_inside && g_pure)) { __imp__sub_00173FC0(ctx, base); return; }
    uint32_t e = ctx.esp, ext = M32(e + 4), esi = ctx.esi, v = ctx.ecx, mat = ctx.eax; Box b; LoadBox(b, base + mat, base + ext); bool plane = false;
    int r = TriBox(ctx, b, base + v, base + v + 16, base + v + 32, plane);
    if (g_mode == 1) {
        if (r < 0) { __imp__sub_00173FC0(ctx, base); return; }
        Residue(base, e - 0x64, esi, plane); ctx.eax = (ctx.eax & 0xFFFFFF00u) | uint32_t(r); ctx.esp = e + 4; return;
    }
    uint32_t top = ctx.top; __imp__sub_00173FC0(ctx, base); g_tris++; g_planes += plane; g_hits += uint8_t(ctx.eax);
    if (r < 0) { g_odd++; return; }
    bool bad = uint8_t(ctx.eax) != r || ctx.esp != e + 4 || ctx.esi != esi || ctx.top != top || M32(e - 0x64) != esi || (plane && (M32(e - 0x68) != e - 0x64 + 0x4C || M32(e - 0x6C) != e - 0x64 + 0x58));
    if (bad && g_tribad++ < 10) fprintf(stderr, "[tri] DIVERGE triangulo %llu: nativo %d original %u\n", (unsigned long long)g_tris, r, uint8_t(ctx.eax));
}

// Skinning de personagem do jogo (laco 0x18FC69..0x18FEF0 de 0x18FAA0) em SIMD; chamado de dentro do codigo traduzido por scripts/nativo.py.
// Le: posicoes (eax), normais ([esp+0x14]), ossos ([374CF4], 64 bytes), por vertice: quantidade (+3C, u8), indices (+40, 4 x u8), pesos (+44, 4 x float).
// Grava: posicoes em [374BF8] e, se [esp+0x54], normais em [374E6C]. O jogo so usa isso para montar o buffer de vertices.
// HP_SKIN=0 usa o codigo original; HP_SKIN=2 faz os dois e compara.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "kernel/kernel.h"
using namespace kernel;
typedef float V4 __attribute__((vector_size(16)));
static int Mode() { static int m = getenv("HP_SKIN") ? atoi(getenv("HP_SKIN")) : 1; return m; }
static std::vector<float> g_p, g_n; static uint32_t g_count; static bool g_pend, g_norm;
static inline V4 Load(const uint8_t* p) { V4 v; memcpy(&v, p, 16); return v; }
static inline void Put(uint8_t* p, V4 v) { memcpy(p, &v, 8); float z = v[2]; memcpy(p + 8, &z, 4); }

bool HostSkin(X86Context& ctx, uint8_t* base) {
    int mode = Mode(); if (!mode) return false;
    uint32_t o = ctx.esi, n = R16(o); bool norm = base[ctx.esp + 0x54] != 0;
    const uint8_t *sp = base + ctx.eax, *sn = base + R32(ctx.esp + 0x14), *cnt = base + R32(o + 0x3C), *idx = base + R32(o + 0x40), *wt = base + R32(o + 0x44), *mat = base + R32(0x374CF4);
    uint8_t *dp = base + R32(0x374BF8), *dn = base + R32(0x374E6C);
    if (mode == 2) { g_p.assign(n * 3, 0); g_n.assign(n * 3, 0); dp = reinterpret_cast<uint8_t*>(g_p.data()); dn = reinterpret_cast<uint8_t*>(g_n.data()); g_count = n; g_pend = true; g_norm = norm; }
    for (uint32_t v = 0; v < n; v++, sp += 12, sn += 12, dp += 12, dn += 12, idx += 4, wt += 16) {
        V4 a{}, b{}, c{}, d{};  // soma dos ossos com peso, depois uma multiplicacao so
        for (uint32_t k = 0, e = cnt[v]; k < e; k++) {
            const uint8_t* m = mat + idx[k] * 64; float w; memcpy(&w, wt + k * 4, 4);
            a += Load(m) * w; b += Load(m + 16) * w; c += Load(m + 32) * w; d += Load(m + 48) * w;
        }
        float p[3]; memcpy(p, sp, 12); Put(dp, a * p[0] + b * p[1] + c * p[2] + d);
        if (norm) { memcpy(p, sn, 12); Put(dn, a * p[0] + b * p[1] + c * p[2]); }
    }
    return mode == 1;
}
void HostSkinCheck(uint8_t* base) {
    if (!g_pend) return; g_pend = false;
    static uint64_t total = 0, calls = 0; static double worst = 0, worst_n = 0; static uint32_t bad = 0;
    const uint8_t *dp = base + R32(0x374BF8), *dn = base + R32(0x374E6C);
    for (uint32_t i = 0; i < g_count * 3; i++) {
        float x; memcpy(&x, dp + i * 4, 4); double e = std::fabs(double(x) - g_p[i]); if (!(e <= 1e-3 * (1 + std::fabs(x)))) bad++; if (e > worst) worst = e;
        if (g_norm) { memcpy(&x, dn + i * 4, 4); e = std::fabs(double(x) - g_n[i]); if (!(e <= 1e-3)) bad++; if (e > worst_n) worst_n = e; }
    }
    total += g_count;
    if (++calls % 5000 == 0) std::fprintf(stderr, "[skin] %llu malhas, %llu vertices, maior diferenca pos %g normal %g, fora do limite %u\n", (unsigned long long)calls, (unsigned long long)total, worst, worst_n, bad);
}

// Segundo laco (0x18FF5E..0x18FFB3): copia posicoes e normais prontas para o buffer de vertices. ecx/edi = destinos, [esi+2C] = passo, [esp+0x13] = tem normais.
namespace app { void AddSkinned(uint32_t data); }
bool HostSkinCopy(X86Context& ctx, uint8_t* base) {
    app::AddSkinned(R32(R32(ctx.esi + 4) + 4));
    if (Mode() != 1) return false;
    uint32_t o = ctx.esi, n = R16(o), stride = R32(o + 0x2C); bool norm = base[ctx.esp + 0x13] != 0;
    const uint8_t *p = base + R32(0x374BF8), *q = base + R32(0x374E6C); uint8_t *d = base + ctx.ecx, *e = base + ctx.edi;
    if (norm) for (uint32_t i = 0; i < n; i++, p += 12, q += 12, d += stride, e += stride) { memcpy(d, p, 12); memcpy(e, q, 12); }
    else for (uint32_t i = 0; i < n; i++, p += 12, d += stride) memcpy(d, p, 12);
    return true;
}

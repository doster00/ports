// Tela larga e quadrada. O jogo desenha sempre um quadro logico de 640x480, que a apresentacao estica para a tela inteira; aqui a camera ganha campo de visao
// (Hor+ na tela larga, mais altura na quadrada) e o 2D e encolhido em volta do centro para nao deformar. HP_WIDE=0: imagem 4:3 com faixas.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "gles.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
using namespace kernel;
namespace app {
std::atomic<float> g_aspect{4.0f / 3}; std::atomic<uint32_t> g_film{0};  // g_film: passo do ultimo quadro de filme
void SetOutput(int w, int h) { static const char* e = getenv("HP_WIDE"); if ((e && !atoi(e)) || w < 1 || h < 1) return; float a = std::clamp(float(w) / h, 1.0f, 16.0f / 9); if (a > 1.32f && a < 1.35f) a = 4.0f / 3; g_aspect = a; }
float FrameAspect() { return g_aspect; }
static std::atomic<uint32_t> g_quad{0};  // passo em que saiu um quadrado do tamanho da tela
// fim do passo, com os desenhos dele: tela cheia em ate 2 desenhos = filme (.xmv e 4:3), carga ou tela preta. O fundo animado do menu tem texto por cima e continua largo
void FilmTick(uint32_t draws) { uint32_t p = gles::g_paces; if (draws && draws <= 2 && p - g_quad < 2) g_film = std::max(p, 1u); else if (draws > 2) g_film = 0; }
bool Film() { uint32_t f = g_film; return f && gles::g_paces - f < 6; }
}
static float F(uint32_t a) { float v; uint32_t u = R32(a); memcpy(&v, &u, 4); return v; }
static void Set(uint32_t a, float v) { uint32_t u; memcpy(&u, &v, 4); W32(a, u); }
#define ORIG(a) extern "C" void __imp__sub_##a(X86Context& __restrict ctx, uint8_t* base)

// grava o campo de visao na camera (cam, x, y); o descarte da CPU le os mesmos campos. Duas chamadas so copiam a camera principal, que ja vem corrigida.
ORIG(0016A4F0);
X86_FUNC(sub_0016A4F0) {
    uint32_t ret = R32(ctx.esp); float k = app::g_aspect * 0.75f;
    if (ret != 0xF0057 && ret != 0xF0A6F && k != 1) { if (k > 1) Set(ctx.esp + 8, F(ctx.esp + 8) / k); else Set(ctx.esp + 12, F(ctx.esp + 12) * k); }
    __imp__sub_0016A4F0(ctx, base);
}

// desenha o lote de vertices soltos: 32 bytes cada, buffer [35CDF4], lote de [35CE00] a [35CE10] ([35CDF0] = vertice em escrita, nao serve de base), modo [35CE0C] >= 5 = coordenadas de tela 640x480 (8 = lista de triangulos).
// O que atravessa a tela inteira (fundo, escurecimento, faixas das cenas) continua esticado.
ORIG(001655F0);
X86_FUNC(sub_001655F0) {
    float k = app::g_aspect * 0.75f; uint32_t mode = R32(0x35CE0C), n = R32(0x35CE10) - R32(0x35CE00);
    if (k != 1 && mode >= 5 && mode < 10 && n && n < 65536) {
        uint32_t v0 = mem::VirtualFromPhysical(R32(R32(0x35CDF4) + 4)) + R32(0x35CE00) * 32, step = mode == 8 ? 6 : n;
        static const int log = getenv("HP_LOG2D") ? atoi(getenv("HP_LOG2D")) : 0; static int shown = 0;
        for (uint32_t i = 0; i < n; i += step) {
            uint32_t e = std::min(n, i + step); float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
            for (uint32_t j = i; j < e; j++) { float x = F(v0 + j * 32), y = F(v0 + j * 32 + 4); x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
            if (shown < log && gles::g_paces % 60 == 0) { shown++; fprintf(stderr, "[2d] d=%d p=%u modo %u n=%u %.1f..%.1f x %.1f..%.1f\n", int(R32(0x35CDF0) - v0) / 32 - int(n), unsigned(gles::g_paces), mode, n, x0, x1, y0, y1); }
            if (x0 <= 1 && x1 >= 639) { if (y0 <= 1 && y1 >= 479) app::g_quad = gles::g_paces.load(); continue; }
            for (uint32_t j = i; j < e; j++) { uint32_t a = v0 + j * 32; if (k > 1) Set(a, 320 + (F(a) - 320) / k); else Set(a + 4, 240 + (F(a + 4) - 240) * k); }
        }
    }
    __imp__sub_001655F0(ctx, base);
}

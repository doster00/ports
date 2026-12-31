// Ganchos do jogo. Enderecos do default.xbe USA (SHA-1 82ecf164bfb1919d44e116d078c96f484972eb1b).
#include <time.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include "gles.h"
#include "gpu/backend.h"
#include "kernel/kernel.h"
using namespace kernel;

// HP_TIMES=1: tempo de CPU da thread, por passo, dentro de cada bloco do quadro (0x141770). Inclusivo: um bloco pode conter outro.
static double Cpu() { timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static const bool g_times = getenv("HP_TIMES") && atoi(getenv("HP_TIMES"));
struct Block { const char* name; double ms = 0; uint32_t calls = 0; int depth = 0; Block* next; static Block* head; Block(const char* n) : name(n), next(head) { head = this; } };
Block* Block::head;
struct Timer { Block& b; double t0; Timer(Block& x) : b(x), t0(g_times && !b.depth++ ? Cpu() : 0) {} ~Timer() { if (g_times && !--b.depth) { b.ms += Cpu() - t0; b.calls++; } } };
static void Report() {
    static uint32_t p0 = 0; static double c0 = Cpu(); uint32_t p = gles::g_paces; if (p - p0 < 300) return; double c = Cpu(), k = p - p0;
    fprintf(stderr, "[tempos] thread %.2f ms/passo:", (c - c0) / k);
    for (Block* b = Block::head; b; b = b->next) { if (b->calls) fprintf(stderr, " %s %.2f(%.1f)", b->name, b->ms / k, b->calls / k); b->ms = 0; b->calls = 0; }
    fputc('\n', stderr); p0 = p; c0 = c;
}
#define CRONO(a) extern "C" void __imp__sub_00##a(X86Context& __restrict ctx, uint8_t* base); static Block b_##a(#a); X86_FUNC(sub_00##a) { Timer t(b_##a); __imp__sub_00##a(ctx, base); }
CRONO(140F50) CRONO(0D41C0) CRONO(0CECA0) CRONO(0D4660) CRONO(140CE0) CRONO(161610) CRONO(178440) CRONO(16B1F0) CRONO(0F4820) CRONO(029A00) CRONO(145380) CRONO(1456D0) CRONO(177D00) CRONO(16AF30)
CRONO(0DC870) CRONO(173620) CRONO(176F30) CRONO(177A50) CRONO(16C3B0) CRONO(024E20) CRONO(17C6C0) CRONO(177D70) CRONO(177EE0) CRONO(056AB0) CRONO(16B150) CRONO(177690) CRONO(171190) CRONO(17A060) CRONO(178070)
CRONO(0DC960) CRONO(177D20) CRONO(0EF500) CRONO(0DEBE0) CRONO(0DF5A0) CRONO(177C60) CRONO(01A2D0) CRONO(140410)

extern "C" void __imp__sub_00141770(X86Context& __restrict ctx, uint8_t* base);
static Block b_quadro("QUADRO");
X86_FUNC(sub_00141770) { base[0x36D95C] = gpu::g_skip ? 1 : 0; { Timer t(b_quadro); __imp__sub_00141770(ctx, base); } if (g_times) Report(); }

// Um passo da logica: 25 por segundo fixos, pelo relogio, dentro de 141770; o desenho interpola entre dois passos. Serve para conferir a velocidade do jogo.
namespace app { std::atomic<uint32_t> g_logic{0}; }
extern "C" void __imp__sub_00148CA0(X86Context& __restrict ctx, uint8_t* base);
X86_FUNC(sub_00148CA0) { app::g_logic++; __imp__sub_00148CA0(ctx, base); }

// Desenho de uma malha (chamada por ponteiro). O jogo ja tem a chave [36D95C] que a desliga. HP_NOMESH=1: teste, quanto custa o que nao e desenho.
extern "C" void __imp__sub_0016FB00(X86Context& __restrict ctx, uint8_t* base);
static Block b_mesh("MALHAS");
X86_FUNC(sub_0016FB00) {
    static const bool off = getenv("HP_NOMESH") && atoi(getenv("HP_NOMESH"));
    if (off) { ctx.eax = 1; ctx.esp += 4; return; }
    Timer t(b_mesh); __imp__sub_0016FB00(ctx, base);
}

// Buffers das malhas com ossos (skin.cpp avisa a cada copia); a thread de captura pergunta. Endereco como o jogo o guarda no cabecalho.
namespace app {
static std::atomic<uint32_t> g_bones[4096];
void AddSkinned(uint32_t d) { for (uint32_t i = (d >> 4) * 2654435761u >> 20, n = 0; n < 64; n++, i = (i + 1) & 4095) { uint32_t v = g_bones[i].load(std::memory_order_relaxed); if (v == d) return; if (!v) { g_bones[i].store(d); return; } } }
bool Skinned(uint32_t d) { for (uint32_t i = (d >> 4) * 2654435761u >> 20, n = 0; n < 64; n++, i = (i + 1) & 4095) { uint32_t v = g_bones[i].load(std::memory_order_relaxed); if (v == d) return d != 0; if (!v) return false; } return false; }
}

// Vertices soltos do 2D (1654E0 abre, 165750 acrescenta, 1655F0 desenha): [35CDF4] e o buffer circular; sao dois, alternados por quadro. A captura roda depois, em
// outra thread, entao vale qualquer um ja visto.
namespace app {
bool StreamRing(uint32_t data) {
    static uint32_t seen[4]; static int n = 0; uint32_t vb = R32(0x35CDF4), d = vb ? R32(vb + 4) : 0; bool have = !d;
    for (int i = 0; i < n; i++) have |= seen[i] == d; if (!have) { seen[n & 3] = d; if (n < 4) n++; }
    for (int i = 0; i < n; i++) if (seen[i] == data) return true; return false;
}
}

// A partida do XAPI (154ECB) desiste antes de ligar T: e U:, e sem U: o jogo mostra "Unable to save". Liga as duas pastas
// pela funcao do proprio XAPI (154B80: titulo, nome), que cria UDATA e TDATA\45410037 no disco emulado.
extern "C" void __imp__sub_00154ECB(X86Context& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_00154B80(X86Context& __restrict ctx, uint8_t* base);
X86_FUNC(sub_00154ECB) {
    __imp__sub_00154ECB(ctx, base);
    if (!kernel::QuerySymbolicLink("\\??\\U:").empty()) return;
    X86Context c = ctx; uint32_t cert = R32(0x10118);
    ctx.esp -= 4; W32(ctx.esp, cert + 0x0C); ctx.esp -= 4; W32(ctx.esp, R32(cert + 8)); ctx.esp -= 4; W32(ctx.esp, 0);
    __imp__sub_00154B80(ctx, base);
    if (int32_t(ctx.eax) < 0) LOGE("sem pasta de gravacao: %08X", ctx.eax);
    ctx = c;
}

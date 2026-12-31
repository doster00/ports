// Carregar qualquer fase (teste de estabilidade). default.xbe USA. Copiar para src/host/ (o CMake pega host/*.cpp).
//  HP_LEVEL=<nome sem .lvl | indice 0..69 na tabela>   a primeira fase pedida depois do menu vira essa
//  HP_LEVELS="a,b,c:segundos"                carrega a, depois troca sozinho a cada N segundos ("todas:N" = as 28 com pacote no disco, "todas+K:N" = a partir da K-esima; volta ao comeco)
// Estados do jogo: [356CE4] atual, [356BD4] pedido; 148F40 faz a troca. Fases = ids 6..75, nome em [21BB78+4*id]. O pacote day/night e escolhido pelo proprio
// jogo (140410). Troca durante a partida: 145B30(id), o mesmo caminho do comando StartLevel dos scripts.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>
#include <vector>
#include "kernel/kernel.h"
using namespace kernel;

extern "C" void __imp__sub_00148F40(X86Context& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_00046570(X86Context& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_00145B30(X86Context& __restrict ctx, uint8_t* base);
namespace {
constexpr uint32_t kFirst = 6, kEnd = 76;
using Clock = std::chrono::steady_clock;
bool IsLevel(uint32_t id) { return id >= kFirst && id < kEnd; }
// ids cujo pacote existe no disco (as outras 42 entradas da tabela nao tem resource/*.hog: carregar uma delas derruba o jogo dentro de 140410)
constexpr uint32_t kData[] = {6, 7, 8, 9, 10, 11, 12, 13, 15, 16, 17, 19, 20, 21, 23, 25, 26, 27, 28, 29, 31, 32, 49, 53, 57, 69, 70, 71};
bool HasData(uint32_t id) { for (uint32_t d : kData) if (d == id) return true; return false; }
std::string Name(uint8_t* base, uint32_t id) {
    if (!IsLevel(id)) return "-";
    std::string s = reinterpret_cast<const char*>(base + R32(0x21BB78 + 4 * id));
    return s.substr(0, s.rfind('.'));
}
uint32_t Find(uint8_t* base, const std::string& s) {
    uint32_t id = 0;
    if (!s.empty() && s.find_first_not_of("0123456789") == std::string::npos) id = kFirst + atoi(s.c_str());
    for (uint32_t i = kFirst; !id && i < kEnd; i++) if (Name(base, i) == s || Name(base, i) + ".lvl" == s) id = i;
    if (!IsLevel(id)) { fprintf(stderr, "[fase] nao conheco a fase '%s'\n", s.c_str()); return 0; }
    if (!HasData(id) && !getenv("HP_LEVEL_FORCA")) { fprintf(stderr, "[fase] '%s' nao tem pacote no disco, ignorada\n", s.c_str()); return 0; }
    return id;
}
std::vector<uint32_t> g_list; size_t g_next = 0; double g_secs = 0; bool g_init = false, g_started = false, g_asked = false; Clock::time_point g_t;
void Init(uint8_t* base) {
    g_init = true;
    if (const char* e = getenv("HP_LEVEL")) { if (uint32_t id = Find(base, e)) g_list.push_back(id); }
    if (const char* e = getenv("HP_LEVELS")) {
        std::string s = e; size_t c = s.rfind(':'); g_secs = c == std::string::npos ? 30 : atof(s.c_str() + c + 1); s = s.substr(0, c);
        if (s.rfind("todas", 0) == 0) { size_t p = s.find('+'); for (size_t i = p == std::string::npos ? 0 : atoi(s.c_str() + p + 1); i < std::size(kData); i++) g_list.push_back(kData[i]); }
        else for (size_t a = 0, b; a <= s.size(); a = b + 1) { b = s.find(',', a); if (b == std::string::npos) b = s.size(); if (uint32_t id = Find(base, s.substr(a, b - a))) g_list.push_back(id); }
    }
}
}
X86_FUNC(sub_00148F40) {
    if (!g_init) Init(base);
    uint32_t cur = R32(0x356CE4), req = R32(0x356BD4);
    if (!g_list.empty() && !g_started && IsLevel(req) && !IsLevel(cur)) {
        fprintf(stderr, "[fase] o jogo pediu %u %s, troco por %u %s\n", req, Name(base, req).c_str(), g_list[0], Name(base, g_list[0]).c_str());
        g_started = true; g_next = 1; W32(0x356BD4, req = g_list[0]);
    }
    bool change = cur != req;
    if (change) fprintf(stderr, "[fase] estado %u %s -> %u %s\n", cur, Name(base, cur).c_str(), req, Name(base, req).c_str());
    __imp__sub_00148F40(ctx, base);
    if (change) { g_t = Clock::now(); g_asked = false; if (g_next < g_list.size() && req == g_list[g_next]) g_next++; if (IsLevel(req)) fprintf(stderr, "[fase] carregada %u %s\n", req, Name(base, req).c_str()); return; }
    // HP_SAVEUI=N: N segundos depois de entrar numa fase abre a tela de salvar do jogo (a mesma da pausa e do livro)
    static const int saveui = getenv("HP_SAVEUI") ? atoi(getenv("HP_SAVEUI")) : 0; static bool saved_ui = false;
    if (saveui && !saved_ui && IsLevel(cur) && R32(0x3566E0) == 2 && std::chrono::duration<double>(Clock::now() - g_t).count() > saveui) { saved_ui = true; fprintf(stderr, "[fase] abro a tela de salvar\n"); X86Context c = ctx; ctx.esp -= 4; W32(ctx.esp, 0); __imp__sub_00046570(ctx, base); ctx = c; return; }
    if (g_secs <= 0 || !g_started) return;
    if (cur == 57 || cur == 69 || cur == 70) return;   // cenas hpm24/34/35: sair delas a forca derruba o jogo (17C950/17C0E0); elas acabam sozinhas
    double t = std::chrono::duration<double>(Clock::now() - g_t).count();
    if (t < g_secs) return;
    if (g_next >= g_list.size()) { if (g_list.size() < 2) return; g_next = 0; fprintf(stderr, "[fase] fim da lista\n"); }
    uint32_t id = g_list[g_next];
    if (id == cur) { g_next++; return; }
    if (!g_asked) {                      // o caminho do jogo, com o escurecimento
        g_asked = true; fprintf(stderr, "[fase] peco %u %s (fase %u, estado %u)\n", id, Name(base, id).c_str(), cur, R32(0x3566E0));
        if (IsLevel(cur)) { X86Context saved = ctx; ctx.esp -= 4; W32(ctx.esp, id); ctx.esp -= 4; W32(ctx.esp, 0); __imp__sub_00145B30(ctx, base); ctx = saved; g_t = Clock::now() - std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(g_secs - 8)); }
        else W32(0x356BD4, id);
        return;
    }
    fprintf(stderr, "[fase] o jogo recusou a troca (cena), peco de novo depois\n"); g_asked = false; g_t = Clock::now();   // escrever o estado a forca aqui derruba o jogo (17CF61, 31/12/2026)
}

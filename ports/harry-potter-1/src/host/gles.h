#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
namespace gpu { class Backend; std::unique_ptr<Backend> CreateGles(); }
namespace gles {
// estatistica lida por hooks.cpp
inline std::atomic<uint32_t> g_draws{0}, g_verts{0}, g_calls{0}, g_presents{0}, g_texup{0};
inline std::atomic<uint64_t> g_gl_ns{0}, g_swap_ns{0}, g_wait_ns{0};
int Pending();                  // quadros gravados e ainda nao desenhados
extern std::atomic<bool> g_fps;      // contador na tela (L3)
extern std::atomic<uint32_t> g_paces;  // passos do jogo
bool Quit();                    // a janela pediu para fechar
}

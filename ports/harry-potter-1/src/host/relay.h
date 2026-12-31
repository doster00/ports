// O que muda na thread do jogo entre um desenho e outro e o desenhista precisa saber: viaja junto do desenho (ver relay.cpp).
#pragma once
#include <cstdint>
#include <memory>
#include "gpu/backend.h"
namespace gles {
struct In { uint32_t epoch = 1, fade = 0, ord = 0, frame = 1; int force = -1; bool up = false; uint64_t marks = 0; };
inline In in;  // so a thread que captura desenhos le e escreve
}
namespace gpu { std::unique_ptr<Backend> CreateRelay(std::unique_ptr<Backend> inner); }

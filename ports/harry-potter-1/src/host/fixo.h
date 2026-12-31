// Pipeline fixo do D3D8 (FVF, SetTransform, luzes, geracao de coordenadas) como "programa de vertice": a thread do jogo calcula as constantes e o renderizador
// trata o desenho como outro qualquer (lotes, blocos de constantes, cache). As contas sao as de gpu/shaders.cpp e backend_common.cpp do XboxXBERecomp (MIT, TGP482).
#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>
#include "gpu/backend.h"
#include "gles_shader.h"
namespace fixo {
constexpr uint32_t kMark = 0xF1F0F1F0;  // program[0]; seguem as palavras da chave
inline bool Is(const std::vector<uint32_t>& p) { return !p.empty() && p[0] == kMark; }
inline bool Fixed(const gpu::State& s) { return !s.vs || !(s.vs_handle & 1) || s.vs->program.empty(); }
using Consts = std::array<std::array<float, 4>, 192>;
// devolve o programa deste estado e grava em "c" as constantes que ele le; "groups": bit por grupo de 4 constantes
const std::shared_ptr<gpu::VertexShader>& Make(const gpu::State& s, Consts& c, uint64_t& groups);
gles::VsInfo Scan(const std::vector<uint32_t>& p);
std::string Body(const std::vector<uint32_t>& p, const gles::VsInfo& vi, bool native);  // depois das entradas vN; deixa oPos, oD0, oD1, oFog, oTn e gl_Position
}

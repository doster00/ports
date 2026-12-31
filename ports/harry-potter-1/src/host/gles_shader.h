#pragma once
// GLSL ES a partir do microcodigo de vertice e dos estagios/combinadores de pixel do XDK
#include <cstdint>
#include <string>
#include <vector>
#include "gpu/shaders.h"
namespace gles {
struct VsInfo {
    uint16_t reads = 0;          // registradores de entrada lidos
    bool relative = false;       // le constantes por a0: a tabela vai inteira
    bool clip = false;           // a cauda padrao (c-38, c-37) saiu: oPos ja e de recorte
    bool offset = false;         // le c-37; os demais escrevem a posicao de tela ja com o 0,53125 da biblioteca
    bool w1[4] = {};             // oTn.w escrito
    std::vector<uint8_t> consts; // constantes lidas, na ordem do uniforme (sem a0)
    uint32_t max_const = 0;      // com a0: quantas constantes sobem
};
VsInfo Scan(const std::vector<uint32_t>& prog);
struct Extra { uint8_t fog = 0 /* 1 linear, 2 exp, 3 exp2 */; uint8_t spec = 0; uint8_t atfunc = 7; uint8_t arr = 0 /* 1 + registrador da camada: o estagio 0 e um arranjo */; uint8_t decode[16] = {}; uint8_t slots = 0; /* 1 + registrador (camada, pedaco): constantes no bloco CB, uma faixa por objeto */ };  // decode: 1 BGRA, 2 NORMPACKED3
extern uint32_t g_cb_vec;
std::string Vertex(const std::vector<uint32_t>& prog, const VsInfo& vi, const Extra& x);
std::string Pixel(const gpu::PixelKey& k, const VsInfo& vi, const Extra& x);
}

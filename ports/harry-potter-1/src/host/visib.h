// Testes de visibilidade do jogo com resposta de verdade, alguns quadros atrasada (ver hooks.cpp e gles.cpp). HP_VIS=0 responde sempre "visivel".
#pragma once
#include <atomic>
#include <cstdint>
#include <unordered_map>
namespace vis {
constexpr uint32_t kFr = 16, kOrd = 2048;
struct Shared {
    std::atomic<uint8_t> res[kFr][kOrd];   // 0 nao medido, 1 escondido, 2 visivel, 3 nao se mede (mistura); escrito pela thread de desenho
    uint32_t frame = 1, ord = 0;           // quadro e teste correntes (thread do jogo)
    int force = -1;                        // decisao do objeto inteiro (13BF30): -1 cada malha decide
    int decided = -1;                      // o teste corrente sera medido?
    uint32_t tested = 0, hidden = 0, asked = 0, skipped = 0, objs = 0;
};
extern Shared g;
extern bool on;
struct Mem { uint32_t frame = 0; uint8_t last = 2; uint32_t pf = 0; uint16_t po = 0; };
extern std::unordered_map<uint64_t, Mem> draws;  // por malha e repeticao no quadro: quando foi medida e o que deu
}

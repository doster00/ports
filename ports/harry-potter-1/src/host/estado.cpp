// O que o renderizador (gles.cpp, relay.cpp, vindos do Fable) espera do jogo e o Harry Potter 1 nao usa: visibilidade por consulta, passada unica de transparentes, blocos calados.
#include "visib.h"
namespace vis { Shared g; bool on = false; std::unordered_map<uint64_t, Mem> draws; }
namespace app { uint32_t g_fade = 0; int g_mute_depth = 0, g_mute_class = 0; char g_block[200] = "-"; }

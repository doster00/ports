// Modelo de binding dos shaders GLSL ES que tools/sm3gles gera a partir do bytecode SM1-3 (derivado de sm3msl.h).
// Layouts dos buffers = os de sm3msl.h (Sm3AlphaTest, Sm3ClipPlanes, Sm3PointArgs, Sm3SamplerState).
#pragma once
#include <stdint.h>
#include "sm3msl.h"

// UBOs: binding = SM3G_UBO_BASE(stage) + k, k = SM3_CBV_* (vertex 0..8, pixel 9..17; GL compartilha os pontos
// de binding entre estágios, por isso os dois blocos ficam separados)
#define SM3G_UBO_BASE(stage) ((stage) == SM3_STAGE_VERTEX ? 0 : SM3_CBV_COUNT)
// samplers: pixel s -> binding s; vertex (vertex texture fetch) s -> 16 + s.
// Variante de comparação (shadow) do mesmo registro, se o shader usar as duas: + 32.
#define SM3G_SAMPLER_BASE(stage) ((stage) == SM3_STAGE_VERTEX ? 16 : 0)
#define SM3G_SAMPLER_SHADOW 32
// atributos: layout(location = r) <- v<r>. Formatos inteiros (UBYTE4, SHORT2/4) entram com
// glVertexAttribPointer(normalized = GL_FALSE): o GL converte para float sem normalizar, como o D3D9,
// então o rn_attr_scale do Metal não existe aqui.
// UBOs em std140 (o sm3gles refaz os offsets compactos do dxbc-spirv): diferenças para os structs de sm3msl.h —
//   Sm3ClipPlanes: count @0, plane[i] @16 + 16*i (Metal: @4 + 16*i); Sm3SamplerState[16]: stride 32 (Metal: 28);
//   float c[] / int i[]: vec4/ivec4 stride 16; Sm3AlphaTest e Sm3PointArgs: iguais.
// min16 vira 32 bits; gl_ClipDistance só com a macro RN_CLIP_DISTANCE (GL_EXT_clip_cull_distance), senão array local.
// teste alfa (pixel): macro RN_ALPHA_TEST (padrão true); o runtime define "#define RN_ALPHA_TEST false" logo
// depois da linha #version para a variante sem discard.

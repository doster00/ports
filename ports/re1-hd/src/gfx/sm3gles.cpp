// sm3gles: conversor offline de bytecode D3D9 SM1-3 para GLSL ES 3.1/3.2 (derivado de framework/win32/tools/sm3msl).
// dxbc-spirv (frontend sm3) -> SPIR-V -> SPIRV-Cross CompilerGLSL (es). Modelo de binding em sm3gles.h.
//
// uso: sm3gles [-v 310|320] OUT_DIR SHADER.bin...
//   escreve OUT_DIR/<nome>.{vert,frag} e OUT_DIR/<nome>.row (uma linha da tabela sm3_gles_shaders.inc);
//   uma linha de estado por shader no stdout: "OK <nome>" | "FAIL_SM3 <arq> <msg>" | "FAIL_SPVC <arq> <msg>"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "ir/ir.h"
#include "ir/ir_builder.h"
#include "ir/ir_legalize.h"
#include "ir/passes/ir_pass_lower_io.h"
#include "sm3/sm3_converter.h"
#include "spirv/spirv_builder.h"
#include "spirv/spirv_mapping.h"
#include "util/util_byte_stream.h"

#include "spirv_glsl.hpp"

#include "sm3gles.h"

using namespace dxbc_spv;

namespace {

struct FixedMapping : spirv::ResourceMapping {
    uint32_t stage = 0;
    spirv::DescriptorBinding mapDescriptor(ir::ScalarType type, uint32_t space, uint32_t index) override {
        spirv::DescriptorBinding b;
        b.set = 0;
        b.binding = type == ir::ScalarType::eCbv ? SM3G_UBO_BASE(stage) + index : SM3G_SAMPLER_BASE(stage) + index;
        return b;
    }
    uint32_t mapPushData(ir::ShaderStageMask) override { return 0; }
};

struct Decl { uint32_t reg, usage, index; };
struct Info {
    std::string name;
    uint32_t hash = 0, stage = 0, major = 0, minor = 0;
    std::vector<Decl> inputs, outputs;
    uint32_t sampler_types[16] = {0};
    uint32_t cbv_mask = 0;
    std::vector<std::pair<uint32_t, bool>> samplers;   // (binding, shadow) de cada sampler combinado
};

void scan_tokens(const std::vector<uint32_t> &t, Info &info) {
    info.stage = (t[0] >> 16) == 0xFFFE ? SM3_STAGE_VERTEX : SM3_STAGE_PIXEL;
    info.major = (t[0] >> 8) & 0xFF; info.minor = t[0] & 0xFF;
    for (size_t i = 1; i < t.size() && t[i] != 0x0000FFFFu;) {
        uint32_t op = t[i] & 0xFFFF;
        size_t len = op == 0xFFFE ? (t[i] >> 16) : ((t[i] >> 24) & 0xF);
        if (op == 0x1F && i + 2 < t.size()) {
            uint32_t d = t[i + 1], r = t[i + 2];
            uint32_t type = ((r >> 28) & 7) | ((r >> 8) & 0x18), num = r & 0x7FF;
            if (type == 10) { if (num < 16) info.sampler_types[num] = (d >> 27) & 0xF; }
            else if (type == 1) info.inputs.push_back({num, d & 0x1F, (d >> 16) & 0xF});
            else if (type == 6) info.outputs.push_back({num, d & 0x1F, (d >> 16) & 0xF});
        }
        i += 1 + len;
    }
}

int g_demote_dropped = 0, g_helper_query = 0;

// ajustes no SPIR-V do dxbc-spirv para o GLSL não-Vulkan
bool logical_addressing(std::vector<uint32_t> &spv) {
    std::vector<uint32_t> out(spv.begin(), spv.begin() + 5);
    for (size_t i = 5; i < spv.size();) {
        uint32_t len = spv[i] >> 16, op = spv[i] & 0xFFFF;
        if (!len || i + len > spv.size()) return false;
        if (op == 17 && spv[i + 1] == 5347) { i += len; continue; }          // OpCapability PhysicalStorageBufferAddresses
        if (op == 32 && spv[i + 2] == 5349) return false;                    // OpTypePointer PhysicalStorageBuffer
        if (op == 71 && len == 4 && spv[i + 2] == 31 && spv[i + 3] == 0) { i += len; continue; }   // Component 0 (padrão; ES não tem)
        // demote (discard do teste alfa / texkill) -> OpKill = discard do GLSL ES; o resto do bloco some até o terminador
        if (op == 17 && spv[i + 1] == 5379) { i += len; continue; }          // OpCapability DemoteToHelperInvocation
        if (op == 10 && !strcmp((const char *)&spv[i + 1], "SPV_EXT_demote_to_helper_invocation")) { i += len; continue; }
        if (op == 5381) { g_helper_query++; return false; }                  // OpIsHelperInvocationEXT: sem equivalente
        if (op == 5380) {
            out.push_back((1u << 16) | 252);                                 // OpKill
            for (i += len; i < spv.size();) {
                uint32_t l2 = spv[i] >> 16, o2 = spv[i] & 0xFFFF;
                i += l2;
                if (o2 >= 249 && o2 <= 255) break;                           // OpBranch..OpUnreachable
                g_demote_dropped++;
            }
            continue;
        }
        size_t at = out.size();
        out.insert(out.end(), spv.begin() + i, spv.begin() + i + len);
        if (op == 14 && spv[i + 1] == 5348) out[at + 1] = 0;                 // OpMemoryModel PSB64 -> Logical
        i += len;
    }
    spv.swap(out);
    return true;
}

// Os layouts "legados" do dxbc-spirv são compactos (ex. Sm3ClipPlanes: uint em 0, vec4 em 4, 20...; Sm3SamplerState[]
// com stride 28) e o GLSL ES só aceita std140. Refaz Offset/ArrayStride de todo bloco uniforme em std140; o runtime
// GLES empacota os buffers nesse layout (descrito em desc quando pedido).
void std140_layout(std::vector<uint32_t> &spv, std::string *desc) {
    struct T { int kind = -1; uint32_t a = 0, b = 0; std::vector<uint32_t> m; };   // 0 escalar, 1 vetor, 2 array, 3 struct
    std::map<uint32_t, T> types;
    std::map<uint32_t, uint32_t> consts;
    std::map<uint32_t, std::string> names;
    std::vector<uint32_t> blocks;
    std::map<std::pair<uint32_t, uint32_t>, size_t> off_pos;
    std::map<uint32_t, size_t> stride_pos;
    for (size_t i = 5; i < spv.size();) {
        uint32_t len = spv[i] >> 16, op = spv[i] & 0xFFFF;
        const uint32_t *w = &spv[i];
        if (op == 5) names[w[1]] = (const char *)&w[2];
        else if (op == 20 || op == 21 || op == 22) types[w[1]].kind = 0;
        else if (op == 23) { auto &t = types[w[1]]; t.kind = 1; t.a = w[2]; t.b = w[3]; }
        else if (op == 28) { auto &t = types[w[1]]; t.kind = 2; t.a = w[2]; t.b = w[3]; }
        else if (op == 30) { auto &t = types[w[1]]; t.kind = 3; t.m.assign(w + 2, w + len); }
        else if (op == 43) consts[w[2]] = w[3];
        else if (op == 71 && w[2] == 2) blocks.push_back(w[1]);
        else if (op == 71 && w[2] == 6) stride_pos[w[1]] = i + 3;
        else if (op == 72 && w[3] == 35) off_pos[{w[1], w[2]}] = i + 4;
        i += len;
    }
    auto r16 = [](uint32_t x) { return (x + 15) & ~15u; };
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> memo;   // id -> (align, size)
    std::function<std::pair<uint32_t, uint32_t>(uint32_t)> lay = [&](uint32_t id) -> std::pair<uint32_t, uint32_t> {
        auto it = memo.find(id);
        if (it != memo.end()) return it->second;
        const T &t = types[id];
        std::pair<uint32_t, uint32_t> r{4, 4};
        if (t.kind == 1) r = {t.b == 2 ? 8u : 16u, 4 * t.b};
        else if (t.kind == 2) {
            auto e = lay(t.a);
            uint32_t stride = r16(std::max(e.second, e.first));
            if (stride_pos.count(id)) spv[stride_pos[id]] = stride;
            r = {r16(e.first), stride * consts[t.b]};
        } else if (t.kind == 3) {
            uint32_t off = 0, al = 16;
            for (uint32_t k = 0; k < t.m.size(); k++) {
                auto e = lay(t.m[k]);
                off = (off + e.first - 1) / e.first * e.first;
                if (off_pos.count({id, k})) spv[off_pos[{id, k}]] = off;
                if (desc) *desc += names[id] + "." + std::to_string(k) + "@" + std::to_string(off) + " ";
                off += e.second;
                if (types[t.m[k]].kind >= 2) off = r16(off);
                al = std::max(al, e.first);
            }
            r = {r16(al), r16(off)};
        }
        memo[id] = r;
        return r;
    };
    for (uint32_t b : blocks) lay(b);
}

// O SM3 do dxbc-spirv amostra o mesmo sampler com e sem comparação (o shadow map é decidido em tempo de execução por
// Sm3SamplerState.use_dref). No GLSL um sampler é sampler2D ou sampler2DShadow, nunca os dois: as amostragens dref
// passam a usar uma cópia da variável do sampler (mesmo binding), e o SPIRV-Cross gera dois combinados.
// Retorna o nº de samplers duplicados; -1 se um OpSampledImage serve aos dois tipos de amostragem.
int split_dref_samplers(std::vector<uint32_t> &spv, std::set<uint32_t> &clones) {
    std::map<uint32_t, size_t> load_at, sampled_at, var_at;
    std::map<uint32_t, int> si_use;   // sampled image id -> bit 1 dref, bit 2 normal
    size_t ep_at = 0;
    for (size_t i = 5; i < spv.size();) {
        uint32_t len = spv[i] >> 16, op = spv[i] & 0xFFFF;
        if (op == 15 && !ep_at) ep_at = i;
        else if (op == 59) var_at[spv[i + 2]] = i;
        else if (op == 61) load_at[spv[i + 2]] = i;
        else if (op == 86) sampled_at[spv[i + 2]] = i;
        else if ((op >= 89 && op <= 92) || op == 97) si_use[spv[i + 3]] |= 1;
        else if ((op >= 87 && op <= 88) || (op >= 93 && op <= 96) || op == 100 || op == 101 || op == 103 || op == 106)
            si_use[spv[i + 3]] |= 2;   // sample/fetch/gather/query com sampled image
        i += len;
    }
    std::map<uint32_t, uint32_t> clone;          // variável sampler -> cópia
    std::map<size_t, std::vector<uint32_t>> before, after;   // instruções a inserir antes/depois do índice
    std::map<size_t, std::pair<uint32_t, uint32_t>> patch;    // índice da palavra -> novo valor
    uint32_t &bound = spv[3];
    for (auto &u : si_use) {
        if (!(u.second & 1)) continue;
        if (u.second & 2) return -1;
        auto si = sampled_at.find(u.first);
        if (si == sampled_at.end()) return -1;
        size_t s = si->second;
        auto ld = load_at.find(spv[s + 4]);
        if (ld == load_at.end()) return -1;
        uint32_t stype = spv[ld->second + 1], var = spv[ld->second + 3];
        if (!var_at.count(var)) return -1;
        if (!clone.count(var)) {
            uint32_t nv = bound++;
            clone[var] = nv;
            size_t v = var_at[var];
            after[v].insert(after[v].end(), {(4u << 16) | 59, spv[v + 1], nv, 0});   // OpVariable UniformConstant
        }
        uint32_t nl = bound++;
        before[s].insert(before[s].end(), {(4u << 16) | 61, stype, nl, clone[var]});
        patch[s + 4] = {spv[s + 4], nl};
    }
    if (clone.empty()) return 0;
    for (auto &c : clone) clones.insert(c.second);
    std::vector<uint32_t> out(spv.begin(), spv.begin() + 5);
    for (size_t i = 5; i < spv.size();) {
        uint32_t len = spv[i] >> 16, op = spv[i] & 0xFFFF;
        if (before.count(i)) out.insert(out.end(), before[i].begin(), before[i].end());
        size_t at = out.size();
        out.insert(out.end(), spv.begin() + i, spv.begin() + i + len);
        for (uint32_t k = 0; k < len; k++) if (patch.count(i + k)) out[at + k] = patch[i + k].second;
        if (i == ep_at) {                         // interface do entry point (SPIR-V 1.4+ lista todas as globais)
            for (auto &c : clone) out.push_back(c.second);
            out[at] = ((len + (uint32_t)clone.size()) << 16) | op;
        }
        if (op == 71) {                           // decorações de binding copiadas para a cópia
            for (auto &c : clone) if (spv[i + 1] == c.first && (spv[i + 2] == 33 || spv[i + 2] == 34))
                out.insert(out.end(), {(4u << 16) | 71, c.second, spv[i + 2], spv[i + 3]});
        }
        if (after.count(i)) out.insert(out.end(), after[i].begin(), after[i].end());
        i += len;
    }
    spv.swap(out);
    return (int)clone.size();
}

// 0 ok; 1 falha sm3 -> SPIR-V; 2 falha SPIRV-Cross
int convert(const std::vector<uint32_t> &tokens, Info &info, uint32_t version, std::string &glsl, std::string &err) {
    ir::Builder builder;
    util::ByteReader reader(tokens.data(), tokens.size() * 4);
    sm3::Converter::Options o = {};
    o.name = info.name.c_str();
    o.includeDebugNames = true;
    sm3::Converter converter(reader, o);
    if (!converter.convertShader(builder)) { err = "sm3 conversion failed"; return 1; }

    ir::CompileOptions co = {};
    co.cseOptions.relocateDescriptorLoad = true;
    co.descriptorIndexing.optimizeDescriptorIndexing = true;
    co.min16Options.enableFloat16 = false;   // GLSL ES não tem float16: min16 vira 32 bits
    co.min16Options.enableInt16 = false;
    ir::legalizeIr(builder, co);
    {
        ir::LowerIoPass pass(builder);
        pass.lowerSampleCountToSpecConstant(0u);
        static const ir::BuiltIn order[SM3_CBV_COUNT] = {
            ir::BuiltIn::eLegacyConstFloat, ir::BuiltIn::eLegacyConstInt, ir::BuiltIn::eLegacyConstBool,
            ir::BuiltIn::eLegacyAlphaTest, ir::BuiltIn::eLegacyFog, ir::BuiltIn::eLegacyClipPlanes,
            ir::BuiltIn::eLegacyPointArgs, ir::BuiltIn::eLegacySamplerState, ir::BuiltIn::eLegacyTextureStage,
        };
        for (uint32_t k = 0; k < SM3_CBV_COUNT; k++) pass.lowerLegacyBuiltInToCbv(order[k], 0u, k);
    }

    FixedMapping mapping;
    mapping.stage = info.stage;
    spirv::SpirvBuilder::Options so = {};
    so.includeDebugNames = true;
    so.floatControls2 = false;
    so.supportedRoundModesF16 = so.supportedRoundModesF32 = so.supportedRoundModesF64 = ir::RoundMode::eNearestEven | ir::RoundMode::eZero;
    so.supportedDenormModesF16 = so.supportedDenormModesF32 = so.supportedDenormModesF64 = ir::DenormMode::eFlush | ir::DenormMode::ePreserve;
    spirv::SpirvBuilder sb(builder, mapping, so);
    sb.buildSpirvBinary();
    size_t size = 0;
    sb.getSpirvBinary(size, nullptr);
    std::vector<uint32_t> spv(size / 4);
    sb.getSpirvBinary(size, spv.data());

    // o builder sempre declara AddressingModelPhysicalStorageBuffer64 + capability; o GLSL não-Vulkan recusa.
    // Se nenhum ponteiro físico for usado (SM3 não tem), troca por Logical e tira a capability.
    int hq = g_helper_query;
    if (!logical_addressing(spv)) {
        err = g_helper_query != hq ? "spirv: OpIsHelperInvocationEXT" : "spirv: uses PhysicalStorageBuffer pointers";
        return 2;
    }
    std::set<uint32_t> clones;
    {
        std::string desc;
        std140_layout(spv, getenv("SM3GLES_DEBUG") ? &desc : nullptr);
        if (split_dref_samplers(spv, clones) < 0) { err = "spirv: sampled image used with and without dref"; return 2; }
        if (!desc.empty()) fprintf(stderr, "%s layout: %s\n", info.name.c_str(), desc.c_str());
    }
    if (getenv("SM3GLES_SPV")) std::ofstream(std::string(getenv("SM3GLES_SPV")) + "/" + info.name + ".spv", std::ios::binary)
        .write((const char *)spv.data(), spv.size() * 4);

    try {
        spirv_cross::CompilerGLSL c(std::move(spv));
        auto opts = c.get_common_options();
        opts.es = true;
        opts.version = version;
        opts.vulkan_semantics = false;
        opts.enable_420pack_extension = false;
        opts.vertex.fixup_clipspace = true;    // z do D3D (0..w) -> GL (-w..w)
        opts.fragment.default_float_precision = spirv_cross::CompilerGLSL::Options::Highp;
        opts.fragment.default_int_precision = spirv_cross::CompilerGLSL::Options::Highp;
        c.set_common_options(opts);
        auto eps = c.get_entry_points_and_stages();
        if (eps.size() != 1) { err = "expected one entry point"; return 2; }

        // GLSL não tem imagem/sampler separados: combina e dá ao combinado o binding do registro da imagem
        // a mesma imagem usada sem sampler (textureSize/texelFetch) vira um 2º combinado com o sampler fictício:
        // mesma unidade de textura e mesmo tipo, então ganha o mesmo binding com outro nome (GLSL permite)
        uint32_t dummy = c.build_dummy_sampler_for_combined_images();
        c.build_combined_image_samplers();
        std::map<uint32_t, int> seen;
        for (auto &cs : c.get_combined_image_samplers()) {
            if (dummy && cs.sampler_id == dummy) {
                uint32_t b = c.get_decoration(cs.image_id, spv::DecorationBinding);
                c.set_decoration(cs.combined_id, spv::DecorationBinding, b);
                c.set_name(cs.combined_id, "rn_s" + std::to_string(b) + "_q");
                continue;
            }
            uint32_t b = c.get_decoration(cs.image_id, spv::DecorationBinding);
            const auto &type = c.get_type(c.get_type_from_variable(cs.combined_id).self);
            bool shadow = type.image.depth || clones.count(cs.sampler_id);
            if (getenv("SM3GLES_DEBUG"))
                fprintf(stderr, "%s combined %u: image %u sampler %u binding %u dim %d depth %d\n", info.name.c_str(),
                        (unsigned)cs.combined_id, (unsigned)cs.image_id, (unsigned)cs.sampler_id, b, (int)type.image.dim, (int)type.image.depth);
            uint32_t nb = b + (shadow ? SM3G_SAMPLER_SHADOW : 0);
            c.set_decoration(cs.combined_id, spv::DecorationBinding, nb);
            c.set_name(cs.combined_id, (shadow ? "rn_shadow" : "rn_s") + std::to_string(b));
            info.samplers.push_back({nb, shadow});
            if (seen[nb]++) { err = "spirv-cross: two combined samplers on binding " + std::to_string(nb); return 2; }
        }
        glsl = c.compile();
        auto res = c.get_shader_resources();
        uint32_t base = SM3G_UBO_BASE(info.stage);
        for (auto &ub : res.uniform_buffers) {
            uint32_t b = c.get_decoration(ub.id, spv::DecorationBinding);
            if (b >= base && b < base + SM3_CBV_COUNT) info.cbv_mask |= 1u << (b - base);
        }
    } catch (const std::exception &e) { err = std::string("spirv-cross: ") + e.what(); return 2; }
    return 0;
}

// teste alfa do D3D9 em todo pixel shader: guarda com a macro RN_ALPHA_TEST (o runtime gera a variante sem discard)
std::string alpha_test_variant(const std::string &src, bool &found) {
    found = false;
    std::string out = src;
    // "if (!alphaTest(" ou "if (!alphaTest_1(" (o SPIRV-Cross renomeia quando o bloco UBO se chama alphaTest)
    for (size_t p = 0; (p = out.find("if (!alphaTest", p)) != std::string::npos; p += 20) {
        size_t q = p + 14;
        while (q < out.size() && (isalnum((unsigned char)out[q]) || out[q] == '_')) q++;
        if (q >= out.size() || out[q] != '(') continue;
        out.replace(p, 5, "if (RN_ALPHA_TEST && !");
        found = true;
    }
    if (!found) return src;
    size_t nl = out.find('\n');
    out.insert(nl + 1, "#ifndef RN_ALPHA_TEST\n#define RN_ALPHA_TEST true\n#endif\n");
    return out;
}

// planos de clipagem do usuário (D3DRS_CLIPPLANEENABLE): o vs escreve gl_ClipDistance, que no ES só existe com
// GL_EXT_clip_cull_distance. Sem a macro RN_CLIP_DISTANCE as escritas vão para um array local (sem clipagem).
std::string clip_distance_optional(const std::string &src, bool &found) {
    found = false;
    const std::string ext = "#extension GL_EXT_clip_cull_distance : require\n";
    size_t e = src.find(ext);
    if (e == std::string::npos) return src;
    std::string out = src;
    out.erase(e, ext.size());
    std::string decl;
    size_t d = out.find("out float gl_ClipDistance[");
    if (d != std::string::npos) { size_t end = out.find('\n', d); decl = out.substr(d, end - d); out.erase(d, end - d + 1); }
    for (size_t p = 0; (p = out.find("gl_ClipDistance", p)) != std::string::npos; p += 15) out.replace(p, 15, "rn_ClipDistance");
    std::string n = decl.empty() ? "8" : decl.substr(decl.find('[') + 1, decl.find(']') - decl.find('[') - 1);
    size_t nl = out.find('\n');
    out.insert(nl + 1, "#ifdef RN_CLIP_DISTANCE\n" + ext + (decl.empty() ? "" : decl + "\n") +
                       "#define rn_ClipDistance gl_ClipDistance\n#else\nfloat rn_ClipDistance[" + n + "];\n#endif\n");
    found = true;
    return out;
}

}  // namespace

int main(int argc, char **argv) {
    uint32_t version = 310;
    int a = 1;
    if (argc > 2 && !strcmp(argv[1], "-v")) { version = atoi(argv[2]); a = 3; }
    if (argc - a < 2) { fprintf(stderr, "uso: sm3gles [-v 310|320] OUT_DIR SHADER.bin...\n"); return 2; }
    std::string out = argv[a++];
    int bad = 0;
    for (; a < argc; a++) {
        std::ifstream f(argv[a], std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (bytes.size() < 8 || bytes.size() % 4) { printf("FAIL_SM3 %s not a shader\n", argv[a]); bad++; continue; }
        std::vector<uint32_t> tokens(bytes.size() / 4);
        memcpy(tokens.data(), bytes.data(), bytes.size());
        Info info;
        uint32_t h = 2166136261u;
        for (char ch : bytes) h = (h ^ (uint8_t)ch) * 16777619u;
        info.hash = h;
        scan_tokens(tokens, info);
        char nm[32]; snprintf(nm, sizeof nm, "%s_%08x", info.stage == SM3_STAGE_VERTEX ? "vs" : "ps", h);
        info.name = nm;
        std::string glsl, err;
        int r = convert(tokens, info, version, glsl, err);
        if (r) {
            for (auto &ch : err) if (ch == '\n') ch = ' ';
            printf("%s %s %s\n", r == 1 ? "FAIL_SM3" : "FAIL_SPVC", argv[a], err.c_str()); fflush(stdout); bad++; continue;
        }
        bool at = false, clip = false;
        if (info.stage == SM3_STAGE_PIXEL) glsl = alpha_test_variant(glsl, at);
        else glsl = clip_distance_optional(glsl, clip);
        uint32_t flags = (at ? 1u : 0u) | (clip ? 2u : 0u);   // 1 teste alfa (RN_ALPHA_TEST), 2 clip distance
        std::ofstream(out + "/" + info.name + (info.stage == SM3_STAGE_VERTEX ? ".vert" : ".frag")) << glsl;
        std::ostringstream row;
        row << "{0x" << std::hex << info.hash << std::dec << "u, " << info.stage << ", " << info.major << ", \"" << info.name
            << "\", 0x" << std::hex << info.cbv_mask << std::dec << "u, {";
        for (int s = 0; s < 16; s++) row << (s ? "," : "") << info.sampler_types[s];
        row << "}, " << info.inputs.size() << ", {";
        for (size_t i = 0; i < info.inputs.size() && i < SM3_MAX_IO; i++)
            row << (i ? "," : "") << "{" << info.inputs[i].reg << "," << info.inputs[i].usage << "," << info.inputs[i].index << "}";
        row << "}, " << info.outputs.size() << ", {";
        for (size_t i = 0; i < info.outputs.size() && i < SM3_MAX_IO; i++)
            row << (i ? "," : "") << "{" << info.outputs[i].reg << "," << info.outputs[i].usage << "," << info.outputs[i].index << "}";
        row << "}, " << flags << ", " << info.samplers.size() << ", {";
        for (size_t i = 0; i < info.samplers.size(); i++) row << (i ? "," : "") << info.samplers[i].first;
        row << "}},\n";
        std::ofstream(out + "/" + info.name + ".row") << row.str();
        printf("OK %s flags=%u dropped=%d\n", nm, flags, g_demote_dropped); fflush(stdout);
        g_demote_dropped = 0;
    }
    return bad ? 1 : 0;
}

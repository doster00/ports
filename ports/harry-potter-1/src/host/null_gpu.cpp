// Video nulo: conta desenhos e vertices, nada aparece. HP_STATS=quadro: lista o que esse quadro usa.
#include "null_gpu.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include "gpu/shaders.h"
#include "gpu/texture.h"
#include "gpu/vertex.h"
#include "kernel/kernel.h"
namespace gpu {
NullStats g_null;
class Null final : public Backend {
    uint32_t frame_ = 0, want_ = getenv("HP_STATS") ? atoi(getenv("HP_STATS")) : 0;
    std::map<std::string, std::pair<int, uint32_t>> n_;
    void Note(const std::string& k, uint32_t v = 0) { auto& e = n_[k]; e.first++; e.second += v; }
    static std::string F(const char* f, ...) { char b[600]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }
public:
    bool Init(uint32_t w, uint32_t h) override { fprintf(stderr, "[gpu] tela %ux%u\n", w, h); return true; }
    void Clear(const State& s, uint32_t c, const uint8_t*, uint32_t f, uint32_t col, float z, uint32_t) override {
        g_null.clears++; if (frame_ == want_ && want_) Note(F("clear rt %08X zs %08X flags %X cor %08X z %g ret %u", s.rt.data, s.zs.data, f, col, z, c)); }
    void Draw(const State& s, uint32_t prim, uint32_t st, uint32_t n, const uint8_t* ix) override {
        g_null.draws++; g_null.verts += n;
        if (!want_ || frame_ != want_) return;
        Assembled a; if (!Assemble(s, prim, st, n, ix, a)) { Note("descartado"); return; }
        uint64_t ph = s.vs && (s.vs_handle & 1) ? Hash(s.vs->program.data(), s.vs->program.size() * 4) : 0;
        if (s.vs && !s.vs->hash) const_cast<VertexShader*>(s.vs.get())->hash = ph;
        Note(F("vs %08X prog %04X instr %zu ps %08X", s.vs_handle, unsigned(ph & 0xFFFF), s.vs ? s.vs->program.size() / 4 : 0, s.ps ? s.ps->handle : 0), n);
        static std::set<uint64_t> seen; if (s.vs && seen.insert(ph).second) { std::string h = VertexProgramHlsl(s.vs->program, a.regs, 0); size_t b = h.find("VOut main"), z = h.find("    VOut o;"); fprintf(stderr, "[vs %04X]\n%s\n", unsigned(ph & 0xFFFF), h.substr(b, z - b).c_str());
            for (int i = 0; i < 192; i++) { auto& c = s.vsc[i]; if (c[0] || c[1] || c[2] || c[3]) if (h.find("c[" + std::to_string(i) + "]") != std::string::npos) fprintf(stderr, "  c[%d] = %g %g %g %g\n", i, c[0], c[1], c[2], c[3]); }
            fprintf(stderr, "  neblina modo %X ini %g fim %g dens %g cor %08X\n", s.rs[kRsFogTableMode], *(float*)&s.rs[kRsFogStart], *(float*)&s.rs[kRsFogEnd], *(float*)&s.rs[kRsFogDensity], s.rs[kRsFogColor]); }
        std::string e; for (int r = 0; r < 16; r++) if (a.regs >> r & 1) e += F("v%d:%u@%u/%u ", r, a.elements[r].format, a.elements[r].offset, a.buffers[a.elements[r].buffer].stride);
        Note("layout " + e, n);
        Note(F("prim %u %s", prim, ix ? "indexado" : "direto"), n);
        Note(F("rt %08X fmt %08X size %08X zs %08X vp %u,%u %ux%u z %g-%g", s.rt.data, s.rt.format, s.rt.size, s.zs.data, s.viewport.x, s.viewport.y, s.viewport.w, s.viewport.h, s.viewport.min_z, s.viewport.max_z), n);
        TexInfo ti[4]; for (int i = 0; i < 4; i++) { TextureDesc d; if (DescribeStage(s, i, d)) { ti[i].kind = d.cube ? kTexCube : d.depth > 1 ? kTex3D : kTex2D; ti[i].rect = d.linear;
            Note(F("tex est %d fmt %02X %s %ux%u niv %u", i, d.format, Format(d.format).name, d.width, d.height, d.levels));
            Note(F("amostra est %d u%u v%u mag%u min%u mip%u bias%X max%u", i, s.tss[i][0], s.tss[i][1], s.tss[i][3], s.tss[i][4], s.tss[i][5], s.tss[i][6], s.tss[i][7])); } }
        PixelKey k = MakePixelKey(s, ti); 
        uint64_t kh = Hash(&k, sizeof k); static std::set<uint64_t> pseen; if (pseen.insert(kh).second) { std::string h = PixelHlsl(k); size_t b = h.find("float4 main("); fprintf(stderr, "[ps %04X]\n%s\n", unsigned(kh & 0xFFFF), h.substr(b).c_str()); } FixedKey fk = MakeFixedKey(s);
        std::string ff; if (k.programmable) ff = F("comb %X rgb %08X %08X a %08X %08X fim %08X %08X modos %X", k.count, k.rgb_in[0], k.rgb_out[0], k.a_in[0], k.a_out[0], k.final_abcd, k.final_efg, k.tex_modes);
        else for (int i = 0; i < 4 && k.ff[i][0] > 1; i++) ff += F("[%u:%X,%X %u:%X,%X r%u] ", k.ff[i][0], k.ff[i][1], k.ff[i][2], k.ff[i][4], k.ff[i][5], k.ff[i][6], k.ff[i][8]);
        Note(F("pixel %04X at%u flat%u ", unsigned(kh & 0xFFFF), k.alphatest, k.flat) + ff, n);
        auto S = [&](uint32_t m) { return s.simple[m >> 2]; };
        Note(F("mistura %u %X %X %X cw %X | at %u %X %u | z %u %X w%u | st %u cull %X/%X fog %u luz %u/%X dith %u off %u", S(kMBlendEnable), S(kMSrcBlend), S(kMDestBlend), S(kMBlendOp), S(kMColorWriteEnable), S(kMAlphaTestEnable), S(kMAlphaFunc), S(kMAlphaRef),
            s.rs[kRsZEnable], S(kMZFunc), S(kMZWriteEnable), s.rs[kRsStencilEnable], s.rs[kRsCullMode], s.rs[kRsFrontFace], s.rs[kRsFogEnable], s.rs[kRsLighting], s.light_enable, S(kMDitherEnable), S(kMSolidOffsetEnable)), n);
        Note(F("tamanho <%u", n < 8 ? 8 : n < 32 ? 32 : n < 128 ? 128 : n < 512 ? 512 : 99999), n);
        for (uint32_t b = 0; b < a.buffer_count; b++) Note(F("vb %08X desl %u", kernel::R32(s.streams[0].vb + 4), s.streams[0].offset), n);
    }
    void Copy(const Surface& a, const Surface& b, uint32_t, uint32_t, uint32_t, float, float) override { g_null.copies++; if (frame_ == want_ && want_) Note(F("copia %08X -> %08X", a.data, b.data)); }
    void Present(const Surface&) override {
        g_null.presents++;
        if (want_ && frame_ == want_) { std::set<std::string> vb; for (auto& [k, v] : n_) if (k[0] == 'v' && k[1] == 'b') vb.insert(k); else fprintf(stderr, "[st] %5d %7u %s\n", v.first, v.second, k.c_str());
            fprintf(stderr, "[st] %zu buffers de vertice distintos\n", vb.size()); int c = 0; for (auto& k : vb) if (c++ < 12) fprintf(stderr, "[st]   %s x%d\n", k.c_str(), n_[k].first); }
        frame_++;
    }
    void Sync(uint32_t d, uint32_t) override { if (want_) fprintf(stderr, "[gpu] quadro %u Sync %08X\n", frame_, d); }
    void SyncLate(uint32_t) override {}
    void Flush() override {}
    void SetGamma(const uint8_t*) override {}
};
std::unique_ptr<Backend> CreateNull() { return std::make_unique<Null>(); }
}

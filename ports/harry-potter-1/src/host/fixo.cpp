#include "fixo.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include "gpu/shaders.h"
#include "gpu/vertex.h"
namespace fixo {
// lugar das constantes: 0 wvp, 4 wv, 7 normais, 10 texturas (4 cada), 26 material (difusa, ambiente, especular, emissiva, brilho), 31 ambiente, 32 luzes (7 cada), 88 e 89 cores de quem nao as tem
enum { kWvp = 0, kWv = 4, kWvn = 7, kTm = 10, kMat = 26, kAmb = 31, kLt = 32, kAttr = 88 };
struct Key { uint32_t mark, light, types, tex[4], regs, pre, stages, layout[2]; };
static constexpr size_t kWords = sizeof(Key) / 4;
static std::string F(const char* f, ...) { char b[1024]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }

// percorre a chave uma vez so: com "s" escreve o texto, sem ele so anota o que se le
struct Gen {
    const Key& k; gles::VsInfo& vi; bool write; bool used[192] = {}; std::string s;
    std::string C(int i) { used[i] = true; if (!write) return "c[0]"; auto it = std::find(vi.consts.begin(), vi.consts.end(), uint8_t(i)); return F("c[%d]", int(it - vi.consts.begin())); }
    std::string V(int r, const char* def) { if (!(k.regs >> r & 1)) return def; vi.reads |= uint16_t(1u << r); return F("v%d", r); }
    std::string Dots(const char* v, int at, int n) { std::string o = F("vec%d(", n); for (int i = 0; i < n; i++) o += F("%sdot(%s, ", i ? ", " : "", v) + C(at + i) + ")"; return o + ")"; }
    void Run() {
        const bool lit = !k.pre && (k.light & 1); bool vn = lit && k.types, vp = lit && (k.light & 4) && (k.light & 2) && k.types;
        for (uint32_t t = 0; t < k.stages; t++) if (!k.pre) { uint32_t g = k.tex[t] >> 4 & 7; vn |= g == 1 || g == 3; vp |= g == 2 || g == 3; }
        for (int n = 0; n < 8 && lit; n++) { uint32_t y = k.types >> n * 2 & 3; vp |= y == 1 || y == 2; }
        if (k.pre) s += "oPos = " + V(0, "vec4(0,0,0,1)") + ";\n";
        else {
            s += "vec4 ip = vec4(" + V(0, "vec4(0,0,0,1)") + ".xyz, 1.0);\noPos = " + Dots("ip", kWvp, 4) + ";\n";
            if (vp) s += "vec3 vp = " + Dots("ip", kWv, 3) + ";\n";
            if (vn) { s += "vec4 in4 = vec4(" + V(2, "vec4(0)") + ".xyz, 0.0); vec3 vn = " + Dots("in4", kWvn, 3) + ";\n"; if (k.light & 8) s += "vn = dot(vn, vn) > 0.0 ? normalize(vn) : vn;\n"; }
        }
        if (lit) {
            auto src = [&](int field, int mat) { uint32_t m = k.light >> (8 + field * 2) & 3; if (m == 1 && (k.regs >> 3 & 1)) return V(3, ""); if (m == 2 && (k.regs >> 4 & 1)) return V(4, ""); return C(kMat + mat); };
            const bool spec = (k.light & 2) && k.types;
            s += "vec4 md = " + src(0, 0) + ", ma = " + src(2, 1) + ", me = " + src(3, 3) + ";\nvec3 la = vec3(0), ld = vec3(0), ls = vec3(0);\n";
            if (spec) s += (k.light & 4) ? "vec3 eye = -normalize(vp);\n" : "vec3 eye = vec3(0, 0, 1);\n";
            for (int n = 0; n < 8; n++) {
                uint32_t type = k.types >> n * 2 & 3; if (!type) continue; int b = kLt + n * 7;  // 1 ponto, 2 foco, 3 direcional
                if (type == 3) s += "{ vec3 l = -" + C(b + 4) + ".xyz; float att = 1.0;\n";  // ja normalizada
                else {
                    std::string P = C(b + 3), A = C(b + 5); s += "{ vec3 dv = " + P + ".xyz - vp; float dist = length(dv); vec3 l = dv / max(dist, 1e-6); float att = dist > " + P + ".w ? 0.0 : 1.0 / max(" + A + ".x + " + A + ".y * dist + " + A + ".z * dist * dist, 1e-6);\n";
                    if (type == 2) { std::string D = C(b + 4), K = C(b + 6); s += "float rho = dot(-l, " + D + ".xyz); att *= rho > " + K + ".x ? 1.0 : rho <= " + K + ".y ? 0.0 : pow(clamp((rho - " + K + ".y) / (" + K + ".x - " + K + ".y), 0.0, 1.0), " + D + ".w);\n"; }
                }
                s += "la += att * " + C(b + 2) + ".rgb; float nl = dot(vn, l); ld += att * " + C(b) + ".rgb * max(nl, 0.0);\n";
                if (spec) s += "if (nl > 0.0) ls += att * " + C(b + 1) + ".rgb * pow(max(dot(vn, normalize(l + eye)), 0.0), " + C(kMat + 4) + ".x);\n";
                s += "}\n";
            }
            s += "oD0 = vec4(me.rgb + ma.rgb * (" + C(kAmb) + ".rgb + la) + md.rgb * ld, md.a);\n";
            if (spec) s += "{ vec4 ms = " + src(1, 2) + "; oD1 = vec4(ms.rgb * ls, ms.a); }\n";
        } else {
            s += "oD0 = " + (k.regs >> 3 & 1 ? V(3, "") : C(kAttr)) + ";\noD1 = " + (k.regs >> 4 & 1 ? V(4, "") : C(kAttr + 1)) + ";\n";
        }
        for (uint32_t t = 0; t < k.stages; t++) {
            uint32_t u = k.tex[t], set = u & 3, gen = u >> 4 & 7, count = u >> 8 & 7, size = u >> 12 & 7; std::string in = V(9 + int(set), "vec4(0,0,0,1)");
            if (k.pre || (!gen && !count)) { vi.w1[t] = size >= 3; s += F("oT%d = ", int(t)) + in + ";\n"; continue; }
            std::string c = gen == 1 ? "vec4(vn, 1.0)" : gen == 2 ? "vec4(vp, 1.0)" : gen >= 3 ? "vec4(reflect(normalize(vp), vn), 1.0)" : size == 1 ? "vec4(" + in + ".x, 1.0, 0.0, 0.0)" : size == 2 ? "vec4(" + in + ".xy, 1.0, 0.0)" : size == 3 ? "vec4(" + in + ".xyz, 1.0)" : in;
            if (!count) { vi.w1[t] = true; s += F("oT%d = ", int(t)) + c + ";\n"; continue; }
            const bool proj = u & 0x800; vi.w1[t] = proj || count >= 3; int last = int(std::min<uint32_t>(count, 4)) - 1, n = proj ? std::max(last + 1, 3) : count >= 3 ? 3 : 2;
            s += "{ vec4 tc = " + c + ";"; static const char* q = "xyzw"; s += F(" oT%d.xyz = vec3(", int(t));
            for (int i = 0; i < 3; i++) s += (i ? ", " : "") + (i < std::min(n, 3) ? "dot(tc, " + C(kTm + int(t) * 4 + i) + ")" : std::string("0.0"));
            s += ");"; if (proj) s += last < 3 ? F(" oT%d.w = oT%d.%c;", int(t), int(t), q[last]) : F(" oT%d.w = dot(tc, ", int(t)) + C(kTm + int(t) * 4 + 3) + ");"; s += " }\n";
        }
    }
};
static const Key& Of(const std::vector<uint32_t>& p) { return *reinterpret_cast<const Key*>(p.data()); }
gles::VsInfo Scan(const std::vector<uint32_t>& p) {
    gles::VsInfo v; Gen g{Of(p), v, false}; g.Run(); v.clip = !Of(p).pre;
    for (uint32_t i = 0; i < 192; i++) if (g.used[i]) { v.consts.push_back(uint8_t(i)); v.max_const = i + 1; }
    return v;
}
std::string Body(const std::vector<uint32_t>& p, const gles::VsInfo& vi, bool native) {
    gles::VsInfo v = vi; Gen g{Of(p), v, true}; g.Run(); std::string s = std::move(g.s);
    // o centro do pixel do Xbox fica na coordenada inteira: meio pixel a mais. Alvos com a linha 0 em cima: y invertido
    if (Of(p).pre) return s + F("oFog.x = oPos.z; { float w = oPos.w == 0.0 ? 1.0 : 1.0 / oPos.w; gl_Position = vec4((oPos.x + %s) * surf.x - 1.0, (oPos.y + %s) * surf.y - 1.0, oPos.z * 2.0 - 1.0, 1.0) * w; }\n", native ? "0.5" : "0.0", native ? "0.5" : "0.0");
    s += "oFog.x = abs(oPos.z);\n"; const char* h = native ? " + 0.5 * surf" : " + 0.0 * surf";
    return s + F("gl_Position = vec4(oPos.x%s.x * oPos.w, -oPos.y%s.y * oPos.w, 2.0 * oPos.z - oPos.w, oPos.w);\n", h, h);
}

// ---- thread do jogo
typedef float V4 __attribute__((vector_size(16)));
static void Mul(const float* a, const float* b, float* o) {  // o = a * b, linhas
    V4 r[4]; memcpy(r, b, 64); for (int i = 0; i < 4; i++) { V4 v = r[0] * a[i * 4] + r[1] * a[i * 4 + 1] + r[2] * a[i * 4 + 2] + r[3] * a[i * 4 + 3]; memcpy(o + i * 4, &v, 16); }
}
static void Cols(const float* m, std::array<float, 4>* o, int n) { for (int c = 0; c < n; c++) for (int r = 0; r < 4; r++) o[c][size_t(r)] = m[r * 4 + c]; }
static void Rgba(uint32_t v, float* o) { o[0] = (v >> 16 & 255) / 255.f; o[1] = (v >> 8 & 255) / 255.f; o[2] = (v & 255) / 255.f; o[3] = (v >> 24) / 255.f; }
struct Made { std::shared_ptr<gpu::VertexShader> vs; bool used[192] = {}; uint64_t groups = 0; };
static std::unordered_map<uint64_t, Made> g_made;

const std::shared_ptr<gpu::VertexShader>& Make(const gpu::State& s, Consts& c, uint64_t& groups) {
    using namespace gpu; FixedKey fk = MakeFixedKey(s); Key k{}; k.mark = kMark; k.pre = Pretransformed(s); const bool own = (s.vs_handle & 1) && s.vs;
    static uint32_t fvf_last = ~0u; static VertexShader fvf; if (!own && fvf_last != s.vs_handle) { fvf = {}; FvfInputs(s.vs_handle, fvf); fvf_last = s.vs_handle; }
    const VertexShader& L = own ? *s.vs : fvf; for (int r = 0; r < 16; r++) if (L.inputs[r].type && L.inputs[r].type != 2 && L.inputs[r].stream >= 0) k.regs |= 1u << r;
    while (k.stages < 4 && s.tss[k.stages][kTssColorOp] > 1) k.stages++;
    if (!k.pre) k.light = fk.light, k.types = fk.types; for (uint32_t t = 0; t < k.stages; t++) k.tex[t] = fk.tex[t]; for (int t = 0; t < 4; t++) if ((k.tex[t] >> 12 & 7) > 4) k.tex[t] = (k.tex[t] & 0xFFF) | 4u << 12;
    if (own) { uint64_t p = reinterpret_cast<uint64_t>(s.vs.get()); memcpy(k.layout, &p, 8); } else k.layout[0] = s.vs_handle;
    Made& m = g_made[Hash(&k, sizeof k)];
    if (!m.vs) {
        m.vs = std::make_shared<VertexShader>(); m.vs->handle = 1; m.vs->inputs = L.inputs; m.vs->stream_stride = L.stream_stride; m.vs->program.assign(reinterpret_cast<uint32_t*>(&k), reinterpret_cast<uint32_t*>(&k) + kWords);
        gles::VsInfo v = Scan(m.vs->program); for (uint8_t i : v.consts) m.used[i] = true, m.groups |= 1ull << (i / 4);
    }
    groups = m.groups; const bool* u = m.used; auto any = [&](int a, int n) { for (int i = 0; i < n; i++) if (u[a + i]) return true; return false; };
    if (!k.pre) {
        const float *W = s.transforms[256].data(), *V = s.transforms[2].data(), *P = s.transforms[3].data(); float wv[16], full[16]; Mul(W, V, wv); Mul(wv, P, full); Cols(full, &c[kWvp], 4);
        if (any(kWv, 3)) Cols(wv, &c[kWv], 3);
        if (any(kWvn, 3)) {
            float det = wv[0] * (wv[5] * wv[10] - wv[6] * wv[9]) - wv[1] * (wv[4] * wv[10] - wv[6] * wv[8]) + wv[2] * (wv[4] * wv[9] - wv[5] * wv[8]), id = det != 0 ? 1 / det : 0, n[16] = {};
            for (int r = 0; r < 3; r++) for (int q = 0; q < 3; q++) { int r1 = (r + 1) % 3, r2 = (r + 2) % 3, c1 = (q + 1) % 3, c2 = (q + 2) % 3; n[r * 4 + q] = (wv[r1 * 4 + c1] * wv[r2 * 4 + c2] - wv[r1 * 4 + c2] * wv[r2 * 4 + c1]) * id; }
            Cols(n, &c[kWvn], 3);
        }
        for (uint32_t t = 0; t < k.stages; t++) if (any(kTm + int(t) * 4, 4)) Cols(s.transforms[16 + t].data(), &c[kTm + t * 4], 4);
        if (k.light & 1) {
            memcpy(&c[kMat], s.material.data(), 64); c[kMat + 4] = {s.material[16], 0, 0, 0}; Rgba(s.rs[kRsAmbient], c[kAmb].data());
            for (int i = 0; i < 8; i++) if (uint32_t y = k.types >> i * 2 & 3) {
                float f[26]; memcpy(f, s.lights[size_t(i)].data(), sizeof f); auto* o = &c[kLt + i * 7]; memcpy(o, f + 1, 48);  // difusa, especular, ambiente
                const float *p = f + 13, *d = f + 16; for (int j = 0; j < 3; j++) { o[3][j] = p[0] * V[j] + p[1] * V[4 + j] + p[2] * V[8 + j] + V[12 + j]; o[4][j] = d[0] * V[j] + d[1] * V[4 + j] + d[2] * V[8 + j]; }
                float l = std::sqrt(o[4][0] * o[4][0] + o[4][1] * o[4][1] + o[4][2] * o[4][2]); if (l > 0) for (int j = 0; j < 3; j++) o[4][j] /= l;
                o[3][3] = f[19]; o[4][3] = f[20]; o[5] = {f[21], f[22], f[23], 0}; if (y == 2) o[6] = {std::cos(f[24] * 0.5f), std::cos(f[25] * 0.5f), 0, 0};
            }
        }
    }
    if (u[kAttr]) c[kAttr] = s.attr[3]; if (u[kAttr + 1]) c[kAttr + 1] = s.attr[4];
    return m.vs;
}
}

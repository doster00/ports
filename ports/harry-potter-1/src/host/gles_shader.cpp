// GLSL ES 3.00. Codificacao das instrucoes: a mesma leitura de gpu/shaders.cpp do XBERecomp (MIT, TGP482).
#include <cstdlib>
#include "gles_shader.h"
#include "fixo.h"
#include <cstdarg>
#include <cstdio>
#include <algorithm>
// HP_SCALE=100: um pixel nosso e um pixel do Xbox, cujo centro fica na coordenada inteira (meio pixel a mais, como o PixelOffset do XBERecomp)
static const bool g_native = [] { const char* e = getenv("HP_SCALE"); return !e || !*e || atoi(e) == 100; }();
namespace gles {
static std::string F(const char* f, ...) { char b[1024]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }
struct Tok { const uint32_t* t; uint32_t f(int s, int b, int l) const { return (t[s] >> b) & ((1u << l) - 1); } };
struct Opnd { uint32_t neg, sw[4], reg, mux; };  // mux 1 temporario, 2 entrada, 3 constante
static Opnd Rd(const Tok& k, int w) {
    if (w == 0) return {k.f(1, 8, 1), {k.f(1, 6, 2), k.f(1, 4, 2), k.f(1, 2, 2), k.f(1, 0, 2)}, k.f(2, 28, 4), k.f(2, 26, 2)};
    if (w == 1) return {k.f(2, 25, 1), {k.f(2, 23, 2), k.f(2, 21, 2), k.f(2, 19, 2), k.f(2, 17, 2)}, k.f(2, 13, 4), k.f(2, 11, 2)};
    Opnd c{k.f(2, 10, 1), {k.f(2, 8, 2), k.f(2, 6, 2), k.f(2, 4, 2), k.f(2, 2, 2)}, k.f(2, 0, 2) << 2 | k.f(3, 30, 2), k.f(3, 28, 2)};
    uint32_t ilu = k.f(1, 25, 3); if (ilu >= 2 && ilu <= 6) c.sw[1] = c.sw[2] = c.sw[3] = c.sw[0];
    return c;
}
static const char* kMask[16] = {"", "w", "z", "zw", "y", "yw", "yz", "yzw", "x", "xw", "xz", "xzw", "xy", "xyw", "xyz", "xyzw"};
static bool Uses(uint32_t mac, int w) {  // operandos que a MAC le
    switch (mac) { case 0: return false; case 1: case 13: return w == 0; case 3: return w != 1; case 4: return true; default: return w != 2; }
}
// o que cada instrucao faz com a cauda de viewport: 1 mul por c58, 2 mad com c59
static int Tail(const Tok& k) {
    uint32_t mac = k.f(1, 21, 4); if (mac != 2 && mac != 4) return 0;
    bool pos = (k.f(3, 11, 1) && (k.f(3, 3, 8) & 15) == 0 && k.f(3, 12, 4) == 14 && !k.f(3, 2, 1)) || (k.f(3, 24, 4) == 14 && k.f(3, 20, 4) == 12);
    if (!pos || k.f(3, 1, 1)) return 0;
    uint32_t c = k.f(1, 13, 8); Opnd a = Rd(k, 0), b = Rd(k, 1), d = Rd(k, 2);
    if (mac == 2 && c == 58 && ((a.mux == 1 && a.reg == 12 && b.mux == 3) || (b.mux == 1 && b.reg == 12 && a.mux == 3))) return 1;
    if (mac == 4 && c == 59 && a.mux == 1 && a.reg == 12 && d.mux == 3) return 2;
    return 0;
}
VsInfo Scan(const std::vector<uint32_t>& p) {
    if (fixo::Is(p)) return fixo::Scan(p);
    VsInfo v; int tail = 0; bool used[192] = {};
    for (size_t n = 0; n + 4 <= p.size(); n += 4) { Tok k{&p[n]}; tail |= Tail(k); if (k.f(3, 0, 1)) break; }
    v.clip = tail == 3;
    for (size_t n = 0; n + 4 <= p.size(); n += 4) {
        Tok k{&p[n]}; uint32_t mac = k.f(1, 21, 4), ilu = k.f(1, 25, 3);
        if (!(v.clip && Tail(k))) for (int w = 0; w < 3; w++) {
            if (!Uses(mac, w) && !(w == 2 && ilu)) continue;
            Opnd o = Rd(k, w);
            if (o.mux == 2) v.reads |= uint16_t(1u << k.f(1, 9, 4));
            if (o.mux == 3) { if (k.f(3, 1, 1)) v.relative = true; else used[std::min<uint32_t>(k.f(1, 13, 8), 191)] = true; }
        }
        uint32_t out = k.f(3, 3, 8) & 15; if (k.f(3, 11, 1) && out >= 9 && out <= 12 && (k.f(3, 12, 4) & 1)) v.w1[out - 9] = true;
        if (k.f(3, 0, 1)) break;
    }
    for (uint32_t i = 0; i < 192; i++) if (used[i]) { if (i == 59) v.offset = true; v.consts.push_back(uint8_t(i)); v.max_const = i + 1; }
    if (v.relative) v.max_const = 192;  // a paleta de ossos vai ate o fim da tabela (cortar em 128 deixava mangas e bracos sem matriz)
    return v;
}
static std::string Prec(std::string s) {  // diagnostico: HP_HIGHP=1 tira todo mediump
    static bool hp = getenv("HP_HIGHP") && atoi(getenv("HP_HIGHP")); if (hp) for (size_t i; (i = s.find("mediump")) != std::string::npos;) s.replace(i, 7, "highp"); return s;
}
uint32_t g_cb_vec = 1024;  // vec4 num bloco: o Mali do R36S so aceita 16 KB
static std::string Vertex0(const std::vector<uint32_t>& p, const VsInfo& vi, const Extra& x);
std::string Vertex(const std::vector<uint32_t>& p, const VsInfo& vi, const Extra& x) {
    std::string s = Vertex0(p, vi, x); if (!x.slots) return Prec(s);
    // c[i] passa a ler a faixa deste objeto no bloco
    size_t b = s.find("void main()"); std::string o = s.substr(0, b); for (size_t i = b; i < s.size(); i++) { bool id = i && (isalnum(uint8_t(s[i - 1])) || s[i - 1] == '_'); if (s[i] == 'c' && !id && i + 1 < s.size() && s[i + 1] == '[') { o += "cv[cb + "; i++; } else o += s[i]; } return Prec(o);
}
static std::string Vertex0(const std::vector<uint32_t>& p, const VsInfo& vi, const Extra& x) {
    std::string s = "#version 300 es\nprecision highp float; precision highp int;\n"; static bool inv = getenv("HP_INVAR") && atoi(getenv("HP_INVAR")); if (inv) s += "invariant gl_Position;\n";
    if (x.slots) s += F("layout(std140) uniform CB { vec4 cv[%u]; };\nuniform highp usampler2D tb;\nuniform vec4 surf; uniform vec4 fogp;\n", g_cb_vec);
    else s += F("uniform vec4 c[%u];\nuniform vec4 surf; uniform vec4 fogp;\n", std::max<uint32_t>(vi.relative ? vi.max_const : uint32_t(vi.consts.size()), 1u));
    for (int r = 0; r < 16; r++) if (vi.reads >> r & 1) s += F("layout(location=%d) in %s a%d;\n", r, x.decode[r] == 2 ? "highp uint" : x.decode[r] > 2 ? "highp uvec4" : "vec4", r);
    if (x.slots) s += F("layout(location=%d) in highp vec2 al;\n", x.slots - 1); else if (x.arr) s += F("layout(location=%d) in float al;\n", x.arr - 1);
    if (x.arr) s += "flat out mediump float ly;\n";
    s += "out mediump vec4 d0;\n"; if (x.spec) s += "out mediump vec4 d1;\n"; if (x.fog) s += "out mediump float fg;\n";
    for (int t = 0; t < 4; t++) s += F("out %s t%d;\n", vi.w1[t] ? "highp vec4" : "highp vec2", t);
    s += R"(vec4 rcp(float v) { return vec4(1.0 / v); }
vec4 rcc(float v) { float r = 1.0 / v; float m = clamp(abs(r), 5.42101e-20, 1.84467e+19); return vec4(r < 0.0 ? -m : m); }
vec4 rsq(float v) { return vec4(inversesqrt(max(abs(v), 1e-30))); }
vec4 iexp(float v) { float w = floor(v); return vec4(exp2(w), v - w, exp2(v), 1.0); }
vec4 ilog(float v) { float m = max(abs(v), 1e-30), l = log2(m), e = floor(l); return vec4(e, m / exp2(e), l, 1.0); }
vec4 lit(vec4 s) { float d = max(s.x, 0.0); return vec4(1.0, d, d > 0.0 ? exp2(clamp(s.w, -127.996, 127.996) * log2(max(s.y, 1e-30))) : 0.0, 1.0); }
void main() {
)";
    if (x.slots) s += F("int id = int(al.y); int cb = int(texelFetch(tb, ivec2(id & 255, id >> 8), 0).x) * %u;\n", std::max<uint32_t>(vi.relative ? vi.max_const : uint32_t(vi.consts.size()), 1u));
    for (int r = 0; r < 16; r++) if (vi.reads >> r & 1) {
        if (x.decode[r] == 1) s += F("vec4 v%d = a%d.bgra;\n", r, r);
        else if (x.decode[r] == 3) s += F("vec4 v%d = vec4(uintBitsToFloat(a%d.x | a%d.y << 8 | a%d.z << 16 | a%d.w << 24), 0.0, 0.0, 1.0);\n", r, r, r, r, r);
        else if (x.decode[r] == 4) s += F("highp uint u%d = a%d.x | a%d.y << 8 | a%d.z << 16 | a%d.w << 24; vec4 v%d = vec4(max(vec3(float(int(u%d << 21) >> 21), float(int(u%d << 10) >> 21), float(int(u%d) >> 22)) / vec3(1023.0, 1023.0, 511.0), -1.0), 1.0);\n", r, r, r, r, r, r, r, r, r);
        else if (x.decode[r] == 5) s += F("vec4 v%d = vec4(float(int(a%d.x << 16 | a%d.y << 24) >> 16), float(int(a%d.z << 16 | a%d.w << 24) >> 16), 0.0, 1.0);\n", r, r, r, r, r);
        else if (x.decode[r] == 6) s += F("vec4 v%d = vec4(uintBitsToFloat(a%d.x | a%d.y << 16), uintBitsToFloat(a%d.z | a%d.w << 16), 0.0, 1.0);\n", r, r, r, r, r);
        else if (x.decode[r] == 2) s += F("vec4 v%d = vec4(max(vec3(float(int(a%d << 21) >> 21), float(int(a%d << 10) >> 21), float(int(a%d) >> 22)) / vec3(1023.0, 1023.0, 511.0), -1.0), 1.0);\n", r, r, r, r);
        else s += F("vec4 v%d = a%d;\n", r, r);
    }
    s += "int a0 = 0; vec4 oPos = vec4(0,0,0,1), oD0 = vec4(0,0,0,1), oD1 = vec4(0), oB0 = oD0, oB1 = oD1, oFog = vec4(0), oPts = vec4(1), oT0 = vec4(0,0,0,1), oT1 = oT0, oT2 = oT0, oT3 = oT0;\n";
    for (int r = 0; r < 12; r++) s += F("vec4 R%d = vec4(0);\n", r);
    static const char* kOut[16] = {"oPos", "", "", "oD0", "oD1", "oFog", "oPts", "oB0", "oB1", "oT0", "oT1", "oT2", "oT3", "", "", ""};
    auto slot = [&](uint32_t c) { if (vi.relative) return int(c); auto it = std::find(vi.consts.begin(), vi.consts.end(), uint8_t(c)); return it == vi.consts.end() ? 0 : int(it - vi.consts.begin()); };
    const bool fixed = fixo::Is(p); if (fixed) s += fixo::Body(p, vi, g_native);
    for (size_t n = 0; !fixed && n + 4 <= p.size(); n += 4) {
        Tok k{&p[n]}; uint32_t mac = k.f(1, 21, 4), ilu = k.f(1, 25, 3); bool last = k.f(3, 0, 1);
        if (vi.clip && Tail(k)) mac = 0;
        auto src = [&](int w) {
            Opnd o = Rd(k, w); std::string b;
            if (o.mux == 1) b = o.reg == 12 ? "oPos" : F("R%u", o.reg);
            else if (o.mux == 2) b = F("v%u", k.f(1, 9, 4));
            else { uint32_t c = std::min<uint32_t>(k.f(1, 13, 8), 191); b = k.f(3, 1, 1) ? F("c[clamp(a0 + %u, 0, %u)]", c, vi.max_const - 1) : F("c[%d]", slot(c)); }
            const char* q = "xyzw"; std::string e = b + F(".%c%c%c%c", q[o.sw[0]], q[o.sw[1]], q[o.sw[2]], q[o.sw[3]]);
            return o.neg ? "(-" + e + ")" : e;
        };
        std::string a = Uses(mac, 0) ? src(0) : "", b = Uses(mac, 1) ? src(1) : "", c = (Uses(mac, 2) || ilu) ? src(2) : "", m, i;
        switch (mac) {
            case 1: case 13: m = a; break; case 2: m = a + " * " + b; break; case 3: m = a + " + " + c; break; case 4: m = a + " * " + b + " + " + c; break;
            case 5: m = "vec4(dot(" + a + ".xyz, " + b + ".xyz))"; break; case 6: m = "vec4(dot(vec4(" + a + ".xyz, 1.0), " + b + "))"; break;
            case 7: m = "vec4(dot(" + a + ", " + b + "))"; break; case 8: m = "vec4(1.0, " + a + ".y * " + b + ".y, " + a + ".z, " + b + ".w)"; break;
            case 9: m = "min(" + a + ", " + b + ")"; break; case 10: m = "max(" + a + ", " + b + ")"; break;
            case 11: m = "vec4(lessThan(" + a + ", " + b + "))"; break; case 12: m = "vec4(greaterThanEqual(" + a + ", " + b + "))"; break;
        }
        switch (ilu) { case 1: i = c; break; case 2: i = "rcp(" + c + ".x)"; break; case 3: i = "rcc(" + c + ".x)"; break; case 4: i = "rsq(" + c + ".x)"; break;
            case 5: i = "iexp(" + c + ".x)"; break; case 6: i = "ilog(" + c + ".x)"; break; case 7: i = "lit(" + c + ")"; break; }
        if (mac || ilu) {
            s += "{ "; if (mac) s += "vec4 m = " + m + "; "; if (ilu) s += "vec4 i = " + i + "; ";
            uint32_t r = k.f(3, 20, 4), om = k.f(3, 12, 4); auto dst = [](uint32_t q) { return q == 12 ? std::string("oPos") : F("R%u", q); };
            uint32_t real = k.f(1, 21, 4);  // a cauda removida ainda ocupa a MAC: a ILU escreve em R1
            if (mac == 13) s += "a0 = int(floor(m.x + 1e-3)); ";
            else if (mac) { uint32_t w = (ilu && r == 1) ? 0 : k.f(3, 24, 4); if (w && r <= 12) s += dst(r) + "." + kMask[w] + " = m." + kMask[w] + "; "; }
            if (ilu) { uint32_t w = k.f(3, 16, 4), q = real ? 1 : r; if (w && q <= 12) s += dst(q) + "." + kMask[w] + " = i." + kMask[w] + "; "; }
            bool ui = k.f(3, 2, 1);
            if (om && k.f(3, 11, 1) && (ui ? ilu != 0 : mac && mac != 13)) {
                uint32_t o = k.f(3, 3, 8) & 15; static const char* lanes[5] = {"", "x", "xy", "xyz", "xyzw"};
                const char* w = o == 5 ? lanes[__builtin_popcount(om)] : kMask[om];
                if (kOut[o][0]) s += F("%s.%s = %s.%s; ", kOut[o], w, ui ? "i" : "m", w);
            }
            s += "}\n";
        }
        if (last) break;
    }
    // os alvos ficam com a linha 0 em cima, como no console: y invertido
    if (fixed) ; else if (vi.clip) s += "gl_Position = vec4(oPos.x, -oPos.y, 2.0 * oPos.z - oPos.w, oPos.w);\n";
    else s += std::string("const float off = ") + (g_native ? (vi.offset ? "-0.5" : "0.03125") : (vi.offset ? "0.0" : "0.53125")) + ";\n" + "float w = oPos.w == 0.0 ? 1.0 : oPos.w; gl_Position = vec4((oPos.x - off) * surf.x - 1.0, (oPos.y - off) * surf.y - 1.0, oPos.z * surf.z * 2.0 - 1.0, 1.0) * w;\n";
    s += "d0 = clamp(oD0, 0.0, 1.0);\n"; if (x.spec) s += "d1 = clamp(oD1, 0.0, 1.0);\n";
    if (x.fog) s += x.fog == 1 ? "fg = clamp(oFog.x * fogp.x + fogp.y, 0.0, 1.0);\n" : x.fog == 2 ? "fg = exp(-oFog.x * fogp.x);\n" : "fg = oFog.x * fogp.x; fg = exp(-fg * fg);\n";
    for (int t = 0; t < 4; t++) s += F("t%d = oT%d%s;\n", t, t, vi.w1[t] ? "" : ".xy");
    if (x.arr) s += x.slots ? "ly = al.x;\n" : "ly = al;\n";
    return s + "}\n";
}

// combinadores
struct Ps {
    const gpu::PixelKey& k; int stage = 0; std::string e, f; bool csum = false, iv1 = false, ir0 = false; std::string code;
    std::string Var(uint32_t r) {
        uint32_t fl = k.count >> 8;
        switch (r) {
            case 0: return ""; case 1: return F("pc[%d]", stage == 8 ? 16 : (fl & 0x10) ? stage * 2 : 0); case 2: return F("pc[%d]", stage == 8 ? 17 : (fl & 0x100) ? stage * 2 + 1 : 1);
            case 3: return "fogin"; case 4: return "v0"; case 5: return "v1"; case 8: return "x0"; case 9: return "x1"; case 10: return "x2"; case 11: return "x3"; case 12: return "r0"; case 13: return "r1";
            case 14: { std::string v = std::string("vec4(") + (iv1 ? "(1.0 - v1.rgb)" : "v1.rgb") + " + " + (ir0 ? "(1.0 - r0.rgb)" : "r0.rgb") + ", 0.0)"; return csum ? "clamp(" + v + ", 0.0, 1.0)" : v; }
            case 15: return "vec4(" + e + " * " + f + ", 0.0)";
        }
        return "";
    }
    // "" quer dizer zero
    std::string In(uint32_t v, bool al) {
        uint32_t mod = v & 0xE0; std::string r = Var(v & 15); const char* T = al ? "0.0" : "vec3(0.0)"; const char* O = al ? "1.0" : "vec3(1.0)";
        if (r.empty()) { switch (mod) { case 0x20: case 0x60: return O; case 0x40: return al ? "-1.0" : "vec3(-1.0)"; case 0x80: return al ? "-0.5" : "vec3(-0.5)"; case 0xA0: return al ? "0.5" : "vec3(0.5)"; } return ""; }
        r += al ? ((v & 16) ? ".a" : ".b") : ((v & 16) ? ".aaa" : ".rgb");
        switch (mod) { case 0: return "max(" + r + ", " + T + ")"; case 0x20: return "(1.0 - clamp(" + r + ", 0.0, 1.0))"; case 0x40: return "(2.0 * max(" + r + ", " + T + ") - 1.0)"; case 0x60: return "(1.0 - 2.0 * max(" + r + ", " + T + "))";
            case 0x80: return "(max(" + r + ", " + T + ") - 0.5)"; case 0xA0: return "(0.5 - max(" + r + ", " + T + "))"; case 0xC0: return r; default: return "(-" + r + ")"; }
    }
    static std::string Map(const std::string& v, uint32_t m) { switch (m) { case 8: return "(" + v + " - 0.5)"; case 0x10: return "(" + v + " * 2.0)"; case 0x18: return "((" + v + " - 0.5) * 2.0)"; case 0x20: return "(" + v + " * 4.0)"; case 0x30: return "(" + v + " * 0.5)"; } return v; }
    static const char* Dst(uint32_t r) { switch (r) { case 4: return "v0"; case 5: return "v1"; case 8: return "x0"; case 9: return "x1"; case 10: return "x2"; case 11: return "x3"; case 12: return "r0"; case 13: return "r1"; } return nullptr; }
    std::string Stage(uint32_t in, uint32_t out, bool al) {
        std::string D = In(in & 0xFF, al), C = In(in >> 8 & 0xFF, al), B = In(in >> 16 & 0xFF, al), A = In(in >> 24, al);
        const char* T = al ? "float" : "vec3"; const char* Z = al ? "0.0" : "vec3(0.0)"; const char* n = al ? "a" : "c"; const char* m = al ? "a" : "rgb";
        uint32_t fl = out >> 12, map = fl & 0x38;
        auto mul = [&](const std::string& a, const std::string& b, bool dot) { if (a.empty() || b.empty()) return std::string(Z); if (dot) return al ? a + " * " + b : "vec3(dot(" + a + ", " + b + "))"; return a + " * " + b; };
        std::string ab = mul(A, B, fl & 2), cd = mul(C, D, fl & 1), post; const char* d0 = Dst(out >> 4 & 15); const char* d1 = Dst(out & 15); const char* d2 = Dst(out >> 8 & 15);
        if (d0) { code += F("%s ab%s = clamp(%s, -1.0, 1.0);\n", T, n, Map("(" + ab + ")", map).c_str()); post += F("%s.%s = ab%s;\n", d0, m, n); if (!al && (fl & 0x80)) post += F("%s.a = abc.b;\n", d0); }
        if (d1) { code += F("%s cd%s = clamp(%s, -1.0, 1.0);\n", T, n, Map("(" + cd + ")", map).c_str()); post += F("%s.%s = cd%s;\n", d1, m, n); if (!al && (fl & 0x40)) post += F("%s.a = cdc.b;\n", d1); }
        if (d2) { std::string sum = (fl & 4) ? "(r0.a >= 0.5 ? " + cd + " : " + ab + ")" : "(" + ab + " + " + cd + ")"; code += F("%s ms%s = clamp(%s, -1.0, 1.0);\n", T, n, Map(sum, map).c_str()); post += F("%s.%s = ms%s;\n", d2, m, n); }
        return post;
    }
};
static std::string Arg(uint32_t a, int st, bool al) {
    std::string v; switch (a & 15) { case 0: v = "v0"; break; case 2: v = F("x%d", st); break; case 3: v = "tfactor"; break; case 4: v = "v1"; break; case 5: v = "tmp"; break; default: v = "cur"; }
    if (a & 0x20) v += ".aaaa"; if (a & 0x10) v = "(1.0 - " + v + ")"; return v + (al ? ".a" : ".rgb");
}
static std::string Op(uint32_t op, const std::string& a, const std::string& b, const std::string& z, int st, bool al) {
    std::string aa = a.substr(0, a.rfind('.')) + ".a";
    switch (op) {
        case 2: return a; case 3: return b; case 4: return a + " * " + b; case 5: return a + " * " + b + " * 2.0"; case 6: return a + " * " + b + " * 4.0"; case 7: return a + " + " + b;
        case 8: return a + " + " + b + " - 0.5"; case 9: return "(" + a + " + " + b + " - 0.5) * 2.0"; case 10: return a + " - " + b; case 11: return a + " + " + b + " * (1.0 - " + a + ")";
        case 12: return "mix(" + b + ", " + a + ", v0.a)"; case 13: return "mix(" + b + ", " + a + ", cur.a)"; case 14: return F("mix(%s, %s, x%d.a)", b.c_str(), a.c_str(), st); case 15: return "mix(" + b + ", " + a + ", tfactor.a)";
        case 16: return F("%s + %s * (1.0 - x%d.a)", a.c_str(), b.c_str(), st); case 18: return al ? a : a + " + " + b + " * " + aa; case 19: return al ? a : a + " * " + b + " + " + aa;
        case 20: return al ? a : a + " + " + b + " * (1.0 - " + aa + ")"; case 21: return al ? a : "(1.0 - " + a + ") * " + b + " + " + aa;
        case 23: return z + " + " + a + " * " + b; case 24: return "mix(" + b + ", " + a + ", " + z + ")"; default: return al ? "cur.a" : "cur.rgb";
    }
}
static std::string Pixel0(const gpu::PixelKey& k, const VsInfo& vi, const Extra& x);
std::string Pixel(const gpu::PixelKey& k, const VsInfo& vi, const Extra& x) { return Prec(Pixel0(k, vi, x)); }
static std::string Pixel0(const gpu::PixelKey& k, const VsInfo& vi, const Extra& x) {
    std::string s = "#version 300 es\nprecision mediump float;\n";
    for (int i = 0; i < 4; i++) if (k.tex[i].kind) s += F("uniform %s s%d;\n", k.tex[i].kind == gpu::kTexCube ? "samplerCube" : !i && x.arr ? "highp sampler2DArray" : "sampler2D", i);
    if (x.arr) s += "flat in mediump float ly;\n";
    s += "uniform highp vec4 ts[4]; uniform vec4 fogc; uniform vec4 tfactor; uniform float aref;\nin vec4 d0;\n";
    if (k.programmable) s += "uniform vec4 pc[18];\n"; if (x.spec) s += "in vec4 d1;\n"; if (x.fog) s += "in float fg;\n";
    for (int t = 0; t < 4; t++) s += F("in highp %s t%d;\n", vi.w1[t] ? "vec4" : "vec2", t);
    s += "out vec4 o;\nvoid main() {\nvec4 v0 = d0;\n"; s += x.spec ? "vec4 v1 = d1;\n" : "vec4 v1 = vec4(0,0,0,1);\n"; s += x.fog ? "vec4 fogin = vec4(fogc.rgb, fg);\n" : "vec4 fogin = vec4(0,0,0,1);\n";
    auto fetch = [&](int i) {
        const auto& t = k.tex[i]; if (!t.kind) return std::string("vec4(1.0)");
        if (t.kind == gpu::kTexCube) return F("texture(s%d, vec3(t%d.xy, %s))", i, i, vi.w1[i] ? F("t%d.z", i).c_str() : "1.0");
        if (!i && x.arr) return vi.w1[0] ? std::string("texture(s0, vec3(t0.xy / t0.w, ly))") : std::string("texture(s0, vec3(t0, ly))");
        std::string sc = t.rect ? F(" * ts[%d].xy", i) : ""; if (vi.w1[i]) return F("texture(s%d, t%d.xy / t%d.w%s)", i, i, i, sc.c_str());
        return F("texture(s%d, t%d%s)", i, i, sc.c_str());
    };
    if (k.programmable) {
        for (int i = 0; i < 4; i++) { uint32_t m = k.tex_modes >> (i * 5) & 31; s += F("vec4 x%d = %s;\n", i, m >= 1 && m <= 3 && k.tex[i].kind ? fetch(i).c_str() : "vec4(0,0,0,1)"); }
        s += F("vec4 r0 = vec4(0.0, 0.0, 0.0, %s), r1 = vec4(0.0);\n", (k.tex_modes & 31) ? "x0.a" : "1.0");
        Ps p{k}; uint32_t n = std::min<uint32_t>(k.count & 0xFF, 8);
        for (uint32_t i = 0; i < n; i++) { p.stage = int(i); p.code += "{\n"; std::string a = p.Stage(k.rgb_in[i], k.rgb_out[i], false), b = p.Stage(k.a_in[i], k.a_out[i], true); p.code += a + b + "}\n"; }
        s += p.code;
        if (k.final_abcd || k.final_efg) {
            p.stage = 8; uint32_t fl = k.final_efg & 0xFF; p.csum = fl & 0x80; p.iv1 = fl & 0x40; p.ir0 = fl & 0x20;
            auto Z = [&](uint32_t v, bool al) { std::string r = p.In(v & 0xFF, al); return r.empty() ? std::string(al ? "0.0" : "vec3(0.0)") : r; };
            p.e = Z(k.final_efg >> 24, false); p.f = Z(k.final_efg >> 16, false);
            s += "o.rgb = " + Z(k.final_abcd, false) + " + mix(" + Z(k.final_abcd >> 8, false) + ", " + Z(k.final_abcd >> 16, false) + ", " + Z(k.final_abcd >> 24, false) + ");\no.a = " + Z(k.final_efg >> 8, true) + ";\n";
        } else s += x.fog ? "o = vec4(mix(fogin.rgb, clamp(r0.rgb, 0.0, 1.0), fogin.a), clamp(r0.a, 0.0, 1.0));\n" : "o = clamp(r0, 0.0, 1.0);\n";
    } else {
        s += "vec4 cur = v0, tmp = vec4(0.0);\n";
        for (int i = 0; i < 4 && k.ff[i][0] > 1; i++) {
            const uint32_t* f = k.ff[i]; s += F("vec4 x%d = %s;\n", i, fetch(i).c_str());
            std::string rgb = Op(f[0], Arg(f[1], i, false), Arg(f[2], i, false), Arg(f[3], i, false), i, false), a = f[4] <= 1 ? "cur.a" : Op(f[4], Arg(f[5], i, true), Arg(f[6], i, true), Arg(f[7], i, true), i, true);
            s += F("%s = clamp(vec4(%s, %s), 0.0, 1.0);\n", f[8] == 5 ? "tmp" : "cur", rgb.c_str(), a.c_str());
        }
        if (x.spec) s += "cur.rgb = min(cur.rgb + v1.rgb, 1.0);\n";
        s += x.fog ? "o = vec4(mix(fogin.rgb, cur.rgb, fogin.a), cur.a);\n" : "o = cur;\n";
    }
    static const char* cmp[8] = {"true", "o.a >= aref", "abs(o.a - aref) > 0.002", "o.a > aref", "o.a <= aref", "abs(o.a - aref) <= 0.002", "o.a < aref", ""};
    if (x.atfunc < 7) s += F("if (%s) discard;\n", cmp[x.atfunc]);
    return s + "}\n";
}
}

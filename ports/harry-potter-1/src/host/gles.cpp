// Backend OpenGL ES 3 do port. A thread do jogo grava comandos compactos num anel de quadros; a thread "render" os executa.
// Os 64 MB de RAM do console tem um espelho num buffer da GPU: a geometria do jogo e estatica e fica la, so as paginas
// que mudam sobem. Tiras seguidas com o mesmo estado viram um desenho so (reinicio de primitiva).
#include "gles.h"
#include <GLES3/gl3.h>
#include <SDL2/SDL.h>
#include <pthread.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <deque>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include "app/app.h"
#include "core/log.h"
#include "gles_shader.h"
#include "visib.h"
#include "relay.h"
#include "gpu/backend.h"
#include "gpu/shaders.h"
#include "gpu/texture.h"
#include "gpu/vertex.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

#define GLF(X) X(ActiveTexture) X(GenQueries) X(BeginQuery) X(EndQuery) X(GetQueryObjectuiv) X(TexSubImage2D) X(GetUniformBlockIndex) X(UniformBlockBinding) X(BindBufferBase) X(BindBufferRange) X(WaitSync) X(AttachShader) X(BindBuffer) X(BindFramebuffer) X(BindSampler) X(BindTexture) X(BindVertexArray) X(BlendColor) X(BlendEquation) X(BlendFunc) \
 X(TexImage3D) X(TexSubImage3D) X(BufferData) X(BufferSubData) X(CheckFramebufferStatus) X(Clear) X(ClearColor) X(ClearDepthf) X(ClearStencil) X(ClientWaitSync) X(ColorMask) X(CompileShader) X(CreateProgram) X(CreateShader) X(CullFace) \
 X(DeleteSync) X(DeleteTextures) X(DepthFunc) X(DepthMask) X(DepthRangef) X(Disable) X(DisableVertexAttribArray) X(DrawArrays) X(DrawElements) X(DrawRangeElements) X(Enable) X(EnableVertexAttribArray) X(FenceSync) \
 X(Finish) X(Flush) X(FramebufferTexture2D) X(FramebufferRenderbuffer) X(FrontFace) X(GenBuffers) X(GenFramebuffers) X(GenRenderbuffers) X(GenSamplers) X(GenTextures) X(GenVertexArrays) X(GetError) X(GetIntegerv) \
 X(GetProgramInfoLog) X(GetProgramiv) X(GetShaderInfoLog) X(GetShaderiv) X(GetString) X(GetUniformLocation) X(InvalidateFramebuffer) X(LinkProgram) X(MapBufferRange) X(UnmapBuffer) X(PixelStorei) X(PolygonOffset) X(ReadPixels) \
 X(BindRenderbuffer) X(RenderbufferStorage) X(SamplerParameteri) X(SamplerParameterfv) X(Scissor) X(ShaderSource) X(TexImage2D) X(TexParameteri) X(Uniform1i) X(Uniform1f) X(Uniform4f) X(Uniform4fv) X(UseProgram) X(ProgramBinary) X(GetProgramBinary) X(ProgramParameteri) X(DeleteProgram) \
 X(VertexAttribIPointer) X(VertexAttribPointer) X(VertexAttrib4f) X(Viewport) X(DeleteFramebuffers) X(StencilFunc) X(StencilMask) X(StencilOp)
#define X(n) static decltype(&gl##n) p##n;
GLF(X)
#undef X

namespace app { bool StreamRing(uint32_t data); bool Skinned(uint32_t data); void SetOutput(int w, int h); bool Film(); extern int g_mute_depth; extern char g_block[200]; extern int g_mute_class; extern uint32_t g_fade; void MuteTick(); } namespace input { extern std::atomic<bool> g_playing; }  // hooks.cpp
namespace gles {
using Clock = std::chrono::steady_clock;
static uint64_t Ns(Clock::time_point t) { return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - t).count()); }
static int Env(const char* n, int d) { const char* v = getenv(n); return v && *v ? atoi(v) : d; }
using gpu::State;
static void Color(uint32_t c, float* o) { o[0] = (c >> 16 & 255) / 255.f; o[1] = (c >> 8 & 255) / 255.f; o[2] = (c & 255) / 255.f; o[3] = (c >> 24) / 255.f; }
constexpr uint32_t kRam = 64u << 20, kPage = 4096, kPages = kRam / kPage;
constexpr int kFrames = 3;
constexpr uint32_t kIdxRing = 1u << 20 /* indices por quadro */, kDynRing = 4u << 20 /* bytes por quadro; rua cheia de gente passa de 1 MB */;
constexpr uint32_t kCmdBytes = 6u << 20;
static std::atomic<bool> g_quit{false};
// HP_PROF=1: tempo da thread de desenho por tipo de chamada e motivos de quebra da fusao
static uint64_t Tick() {
#ifdef __aarch64__
    uint64_t v; asm volatile("mrs %0, cntvct_el0" : "=r"(v)); return v;
#else
    return __builtin_ia32_rdtsc();
#endif
}
// quem nasce da thread do jogo herda o nucleo dela; desenho e som vao para os outros
void OffGuestCore() { static int core = Env("HP_CORE", 3); int n = int(sysconf(_SC_NPROCESSORS_ONLN)); cpu_set_t c; CPU_ZERO(&c); for (int i = 0; i < n; i++) if (i != core || n < 2) CPU_SET(i, &c); pthread_setaffinity_np(pthread_self(), sizeof c, &c); }
static uint64_t g_nl, g_ni; static uint32_t g_segs; static bool g_prof; enum { kPBuf, kPFbo, kPUni, kPTex, kPRas, kPAttr, kPDraw, kPClear, kPUp, kPPres, kPN }; static uint64_t g_pt[kPN]; static uint32_t g_brk[16], g_why[24], g_ops[16], g_bd[16];
extern std::atomic<uint64_t> g_relay_wait_ns, g_relay_idle_ns;
static std::atomic<uint64_t> g_w[4];  // esperas: GPU do quadro velho, falta de quadro, troca de imagem, jogo esperando o desenho
struct Lap { uint64_t t; Lap() : t(g_prof ? Tick() : 0) {} void At(int k) { if (g_prof) { uint64_t n = Tick(); g_pt[k] += n - t; t = n; } } };
bool Quit() { return g_quit; }

// ---- comandos
enum Op : uint16_t { kDraw, kClear, kTexUp, kTexFree, kFinish, kPresent, kEnd };
struct Hdr { uint16_t op; uint16_t extra; uint32_t size; };
struct Attr { uint8_t reg, fmt, dyn, stride; uint32_t at; };  // dyn: 0 espelho, 1 anel do quadro, 2 arena
//  // at: deslocamento no espelho ou no anel do quadro
struct RtRef { uint32_t color, depth; uint16_t w, h; uint8_t cfmt, dfmt, pad[2]; };
struct Raster {
    uint16_t src, dst, op, zfunc; uint8_t blend, zen, zwrite, cull, cw, mode; uint8_t bias, pad;  // cull 0 nada, 1 CW, 2 CCW
    int16_t vx, vy, vw, vh; float zmin, zmax; int16_t sx, sy, sw, sh;
};
struct DrawCmd {
    Hdr h; uint32_t pipe; uint32_t idx, count, nref, refs; uint32_t tex[4]; uint32_t samp[4]; float ts[4][2]; float fogc[4], tf[4]; float aref; float surf[3], fogp[2];
    RtRef rt; Raster r; uint8_t nattr, nconst, rtex, big /* indices de 32 bits, vertices da arena */; uint8_t lreg, slots; uint16_t layer; uint32_t cb; uint32_t query /* quadro << 16 | teste */; Attr attr[10];
    // seguem nconst vec4 e, com combinadores, 18 vec4
};
struct ClearCmd { Hdr h; RtRef rt; int16_t x, y, w, h2; uint32_t flags; float c[4]; float z; uint32_t st; };
// textura no arranjo "arr" (classe: bit 0 alfa, bit 1 256x256 em vez de 128x128), camada "layer"; arr 0 = textura propria
constexpr uint32_t kTab = 256 * 160; static uint32_t kCbMax = 16384;  // bytes de constantes ao alcance de um lote
struct Ref { uint32_t first, nverts, ioff, icount; };  // pedaco num lote: vertices na arena e indices prontos
struct ArrRef { uint16_t arr = 0, layer = 0; };
constexpr uint32_t kArrTex = 0x80000000u, kArena = 40u << 20, kIdx32 = 1u << 19, kIdxPool = 6u << 20;
static int ClassSide(int c) { return c & 2 ? 256 : 128; }
// forma da classe (bits 2 e 3): 0 quadrada, 1 deitada 2:1, 2 em pe 1:2. Esticar para o quadrado borra o eixo menor, porque a GPU escolhe o nivel pelo maior
static int ClassW(int c) { return ClassSide(c) >> (c >> 2 == 2); }
static int ClassH(int c) { return ClassSide(c) >> (c >> 2 == 1); }
static int ClassLayers(int c) { c &= 3; return c == 0 ? 64 : c == 1 ? 32 : 16; }
static int ClassLevels(int c) { return c & 2 ? 7 : 6; }
struct TexCmd { Hdr h; uint32_t id; gpu::TextureDesc d; uint32_t bytes; uint8_t* raw; uint32_t* pal; ArrRef a; uint8_t cls, wrap; };
struct PresentCmd { Hdr h; uint32_t data, tag; uint16_t w, ht; uint8_t* raw; };
struct Frame {
    std::vector<uint8_t> cb; uint32_t cb_n = 0, tab_n = 0; std::vector<uint8_t> tab = std::vector<uint8_t>(kTab);  // constantes dos lotes fundidos e a faixa de cada pedaco
    std::unique_ptr<uint8_t[]> bytes{new uint8_t[kCmdBytes]};
    std::atomic<uint32_t> written{0};
    std::unique_ptr<uint16_t[]> idx; std::unique_ptr<uint32_t[]> idx32; uint32_t idx32_n = 0; std::unique_ptr<uint8_t[]> dyn; std::atomic<uint32_t> idx_n{0}, dyn_n{0};
};

struct Pipe { std::vector<float> sent; bool seq = false;  // sent: uniformes que o programa ja tem; seq: c[1] vem logo depois de c[0]
    // um programa GL: fixado pela thread do jogo, compilado pela de desenho
    std::shared_ptr<gpu::VertexShader> vs; VsInfo vi; Extra x; gpu::PixelKey pk;
    GLuint prog = 0; GLint fogp = -1, c = -1, surf = -1, ts = -1, fogc = -1, tf = -1, aref = -1, pc = -1; bool tried = false; std::atomic<bool> linked{false}; std::atomic<GLuint> made{0};
};

static GLuint Shader(GLenum t, const std::string& s) {
    GLuint h = pCreateShader(t); const char* p = s.c_str(); pShaderSource(h, 1, &p, nullptr); pCompileShader(h); GLint ok = 0; pGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok) { char l[2000] = {}; pGetShaderInfoLog(h, sizeof l, nullptr, l); LOGE("glsl: %s\n%s", l, s.c_str()); }
    return h;
}
// Programas prontos em disco (HP_SHCACHE): hash do texto -> binario do driver. Outro driver recusa o binario e o programa e compilado de novo.
struct Cached { GLenum fmt; std::vector<uint8_t> b; };
static std::unordered_map<uint64_t, Cached> g_prog_cache; static FILE* g_prog_file; static uint32_t g_linked, g_link_us, g_link_max, g_from_cache;
static void LoadPrograms() {
    const char* n = getenv("HP_SHCACHE"); if (!n || !*n) return; GLint k = 0; pGetIntegerv(0x87FE /*NUM_PROGRAM_BINARY_FORMATS*/, &k); if (k < 1) return;
    std::string id = std::string("fablesh1 ") + reinterpret_cast<const char*>(pGetString(GL_VERSION)) + reinterpret_cast<const char*>(pGetString(GL_RENDERER)); id.resize(160, ' ');
    bool ok = false; long good = 0;
    if (FILE* f = fopen(n, "rb")) { std::string h(160, 0); if (fread(h.data(), 1, 160, f) == 160 && h == id) { ok = true; good = 160; struct { uint64_t k; uint32_t fmt, len; } r; while (fread(&r, 16, 1, f) == 1 && r.len < (4u << 20)) { std::vector<uint8_t> b(r.len); if (fread(b.data(), 1, r.len, f) != r.len) break; good = ftell(f); g_prog_cache[r.k] = {r.fmt, std::move(b)}; } } fclose(f); }
    if (ok && truncate(n, good)) ok = false; g_prog_file = fopen(n, ok ? "ab" : "wb"); if (g_prog_file && !ok) { fwrite(id.data(), 1, 160, g_prog_file); fflush(g_prog_file); }
    LOGR("gles: %zu programas no cache", g_prog_cache.size());
}
static uint64_t LinkKey(const std::string& v, const std::string& f) { return gpu::Hash(v.data(), v.size()) * 31 ^ gpu::Hash(f.data(), f.size()); }
static GLuint Link(const std::string& v, const std::string& f) {
    uint64_t key = LinkKey(v, f); GLint ok = 0; GLuint p = pCreateProgram();
    if (auto it = g_prog_cache.find(key); it != g_prog_cache.end()) { pProgramBinary(p, it->second.fmt, it->second.b.data(), GLsizei(it->second.b.size())); pGetProgramiv(p, GL_LINK_STATUS, &ok); if (ok) { g_from_cache++; return p; } while (pGetError()) {} pDeleteProgram(p); p = pCreateProgram(); }
    if (g_prog_file) pProgramParameteri(p, 0x8257 /*BINARY_RETRIEVABLE_HINT*/, 1);
    pAttachShader(p, Shader(GL_VERTEX_SHADER, v)); pAttachShader(p, Shader(GL_FRAGMENT_SHADER, f)); pLinkProgram(p); pGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char l[2000] = {}; pGetProgramInfoLog(p, sizeof l, nullptr, l); LOGE("glsl link: %s", l); return 0; }
    static std::mutex wm; std::lock_guard wl(wm); if (g_prog_file) { GLint n = 0; pGetProgramiv(p, 0x8741 /*PROGRAM_BINARY_LENGTH*/, &n); if (n > 0) { std::vector<uint8_t> b(static_cast<size_t>(n)); GLenum fmt = 0; GLsizei got = 0; pGetProgramBinary(p, n, &got, &fmt, b.data()); struct { uint64_t k; uint32_t fmt, len; } r{key, fmt, uint32_t(got)}; if (got > 0) { fwrite(&r, 16, 1, g_prog_file); fwrite(b.data(), 1, size_t(got), g_prog_file); fflush(g_prog_file); } } }
    return p;
}

std::atomic<bool> g_fps{false}, g_bars{false};  // g_bars: faixas pretas na imagem (so nas rodadas de medida, HP_PAD=auto)
std::atomic<uint32_t> g_paces{0};

class Gl final : public gpu::Backend {
public:
    bool Init(uint32_t w, uint32_t h) override {
        gw_ = w; gh_ = h;
        std::thread([this] { Run(); }).detach();
        std::unique_lock l(m_); cv_.wait(l, [&] { return ready_ != 0; });
        return ready_ > 0;
    }

    // ---------------------------------------------------------------- thread do jogo
    void Clear(const State& s, uint32_t count, const uint8_t* rects, uint32_t flags, uint32_t color, float z, uint32_t st) override {
        if (gpu::g_skip) return;
        Segment();
        auto one = [&](int x0, int y0, int x1, int y1) {
            ClearCmd* c = Put<ClearCmd>(kClear); if (!c) return;
            c->rt = Target(s); c->x = int16_t(x0); c->y = int16_t(y0); c->w = int16_t(x1 - x0); c->h2 = int16_t(y1 - y0); c->flags = flags;
            c->c[0] = (color >> 16 & 255) / 255.f; c->c[1] = (color >> 8 & 255) / 255.f; c->c[2] = (color & 255) / 255.f; c->c[3] = (color >> 24) / 255.f; c->z = z; c->st = st; Commit();
        };
        const auto& v = s.viewport; int vx = int(v.x), vy = int(v.y), vx1 = int(v.x + v.w), vy1 = int(v.y + v.h);
        if (!count || !rects) one(vx, vy, vx1, vy1);
        else for (uint32_t i = 0; i < count; i++) { int32_t r[4]; memcpy(r, rects + i * 16, 16); one(std::max(r[0], vx), std::max(r[1], vy), std::min(r[2], vx1), std::min(r[3], vy1)); }
    }

    static constexpr uint16_t kS[12] = {gpu::kMAlphaTestEnable >> 2, gpu::kMAlphaFunc >> 2, gpu::kMAlphaRef >> 2, gpu::kMBlendEnable >> 2, gpu::kMSrcBlend >> 2, gpu::kMDestBlend >> 2, gpu::kMBlendOp >> 2, gpu::kMZFunc >> 2, gpu::kMZWriteEnable >> 2, gpu::kMColorWriteEnable >> 2, gpu::kMSolidOffsetEnable >> 2, gpu::kMDepthOffset >> 2};
    static constexpr uint16_t kR[11] = {gpu::kRsFogEnable, gpu::kRsFogColor, gpu::kRsZEnable, gpu::kRsCullMode, gpu::kRsTextureFactor, gpu::kRsSpecularEnable, gpu::kRsPsTextureModes, gpu::kRsFogTableMode, gpu::kRsFogStart, gpu::kRsFogEnd, gpu::kRsFogDensity};
    // live_ guarda a parte de estado do ultimo desenho; o que muda sempre (textura 0, vertices) entra a cada um
    bool SameState(const State& s) const {
        const Key& k = live_; if (k.vs != s.vs.get() || raw_ps_ != s.ps.get() || raw_fade_ != in.fade) return false; uint32_t d = 0;
        for (int i = 0; i < 12; i++) d |= s.simple[kS[i]] ^ (i == 8 ? raw_zw_ : k.simple[i]); for (int i = 0; i < 11; i++) d |= s.rs[kR[i]] ^ raw_rs_[i];
        d |= (s.simple[gpu::kMPsCombinerCount >> 2] ^ raw_count_) | (s.rt.data ^ raw_rt_) | (s.zs.data ^ raw_zs_) | (s.zs.header ^ raw_zh_) | (s.rt.size ^ k.rtsize) | (s.rt.format ^ k.rtfmt) | (s.scissor_count ^ k.scissor);
        if (d || memcmp(&s.viewport, k.vp, 24) || (s.scissor_count && memcmp(k.sc, s.scissors.data(), 16)) || (s.textures[0] != 0) != raw_t0_) return false;
        for (int i = 0; i < 4; i++) { const uint32_t *a = s.tss[i].data(), *b = raw_tss_[i]; uint32_t e = 0; for (int j = 0; j < int(gpu::kTssBumpEnvMat00); j++) e |= a[j] ^ b[j]; if (e) return false; }
        for (int i = 1; i < 4; i++) { uint32_t h = s.textures[i]; if (h != raw_tex_[i]) return false; if (h && k.tex[i][3] && (kernel::R32(h + 4) != k.tex[i][0] || kernel::R32(h + 12) != k.tex[i][1] || kernel::R32(h + 16) != k.tex[i][2])) return false; }
        return !k.comb || (!memcmp(raw_pc_, &s.simple[gpu::kMPsConstant0 >> 2], 64) && raw_pc_[16] == s.simple[gpu::kMPsFinalConstant0 >> 2]);
    }
    void Fill(const State& s) {
        Key& k = live_; memset(&k, 0, sizeof k); k.vs = s.vs.get(); raw_ps_ = s.ps.get(); raw_count_ = s.simple[gpu::kMPsCombinerCount >> 2]; k.comb = raw_count_ ? (s.ps ? s.ps->handle : 1) : 0;
        for (int i = 0; i < 12; i++) k.simple[i] = s.simple[kS[i]]; raw_zw_ = k.simple[8]; raw_fade_ = in.fade; if (raw_fade_ && k.simple[3] && k.simple[9]) k.simple[8] = 1; for (int i = 0; i < 11; i++) { raw_rs_[i] = s.rs[kR[i]]; k.rs[i] = i < 8 || raw_rs_[0] ? raw_rs_[i] : 0; }
        use0_ = false; raw_t0_ = s.textures[0] != 0; for (int i = 0; i < 4; i++) { raw_tex_[i] = s.textures[i]; memcpy(raw_tss_[i], s.tss[i].data(), sizeof raw_tss_[i]); }
        for (int i = 0; i < 4; i++) {
            uint32_t h = s.textures[i]; if (!h && !k.comb && i) break;
            // estagios que nao contam: o jogo deixa la o que sobrou
            if (k.comb ? !(k.rs[6] >> (i * 5) & 31) : s.tss[i][gpu::kTssColorOp] <= 1) { if (k.comb) continue; k.tss[i][gpu::kTssColorOp] = 1; break; }
            if (h) { if (!i) use0_ = true; k.tex[i][0] = kernel::R32(h + 4); k.tex[i][1] = kernel::R32(h + 12); k.tex[i][2] = kernel::R32(h + 16); k.tex[i][3] = h; }
            memcpy(k.tss[i], s.tss[i].data(), sizeof k.tss[i]);
        }
        raw_rt_ = s.rt.data; raw_zs_ = s.zs.data; raw_zh_ = s.zs.header; k.rt = raw_rt_ & (kRam - 1); k.zs = raw_zh_ ? raw_zs_ & (kRam - 1) : 0; k.rtsize = s.rt.size; k.rtfmt = s.rt.format;
        memcpy(k.vp, &s.viewport, 24); k.scissor = s.scissor_count; if (s.scissor_count) memcpy(k.sc, s.scissors.data(), 16);
        memcpy(raw_pc_, &s.simple[gpu::kMPsConstant0 >> 2], 64); raw_pc_[16] = s.simple[gpu::kMPsFinalConstant0 >> 2]; k.psc = k.comb ? gpu::Hash(raw_pc_, 68) : 0;
        Key q = k; memset(q.tex[0], 0, 16); for (int i = 1; i < 4; i++) q.tex[i][3] = 0; state_hash_ = gpu::Hash(&q, sizeof q);
    }
    void Draw(const State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* ip) override {
        if (gpu::g_skip || app::g_mute_depth || !count || prim < 1 || prim > 10) return;
        auto t0 = g_prof ? Clock::now() : Clock::time_point{};
        g_draws++; g_verts += count;
        if (!s.vs || !(s.vs_handle & 1) || s.vs->program.empty()) { LOGR_FIRST(8, "gles: desenho sem programa de vertice (%08X)", s.vs_handle); return; }
        // Transparentes por objeto (13BF80): o jogo pinta cada um duas vezes, so profundidade e depois cor sem gravar profundidade. Uma so passada gravando as duas da a mesma imagem.
        if (in.fade && s.rt.data && !s.simple[gpu::kMColorWriteEnable >> 2] && s.simple[gpu::kMZWriteEnable >> 2] && !s.rs[gpu::kRsStencilEnable]) return;
        if (int m = app::g_mute_class; m >= 2 && m <= 5) { const uint32_t* q = s.simple.data(); bool cw = q[gpu::kMColorWriteEnable >> 2] != 0, bl = q[gpu::kMBlendEnable >> 2] != 0; if (m == 2 ? !s.rt.data : m == 3 ? bl && q[gpu::kMDestBlend >> 2] == 1 : m == 4 ? s.rs[gpu::kRsStencilEnable] != 0 : s.rt.data && !cw) return; }
        // HP_DUMPF=n: n quadros depois do inicio do jogo, um quadro inteiro no log
        if (static int dump = Env("HP_DUMPF", 0); dump && input::g_playing) { static uint32_t f0 = frame_; if (frame_ == f0 + uint32_t(dump)) { const uint32_t* q = s.simple.data(); static std::set<const void*> seen; if (seen.insert(s.vs.get()).second) { Extra ex; VsInfo inf = Scan(s.vs->program); fprintf(stderr, "[vs] %08X\n%s[/vs]\n", s.vs_handle, Vertex(s.vs->program, inf, ex).c_str()); fprintf(stderr, "[in] "); for (int r = 0; r < 16; r++) fprintf(stderr, "%d:%d+%d:%02X ", r, s.vs->inputs[r].stream, s.vs->inputs[r].offset, s.vs->inputs[r].type); fputc('\n', stderr); } static int n = 0; fprintf(stderr, "[d] %d %s prim=%u n=%u up=%d vs=%08X ps=%08X rt=%08X/%08X zs=%08X tex=%08X z=%u zf=%X zw=%u cw=%08X st=%u sf=%X ref=%u sm=%X wm=%X zf=%X zp=%X fail=%X at=%u bl=%u %X/%X op=%X cull=%X str=%u so=%X base=%u start=%u T1=%08X/%08X T2=%08X/%08X T3=%08X/%08X modes=%X sh=%X\n", n++, app::g_block, prim, count, gpu::g_up, s.vs_handle, s.ps ? s.ps->handle : 0, s.rt.data, s.rt.size, s.zs.data, s.textures[0] ? kernel::R32(s.textures[0] + 4) : 0, s.rs[gpu::kRsZEnable], q[gpu::kMZFunc >> 2], q[gpu::kMZWriteEnable >> 2], q[gpu::kMColorWriteEnable >> 2], s.rs[gpu::kRsStencilEnable], q[gpu::kMStencilFunc >> 2], q[gpu::kMStencilRef >> 2], q[gpu::kMStencilMask >> 2], q[gpu::kMStencilWriteMask >> 2], q[gpu::kMStencilZFail >> 2], q[gpu::kMStencilPass >> 2], s.rs[gpu::kRsStencilFail], q[gpu::kMAlphaTestEnable >> 2], q[gpu::kMBlendEnable >> 2], q[gpu::kMSrcBlend >> 2], q[gpu::kMDestBlend >> 2], q[gpu::kMBlendOp >> 2], s.rs[gpu::kRsCullMode], s.streams[0].stride, s.streams[0].vb ? (kernel::R32(s.streams[0].vb + 4) + s.streams[0].offset) & 0xFFFFFFF : 0, s.base_vertex, start, s.textures[1] ? kernel::R32(s.textures[1] + 4) : 0, s.textures[1] ? kernel::R32(s.textures[1] + 12) : 0, s.textures[2] ? kernel::R32(s.textures[2] + 4) : 0, s.textures[2] ? kernel::R32(s.textures[2] + 12) : 0, s.textures[3] ? kernel::R32(s.textures[3] + 4) : 0, s.textures[3] ? kernel::R32(s.textures[3] + 12) : 0, s.rs[gpu::kRsPsTextureModes], s.rs[gpu::kRsShadowFunc]); } }
        if (static int dv = Env("HP_VISLOG", 0); dv && input::g_playing) { static uint32_t f0 = frame_; if (frame_ == f0 + uint32_t(dv)) fprintf(stderr, "[t] conta=%u cw=%X zw=%u zf=%X prim=%u n=%u ip=%p vs=%08X rt=%08X bl=%u dst=%X\n", s.simple[gpu::kMCountEnable >> 2], s.simple[gpu::kMColorWriteEnable >> 2], s.simple[gpu::kMZWriteEnable >> 2], s.simple[gpu::kMZFunc >> 2], prim, count, ip, s.vs_handle, s.rt.data, s.simple[gpu::kMBlendEnable >> 2], s.simple[gpu::kMDestBlend >> 2]); }
        // HP_BONES=n (diagnostico): a partir do quadro n do jogo, 40 quadros: centro na tela da cabeca do heroi (malha de 28 bytes, 1838 indices) e do cabelo (32 bytes, 1578), lidos da memoria do jogo na hora do desenho
        if (static int bn = Env("HP_BONES", 0); bn && input::g_playing && ip && ((s.streams[0].stride == 28 && count == 1838) || (s.streams[0].stride == 32 && count == 1578))) { static uint32_t f0 = frame_; uint32_t f = frame_ - f0; if (f >= uint32_t(bn) && f < uint32_t(bn) + 200) {
            const uint32_t st = s.streams[0].stride, vb = kernel::R32(s.streams[0].vb + 4); const uint8_t* v = static_cast<const uint8_t*>(kernel::HostPtr(mem::VirtualFromPhysical(vb) + s.streams[0].offset)); auto* ix = reinterpret_cast<const uint16_t*>(ip);
            float m[3] = {}, lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}; for (uint32_t i = 0; i < count; i++) { float q[3]; memcpy(q, v + (ix[i] + s.base_vertex) * st, 12); for (int j = 0; j < 3; j++) m[j] += q[j] / count, lo[j] = std::min(lo[j], q[j]), hi[j] = std::max(hi[j], q[j]); }
            const auto& c = s.vsc; std::vector<uint8_t> rg = Scan(s.vs->program).consts; int sc = st == 28 ? 18 : rg[14], vp = st == 28 ? 5 : rg[4]; float p[4] = {m[0] * c[sc][0] + c[sc + 1][0], m[1] * c[sc][1] + c[sc + 1][1], m[2] * c[sc][2] + c[sc + 1][2], 1};
            if (st == 28) { float q[3]; for (int r = 0; r < 3; r++) q[r] = c[45 + r][0] * p[0] + c[45 + r][1] * p[1] + c[45 + r][2] * p[2] + c[45 + r][3]; memcpy(p, q, 12); }
            float o[4]; for (int r = 0; r < 4; r++) o[r] = c[vp + r][0] * p[0] + c[vp + r][1] * p[1] + c[vp + r][2] * p[2] + c[vp + r][3];
            fprintf(stderr, "[osso] f=%u %s vb=%08X+%X h=%08X local=%.2f,%.2f,%.2f caixa=%.1fx%.1fx%.1f tela=%.4f,%.4f w=%.2f\n", f, st == 28 ? "cabeca" : "cabelo", vb, s.streams[0].offset, uint32_t(gpu::Hash(v, 4096)), p[0], p[1], p[2], hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], o[0] / o[3], o[1] / o[3], o[3]); } }
        // tudo o que decide o estado, menos as constantes
        Key& k = live_; if (!SameState(s)) Fill(s);
        k.up = k.base = 0; memset(k.vb, 0, sizeof k.vb);
        if (uint32_t h = s.textures[0]; h && use0_) { k.tex[0][0] = kernel::R32(h + 4); k.tex[0][1] = kernel::R32(h + 12); k.tex[0][2] = kernel::R32(h + 16); k.tex[0][3] = h; } else memset(k.tex[0], 0, 16);
        k.mode = prim == 1 ? 2 : prim <= 4 ? 1 : 0;
        k.up = in.up;
        for (int i = 0; i < 4; i++) if (s.streams[i].vb && !(k.up && i == 0)) { k.vb[i][0] = kernel::R32(s.streams[i].vb + 4); k.vb[i][1] = s.streams[i].offset; k.vb[i][2] = s.streams[i].stride; }
        if (k.up) k.vb[0][2] = s.streams[0].stride;
        k.base = ip ? s.base_vertex : 0;

        // buffer circular do 2D: fica travado e recebe vertices entre um desenho e outro, sem marca de mudanca; vai copiado
        if (!k.up && !ip && s.streams[0].vb && !s.streams[1].vb && app::StreamRing(k.vb[0][0])) { k.up = 1; k.vb[0][0] = k.vb[0][1] = 0; }
        // malha com ossos: refeita na CPU a cada quadro, no mesmo buffer; vai copiada, fora dos lotes. Solida, a ordem nao importa e o segmento continua aberto
        bool bones = !k.up && ip && !k.base && s.streams[0].vb && !s.streams[1].vb && k.vb[0][2] && app::Skinned(k.vb[0][0]); if (bones) { k.up = 1; k.vb[0][0] = k.vb[0][1] = 0; }
        const bool free_order = bones && !k.simple[3] && k.simple[8] && k.rs[2] && k.zs && !k.scissor && (k.simple[7] == 0x203 || k.simple[7] == 0x201) && seg_ && !late_n_ && !late_on_ && SameTarget(k);
        if (static int rg = Env("HP_RINGLOG", 0); rg && prim == 5 && k.vb[0][2] == 32 && start) { static int n = 0; if (n++ < rg) fprintf(stderr, "[anel] ip=%p start=%u n=%u up=%u vb=%08X vb1=%08X jogo=%d\n", ip, start, count, k.up, kernel::R32(s.streams[0].vb + 4), s.streams[1].vb, app::StreamRing(kernel::R32(s.streams[0].vb + 4))); }
        int w = mirror_ && merge_ && !bones ? Merge(s, k, prim, count, reinterpret_cast<const uint16_t*>(ip)) : 0;
        if (vis::on && s.simple[gpu::kMCountEnable >> 2] && in.force == 1) {  // contado mas fora da medicao: mistura nao decide; solido fora dos lotes conta como visivel
            bool mixes = k.simple[3] && !k.simple[8]; if (mixes || w != 1) { auto& x = vis::g.res[frame_ % vis::kFr][in.ord]; uint8_t z = 0; if (mixes) x.compare_exchange_strong(z, 3); else x.store(2); } }
        if (w == 1) { if (g_prof) gpu::g_perf_capture_ns += Ns(t0); return; }
        if (!k.up && ip && !k.base && s.streams[0].vb && !s.streams[1].vb && k.vb[0][2] && Moving(k, reinterpret_cast<const uint16_t*>(ip), count)) { k.up = 1; k.vb[0][0] = k.vb[0][1] = 0; }
        if (seg_ && w != 2 && !free_order) Segment();
        if (late_on_ != (w == 2)) { Cut(); late_on_ = w == 2; }
        bool same = open_ && !memcmp(&k, &key_, sizeof k);
        if (same && in.epoch != vsc_epoch_) { same = SameConsts(s); if (same) vsc_epoch_ = in.epoch; }
        uint32_t stride = k.vb[0][2] ? k.vb[0][2] : s.vs->stream_stride[0];
        Frame& f = *cur_;
        // indices deste desenho e a faixa de vertices que ele le
        uint32_t lo = ~0u, hi = 0, base = 0, skip = 0;
        const uint16_t* ix = reinterpret_cast<const uint16_t*>(ip);
        if (ip) { uint16_t a = 0xFFFF, b = 0; for (uint32_t i = 0; i < count; i++) { uint16_t v = ix[i]; a = std::min(a, v); b = std::max(b, v); } lo = a; hi = b; } else { lo = start; hi = start + count - 1; }
        uint32_t need = prim == 5 ? count / 3 * 4 : prim == 8 ? count / 4 * 5 : prim == 7 || prim == 10 ? count * 4 : prim == 2 ? count : prim == 3 || prim == 4 ? count * 2 + 2 : prim == 9 ? count + 1 : count + 1;
        if (f.idx_n + need + 8 > kIdxRing) { LOGR_FIRST(8, "gles: indices demais num quadro"); return; }
        if (k.up) {
            skip = lo; uint32_t bytes = (hi + 1 - skip) * stride, at = f.dyn_n; at = (at + 15) & ~15u;
            if (same) { uint32_t rel = f.dyn_n - dyn_base_; at = dyn_base_ + (rel + stride - 1) / stride * stride; if ((at - dyn_base_) / stride + hi + 1 - skip >= 0xFFFF) { same = false; at = (f.dyn_n + 15) & ~15u; } }
            if (at + bytes > kDynRing) { LOGR_FIRST(8, "gles: vertices soltos demais num quadro"); return; }
            memcpy(f.dyn.get() + at, kernel::HostPtr(mem::VirtualFromPhysical(kernel::R32(s.streams[0].vb + 4)) + s.streams[0].offset + skip * stride), bytes);
            f.dyn_n = at + bytes; if (!same) dyn_base_ = at;
            if (static bool mv = Env("HP_MOVLOG", 0); mv && !in.up) { const void* src = kernel::HostPtr(mem::VirtualFromPhysical(kernel::R32(s.streams[0].vb + 4)) + s.streams[0].offset); moves_.push_back({src, bytes, gpu::Hash(src, bytes), count}); }
            base = (at - dyn_base_) / stride;
        } else if (!ip) { base = 0; if (hi >= 0xFFFF) { LOGR_FIRST(4, "gles: desenho direto alem de 65535"); return; } }
        if (g_prof && !same) {
            const Key& q = key_; int w = !open_ ? 11 : k.vs != q.vs ? 0 : k.comb != q.comb || k.psc != q.psc ? 1 : memcmp(k.simple, q.simple, sizeof k.simple) ? 2 : memcmp(k.rs, q.rs, sizeof k.rs) ? 3 : memcmp(k.tex, q.tex, sizeof k.tex) ? 4 : memcmp(k.tss, q.tss, sizeof k.tss) ? 5 :
                k.rt != q.rt || k.zs != q.zs ? 6 : memcmp(k.vp, q.vp, sizeof k.vp) ? 7 : memcmp(k.vb, q.vb, sizeof k.vb) || k.up != q.up ? 8 : k.base != q.base ? 9 : 10; g_brk[w]++;
        }
        if (!same) { if (!Open(s, k)) { if (g_prof) gpu::g_perf_capture_ns += Ns(t0); return; } }
        else if (cmd_->idx + cmd_->count != f.idx_n) { Cut(); if (!Open(s, k)) return; }
        if (!k.up) Pages(lo + k.base, hi + k.base);
        else if (streams_ > 1) Pages(lo, hi);
        // indices
        uint16_t* o = f.idx.get() + f.idx_n; uint32_t n = 0;
        auto V = [&](uint32_t i) { return uint16_t((ip ? ix[i] : start + i) - skip + base); };
        switch (prim) {
            case 1: case 2: for (uint32_t i = 0; i < count; i++) o[n++] = V(i); break;
            case 3: case 4: for (uint32_t i = 0; i + 1 < count; i++) { o[n++] = V(i); o[n++] = V(i + 1); } if (prim == 3) { o[n++] = V(count - 1); o[n++] = V(0); } break;
            case 5: for (uint32_t i = 0; i + 2 < count; i += 3) { o[n++] = V(i); o[n++] = V(i + 1); o[n++] = V(i + 2); o[n++] = 0xFFFF; } break;
            case 7: case 10: for (uint32_t i = 1; i + 1 < count; i++) { o[n++] = V(0); o[n++] = V(i); o[n++] = V(i + 1); o[n++] = 0xFFFF; } break;
            case 8: for (uint32_t i = 0; i + 3 < count; i += 4) { o[n++] = V(i); o[n++] = V(i + 1); o[n++] = V(i + 3); o[n++] = V(i + 2); o[n++] = 0xFFFF; } break;
            default: if (ip && base == skip) memcpy(o, ix, count * 2); else for (uint32_t i = 0; i < count; i++) o[i] = V(i); n = count; o[n++] = 0xFFFF;
        }
        f.idx_n = f.idx_n + n; cmd_->count += n;
        if (g_prof) gpu::g_perf_capture_ns += Ns(t0);
    }

    void Copy(const gpu::Surface& a, const gpu::Surface& b, uint32_t, uint32_t, uint32_t, float, float) override { LOGR_FIRST(8, "gles: CopyRects %08X -> %08X nao feito", a.data, b.data); }

    void Present(const gpu::Surface& front) override {
        // o pulo e decidido uma vez por passo do jogo; lacos proprios (filmes, cargas) apresentam varias vezes no mesmo passo e nao podem ficar presos nele
        if (gpu::g_skip) { static uint64_t pace = ~0ull; uint64_t now = gles::g_paces; if (pace != now) { pace = now; return; } gpu::g_skip = false; return; }
        Segment();
        PresentCmd* c = Put<PresentCmd>(kPresent); uint32_t w, h; gpu::SurfaceSize(front, w, h);
        c->data = front.data & (kRam - 1); c->w = uint16_t(w); c->ht = uint16_t(h); c->raw = nullptr; c->tag = Tag();
        if (!known_rt_.count(front.data & (kRam - 1))) {  // filme: a imagem esta na RAM
            uint32_t pitch = ((front.size >> 24 & 0xFF) + 1) * 64; const uint8_t* p = static_cast<const uint8_t*>(kernel::HostPtr(mem::VirtualFromPhysical(front.data))); c->raw = static_cast<uint8_t*>(malloc(size_t(w) * h * 4));
            for (uint32_t y = 0; y < h; y++) memcpy(c->raw + size_t(y) * w * 4, p + size_t(y) * pitch, w * 4);
            static const bool log = getenv("HP_FILM"); static auto t0 = Clock::now(), last = t0; static int n = 0; auto now = Clock::now();
            if (log) { double d = std::chrono::duration<double, std::milli>(now - last).count(); if (++n % 30 == 0 || d > 150) fprintf(stderr, "[filme] t=%.2f quadro %d espera %.0f ms\n", std::chrono::duration<double>(now - t0).count(), n, d); last = now; }
        }
        Commit();
        bool reset = full_ || arena_n_ > kArena * 7ull / 8; if (reset) { Put<Hdr>(kFinish); Commit(); }
        if (!(frame_ & 255)) Evict();
        cur_->tab_n = uint32_t(chunks_.size()); Put<Hdr>(kEnd); Commit();
        { std::lock_guard l(m_); rec_++; } cv_.notify_all();
        auto t = Clock::now();
        { std::unique_lock l(m_); cv_.wait(l, [&] { return rec_ - done_ < (reset ? 1u : unsigned(kFrames)); }); }
        uint64_t ns = Ns(t); g_wait_ns += ns; gpu::g_perf_wait_ns += ns; g_w[3] += ns;
        for (auto& m : moves_) { static uint32_t late = 0, all = 0; all++; if (gpu::Hash(m.src, m.bytes) != m.hash) { late++; LOGR_FIRST(20, "mudou depois do desenho: %u indices, %u bytes", m.count, m.bytes); } if (all % 500 == 0) fprintf(stderr, "[movel] %u copias, %u mudaram depois do desenho\n", all, late); } moves_.clear();
        cur_ = &fr_[rec_ % kFrames]; cur_->written = 0; cur_->idx_n = 0; cur_->dyn_n = 0; cur_->cb_n = 0; frame_ = in.frame; seen_ix_.clear();
        { auto& g = vis::g; if (g_prof && frame_ % 60 == 0) { fprintf(stderr, "[vis] perguntas %.0f escondidos %.0f medidos %.0f | objetos %.0f pulados %.0f/quadro\n", g.asked / 60., g.hidden / 60., g.tested / 60., g.objs / 60., g.skipped / 60.); g.objs = g.skipped = g.asked = g.hidden = g.tested = 0; } }
        if (reset) { chunks_.clear(); cgen_++; full_ = false; ipool_n_ = 0; arena_n_ = 0; g_resets++; }
        verify_tex_ = frame_;
    }
    // HP_SHOTP="p1,p2,...": captura nesses passos da fase (repetivel, com HP_SKIP=0)
    static uint32_t Tag() {
        static std::vector<uint32_t> want = [] { std::vector<uint32_t> v; if (const char* e = getenv("HP_SHOTP")) for (;; e++) { v.push_back(uint32_t(atoi(e))); if (!(e = strchr(e, ','))) break; } return v; }(); static uint32_t last = 0;
        if (want.empty()) return 0; uint32_t s = g_paces; for (uint32_t w : want) if (last < w && s >= w) { last = s; return w; } last = s; return 0;
    }
    void Sync(uint32_t, uint32_t) override {}
    void SyncLate(uint32_t) override {}
    // teste de visibilidade: por ora responde na hora "visivel" (o jogo dorme ate a resposta chegar)
    void GetReport(uint32_t rep) override { if (static int dv = Env("HP_VISLOG", 0); dv && input::g_playing) { static uint32_t f0 = frame_; if (frame_ == f0 + uint32_t(dv)) fprintf(stderr, "[t] rel %08X\n", rep); } if (g_prof) { static uint32_t f = 0, n = 0, k = 0; if (f != frame_) { if (n && ++k % 60 == 0) fprintf(stderr, "[visib] %u testes no quadro, desenhos ate aqui %u\n", n, unsigned(g_draws)); f = frame_; n = 0; } n++; } kernel::W32(rep, 0); kernel::W32(rep + 4, 0); kernel::W32(rep + 8, 100000); kernel::W32(rep + 12, 0); }
    void Flush() override {}
    void SetGamma(const uint8_t*) override {}
    int Pending() { return int(rec_ - done_); }

private:
    struct TexSlot { uint32_t id = 0; uint32_t frame = 0; uint64_t hash = 0, marks = 0; ArrRef a; uint8_t ups = 0; bool alpha = true, solo = true, soft = false, hot = false /* muda sem Lock: letras */; };
    struct TexHit { uint32_t frame = 0; uint32_t id[4] = {}; uint64_t marks = 0; TexSlot* t = nullptr; };
    struct Key {
        const void* vs; uint32_t comb; uint32_t simple[12], rs[11]; uint32_t tex[4][4]; uint32_t tss[4][gpu::kTssBumpEnvMat00]; uint32_t rt, zs, rtsize, rtfmt; uint32_t vp[6]; uint32_t scissor, sc[4]; uint64_t psc;
        uint32_t mode, up, vb[4][3], base;
    };
    template <class T> T* Put(Op op, uint32_t extra = 0) {
        if (op == kDraw && draft_) {
            uint32_t size = (uint32_t(sizeof(T)) + extra + 15) & ~15u; if (draft_n_ + size > drafts_.size()) { LOGR_FIRST(4, "gles: lotes demais"); return nullptr; }
            T* t = reinterpret_cast<T*>(drafts_.data() + draft_n_); auto* h = reinterpret_cast<Hdr*>(t); h->op = op; h->extra = 0; h->size = size; return t;
        }
        if (op == kDraw && late_on_) {
            uint32_t size = (uint32_t(sizeof(T)) + extra + 15) & ~15u; if (late_n_ + size > late_.size()) { LOGR_FIRST(4, "gles: comandos adiados demais"); return nullptr; }
            T* t = reinterpret_cast<T*>(late_.data() + late_n_); auto* h = reinterpret_cast<Hdr*>(t); h->op = op; h->extra = 0; h->size = size; return t;
        }
        uint32_t at = cur_->written, size = (uint32_t(sizeof(T)) + extra + 15) & ~15u;
        if (at + size + 4096 > kCmdBytes && op != kPresent && op != kEnd) { LOGR_FIRST(8, "gles: comandos demais num quadro"); return nullptr; }
        T* t = reinterpret_cast<T*>(cur_->bytes.get() + at); auto* h = reinterpret_cast<Hdr*>(t); h->op = op; h->extra = 0; h->size = size; pend_ = at + size; return t;
    }
    void Commit() {
        cur_->written.store(pend_, std::memory_order_release);
        if (++since_ >= 24) { since_ = 0; { std::lock_guard l(m_); } cv_.notify_all(); }
    }
    void Cut() { if (open_) { open_ = false; if (cmd_->count) { if (late_on_) late_n_ += cmd_->h.size; else Commit(); } } }

    bool SameConsts(const State& s) {
        const VsInfo& vi = pipe_->vi;
        if (vi.relative) return !memcmp(consts_, s.vsc.data(), vi.max_const * 16);
        for (size_t i = 0; i < vi.consts.size(); i++) if (memcmp(consts_ + i * 4, s.vsc[vi.consts[i]].data(), 16)) return false;
        return true;
    }

    static uint8_t Bpp(uint32_t f) { switch (f) { case 0x05: case 0x11: case 0x02: case 0x03: case 0x04: case 0x10: case 0x1C: case 0x1D: case 0x2C: case 0x30: return 2; } return 4; }
    RtRef Target(const State& s) {
        RtRef r{}; uint32_t w, h; gpu::SurfaceSize(s.rt, w, h); r.color = (s.rt.data & (kRam - 1)); r.depth = s.zs.header ? s.zs.data & (kRam - 1) : 0; r.w = uint16_t(w); r.h = uint16_t(h); r.cfmt = uint8_t(s.rt.format >> 8); r.dfmt = uint8_t(s.zs.format >> 8);
        known_rt_[r.color] = r.w << 16 | r.h; return r;
    }

    bool Open(const State& s, const Key& k) {
        Cut();
        key_ = k; vsc_epoch_ = in.epoch;
        gpu::TexInfo ti[4]; uint32_t tex[4] = {}, samp[4] = {}; float ts[4][2] = {}; uint8_t rtex = 0; ArrRef ar;
        for (int i = 0; i < 4; i++) {
            gpu::TextureDesc d; if (!s.textures[i] || (!k.comb && s.tss[i][gpu::kTssColorOp] <= 1 && i == 0 && false) || !gpu::DescribeStage(s, i, d)) continue;
            if (!k.comb && i && s.tss[i][gpu::kTssColorOp] <= 1) break;
            ti[i].kind = d.cube ? gpu::kTexCube : gpu::kTex2D; ti[i].rect = d.linear; ts[i][0] = 1.f / d.width; ts[i][1] = 1.f / d.height;
            uint32_t phys = d.data & (kRam - 1);
            if (known_rt_.count(phys)) { tex[i] = phys; rtex |= 1 << i; } else { TexSlot* ts0 = Texture(s, i, d); if (ts0->a.arr && !i) { ar = ts0->a; tex[0] = kArrTex | ar.arr; } else tex[i] = ts0->id; }
            const auto& t = s.tss[i]; bool mips = d.levels > 1 && !(rtex >> i & 1);
            samp[i] = (t[gpu::kTssAddressU] & 7) | (t[gpu::kTssAddressV] & 7) << 3 | (t[gpu::kTssMagFilter] >= 2) << 6 | (t[gpu::kTssMinFilter] >= 2) << 7 | (mips ? std::min(t[gpu::kTssMipFilter], 2u) : 0) << 8 | (t[gpu::kTssBorderColor] >> 16 & 0xFF) << 16 | (t[gpu::kTssBorderColor] >> 24) << 24;
        }
        gpu::PixelKey pk = gpu::MakePixelKey(s, ti); pk.cutout = 0; pk.alphatest = 0;
        Extra x; x.fog = !k.rs[0] ? 0 : k.rs[7] == 1 ? 2 : k.rs[7] == 2 ? 3 : 1; x.spec = k.rs[5] != 0; x.atfunc = k.simple[0] ? uint8_t(k.simple[1] & 7) : 7;
        gpu::VertexShader fvf; const gpu::VertexShader& L = *s.vs;
        VsInfo* vi; { auto& e = infos_[s.vs.get()]; if (!e) { e = std::make_unique<VsInfo>(Scan(s.vs->program)); } vi = e.get(); }
        if (ar.arr) x.arr = uint8_t(1 + LayerReg(vi->reads)); if (draft_ && slots_) x.slots = uint8_t(1 + LayerReg(vi->reads));
        // atributos
        nattr_ = 0; streams_ = 0; uint32_t seen = 0;
        for (int r = 0; r < 16; r++) {
            if (!(vi->reads >> r & 1)) continue; const auto& in = L.inputs[r]; if (in.stream < 0 || in.stream > 3 || !in.type || in.type == 2) continue;
            uint8_t f = 0; switch (in.type) { case 0x12: f = 1; break; case 0x22: f = 2; break; case 0x32: f = 3; break; case 0x42: f = 4; break; case 0x40: f = 5; x.decode[r] = 1; break; case 0x44: f = 5; break; case 0x16: f = 6; x.decode[r] = 2; break;
                case 0x21: f = 7; break; case 0x41: f = 8; break; case 0x25: f = 9; break; case 0x45: f = 10; break; case 0x14: f = 11; break; case 0x34: f = 12; break; case 0x31: f = 13; break; case 0x24: f = 14; break; case 0x11: f = 15; break; default: LOGR_FIRST(16, "gles: tipo de vertice %02X", in.type); continue; }
            uint32_t st = k.vb[in.stream][2] ? k.vb[in.stream][2] : L.stream_stride[in.stream]; bool dyn = k.up && in.stream == 0;
            if (!dyn && !k.vb[in.stream][0] && !s.streams[in.stream].vb) continue;
            // passo que nao e multiplo de 4 (terreno do Fable: 15 bytes): o Mali le lixo em float/short/uint desalinhado; le os bytes e o shader remonta
            if ((st & 3) && !draft_) { if (f == 1) f = 17, x.decode[r] = 3; else if (f == 6) f = 17, x.decode[r] = 4; else if (f == 9 && st & 1) f = 17, x.decode[r] = 5; else if (f == 2 && !(st & 1)) f = 18, x.decode[r] = 6; else if (f != 5 && f != 11 && f != 12 && f != 14 && (f < 5 || st & 1)) LOGR_FIRST(8, "gles: vertice desalinhado sem conversao: tipo %02X passo %u", in.type, st); }
            if (nattr_ == 9) break;
            attr_[nattr_++] = {uint8_t(r), f, uint8_t(dyn), uint8_t(st), dyn ? dyn_base_ + in.offset : (k.vb[in.stream][0] & (kRam - 1)) + k.vb[in.stream][1] + (dyn ? 0 : k.base * st) + in.offset};
            if (!(seen >> in.stream & 1)) { seen |= 1u << in.stream; stream_[streams_++] = {uint8_t(in.stream), dyn, st, (k.vb[in.stream][0] & (kRam - 1)) + k.vb[in.stream][1]}; }
        }
        pipe_ = PipeOf(s, *vi, x, pk);
        uint32_t nc = vi->relative ? vi->max_const : uint32_t(vi->consts.size()), npc = pk.programmable ? 18 : 0; if (x.slots) nc = 0;
        DrawCmd* c = Put<DrawCmd>(kDraw, (nc + npc) * 16); if (!c) return false;
        c->pipe = pipe_id_; c->idx = cur_->idx_n; c->count = 0; memcpy(c->tex, tex, sizeof tex); memcpy(c->samp, samp, sizeof samp); memcpy(c->ts, ts, sizeof ts); c->rtex = rtex; c->big = 0; c->slots = x.slots; c->cb = 0; c->query = 0; c->lreg = x.slots ? x.slots : x.arr; c->layer = ar.layer;
        Color(k.rs[1], c->fogc); Color(k.rs[4], c->tf);
        float ref = float(k.simple[2] & 0xFF); int fn = x.atfunc; c->aref = (fn == 1 || fn == 6 ? ref - 0.5f : fn == 3 || fn == 4 ? ref + 0.5f : ref) / 255.f;
        c->rt = Target(s); c->surf[0] = 2.f / c->rt.w; c->surf[1] = 2.f / c->rt.h; c->surf[2] = 1.f / s.zscale; c->fogp[0] = 1; c->fogp[1] = 0;
        if (x.fog) { float v[3]; memcpy(v, &k.rs[8], 12); if (x.fog > 1) c->fogp[0] = v[2]; else if (k.rs[7] == 3) { c->fogp[0] = -1 / (v[1] - v[0]); c->fogp[1] = v[1] / (v[1] - v[0]); } }
        Raster& r = c->r; memset(&r, 0, sizeof r); r.blend = k.simple[3] != 0; r.src = uint16_t(k.simple[4]); r.dst = uint16_t(k.simple[5]); r.op = uint16_t(k.simple[6]); r.zfunc = uint16_t(k.simple[7]); r.zen = k.rs[2] != 0 && k.zs; r.zwrite = k.simple[8] != 0;
        r.cull = k.rs[3] == 0x900 ? 1 : k.rs[3] == 0x901 ? 2 : 0; uint32_t cw = k.simple[9]; r.cw = uint8_t((cw >> 16 & 1) | (cw >> 8 & 1) << 1 | (cw & 1) << 2 | (cw >> 24 & 1) << 3); r.mode = uint8_t(k.mode); r.bias = k.simple[10] != 0;
        r.vx = int16_t(k.vp[0]); r.vy = int16_t(k.vp[1]); r.vw = int16_t(std::min(k.vp[2], 4096u)); r.vh = int16_t(std::min(k.vp[3], 4096u)); r.zmin = vi->clip ? s.viewport.min_z : 0; r.zmax = vi->clip ? s.viewport.max_z : 1;  // sem corte, o proprio programa ja aplicou a faixa
        if (k.scissor) { r.sx = int16_t(k.sc[0]); r.sy = int16_t(k.sc[1]); r.sw = int16_t(k.sc[2] - k.sc[0]); r.sh = int16_t(k.sc[3] - k.sc[1]); }
        c->nattr = nattr_; c->nconst = uint8_t(nc); memcpy(c->attr, attr_, sizeof(Attr) * nattr_);
        float* o = reinterpret_cast<float*>(c + 1); consts_ = o;
        if (x.slots) ; else if (vi->relative) memcpy(o, s.vsc.data(), nc * 16); else for (uint32_t i = 0; i < nc; i++) memcpy(o + i * 4, s.vsc[vi->consts[i]].data(), 16);
        if (npc) { float* p = o + nc * 4; for (int i = 0; i < 8; i++) { Color(s.simple[(gpu::kMPsConstant0 >> 2) + i], p + i * 8); Color(s.simple[(gpu::kMPsConstant1 >> 2) + i], p + i * 8 + 4); } Color(s.simple[gpu::kMPsFinalConstant0 >> 2], p + 64); Color(s.simple[gpu::kMPsFinalConstant1 >> 2], p + 68); }
        cmd_ = c; open_ = true; return true;
    }

    Pipe* PipeOf(const State& s, const VsInfo& vi, const Extra& x, const gpu::PixelKey& pk) {
        struct { const void* vs; Extra x; } a; memset(&a, 0, sizeof a); a.vs = s.vs.get(); a.x = x;
        uint64_t h = gpu::Hash(&pk, sizeof pk, gpu::Hash(&a, sizeof a)); auto it = pipe_ids_.find(h);
        if (it == pipe_ids_.end()) {
            if (npipes_ == pipes_.size()) { LOGR_FIRST(1, "gles: programas demais"); pipe_id_ = 0; return pipes_[0].get(); }
            auto p = std::make_unique<Pipe>(); p->vs = s.vs; p->vi = vi; p->x = x; p->pk = pk; pipes_[npipes_] = std::move(p); it = pipe_ids_.emplace(h, npipes_++).first;
        }
        pipe_id_ = it->second; return pipes_[pipe_id_].get();
    }

    // Malha que o jogo recalcula sempre no mesmo lugar (cabelo): o espelho atrasa (pagina ja conferida neste quadro, ou sobrescrita com a placa ainda no quadro anterior).
    // Vai copiada junto do desenho, como os vertices soltos.
    struct Move { const void* src; uint32_t bytes; uint64_t hash; uint32_t count; }; std::vector<Move> moves_;
    struct Moved { uint64_t hash = 0; uint8_t times = 0; }; std::unordered_map<uint64_t, Moved> moved_; bool moving_on_ = Env("HP_MOVEL", 1);
    bool Moving(const Key& k, const uint16_t* ix, uint32_t count) {
        if (!moving_on_) return false;
        uint32_t at = (k.vb[0][0] & (kRam - 1)) + k.vb[0][1]; Moved& m = moved_[uint64_t(at) << 16 | k.vb[0][2]]; if (m.times >= 3) return true;
        uint32_t hi = 0; for (uint32_t i = 0; i < count; i++) hi = std::max<uint32_t>(hi, ix[i]); uint32_t bytes = (hi + 1) * k.vb[0][2]; if (bytes > 256 * 1024 || at + bytes > kRam) return false;
        uint64_t h = gpu::Hash(kernel::HostPtr(mem::VirtualFromPhysical(at)), std::min(bytes, 4096u)) | 1; if (m.hash && h != m.hash) m.times++; m.hash = h; return m.times >= 3;
    }
    // paginas do espelho que a faixa [lo, hi] de vertices le
    void Pages(uint32_t lo, uint32_t hi) {
        uint64_t marks = in.marks; if (marks != marks_) { marks_ = marks; check_++; }
        for (int i = 0; i < streams_; i++) {
            const auto& st = stream_[i]; if (st.dyn) continue;
            uint32_t a = (st.at + lo * st.stride) / kPage, b = std::min((st.at + (hi + 1) * st.stride - 1) / kPage, kPages - 1);
            for (uint32_t p = a; p <= b; p++) {
                PageInfo& g = page_[p]; if (g.check == check_ && (g.frame == frame_ || ((p + frame_) & 31))) continue;
                g.check = check_; g.frame = frame_;
                const uint8_t* src = static_cast<const uint8_t*>(kernel::HostPtr(mem::VirtualFromPhysical(p * kPage))); uint64_t h = gpu::Hash(src, kPage) | 1; if (h == g.hash) continue;
                g.hash = h; g.ver++; if (mirror_) memcpy(mirror_ + size_t(p) * kPage, src, kPage); else pages_.push_back(p);
            }
        }
        if (!pages_.empty()) {  // sem mapa persistente: a pagina vai como comando antes do desenho aberto; fecha-o e reabre
            std::lock_guard l(page_lock_); for (uint32_t p : pages_) { auto& v = page_queue_.emplace_back(); v.first = p; v.second.resize(kPage); memcpy(v.second.data(), kernel::HostPtr(mem::VirtualFromPhysical(p * kPage)), kPage); } pages_.clear();
        }
    }

    static int LayerReg(uint16_t reads) { int r = 15; while (r && (reads >> r & 1)) r--; return r; }
    TexSlot* Texture(const State& s, int stage, const gpu::TextureDesc& d) {
        uint32_t pal = 0; if (d.format == 0x0B && s.palettes[stage]) pal = mem::VirtualFromPhysical(kernel::R32(s.palettes[stage] + 4));
        uint64_t key = uint64_t(d.data & (kRam - 1)) << 32 | (d.format << 24) | (d.width & 0xFFF) << 12 | (d.height & 0xFFF); key ^= uint64_t(pal) * 0x9E3779B97F4A7C15ull;
        TexSlot& t = tex_[key]; if (!t.id) t.id = ++next_tex_;
        uint64_t marks = in.marks;
        if (t.frame == frame_ && t.marks == marks && !t.hot) return &t;
        // letras: o jogo escreve na textura sem Lock. Pequenas, sem compressao e de um nivel so sao conferidas a cada quadro ate se saber
        bool quiet = t.hash && t.marks == marks, small = d.levels <= 1 && !d.cube && d.width <= 512 && d.height <= 512 && !(d.format >= 0x0C && d.format <= 0x0F);
        bool due = !quiet || t.hot || small || ((t.id + frame_) & 63) == 0; t.frame = frame_; t.marks = marks; if (!due) return &t;
        uint32_t bytes = gpu::TotalSize(d); if ((d.data & (kRam - 1)) + bytes > kRam) return &t;
        const uint8_t* src = static_cast<const uint8_t*>(kernel::HostPtr(d.data)); uint64_t h = gpu::Hash(src, bytes) | 1; if (pal) h ^= gpu::Hash(kernel::HostPtr(pal), 1024) << 1; if (h == t.hash) return &t;
        bool first = !t.hash; if (!first && quiet) t.hot = true; t.hash = h; g_texup++; t.ups = uint8_t(std::min(t.ups + 1, 200));
        t.soft = Soft(d, src);
        // arranjos: so texturas comuns com niveis, que nao mudam sempre
        uint8_t cls = 0; bool arr = merge_ && !stage && !d.cube && !d.linear && d.levels > 1 && std::max(d.width, d.height) <= 256 && t.ups < 4;
        if (arr) { cls = uint8_t((std::max(d.width, d.height) > 128 ? 2 : 0) | (HasAlpha(d, src, bytes) ? 1 : 0) | (d.width == d.height * 2 ? 4 : d.height == d.width * 2 ? 8 : 0)); t.alpha = cls & 1; }
        if (arr && d.width != d.height && !(cls >> 2)) arr = false;
        static const int no = Env("HP_ARRNO", 0);  // diagnostico: 1 nao quadradas, 2 com alfa, 4 menores que a classe
        if (arr && ((no & 1 && d.width != d.height) || (no & 2 && cls & 1) || (no & 4 && std::max(d.width, d.height) != uint32_t(ClassSide(cls))))) arr = false;
        if (t.a.arr && (!arr || arrays_[t.a.arr].cls != cls || !first)) FreeLayer(t);
        if (arr && !t.a.arr && !AllocLayer(cls, t.a)) arr = false;
        t.solo = !arr;
        TexCmd* c = Put<TexCmd>(kTexUp); if (!c) { t.hash = 0; return &t; }
        c->id = t.id; c->d = d; c->bytes = bytes; c->raw = static_cast<uint8_t*>(malloc(bytes)); memcpy(c->raw, src, bytes); c->pal = nullptr; if (pal) { c->pal = static_cast<uint32_t*>(malloc(1024)); memcpy(c->pal, kernel::HostPtr(pal), 1024); }
        c->a = t.a; c->cls = cls; c->wrap = uint8_t(((s.tss[stage][gpu::kTssAddressU] & 7) <= 2) | ((s.tss[stage][gpu::kTssAddressV] & 7) <= 2) << 1);
        Commit(); return &t;
    }
    // translucida de verdade (vidro, fumaca), e nao recorte com borda macia: mais de um quarto dos pontos com alfa intermediario
    static bool Soft(const gpu::TextureDesc& d, const uint8_t* p) {
        uint32_t n = d.width * d.height, mid = 0; auto M = [&](uint32_t a) { mid += a > 40 && a < 216; };
        if (d.format == 0x0E) for (uint32_t b = 0; b < n / 16; b++) { uint64_t v; memcpy(&v, p + b * 16, 8); for (int i = 0; i < 16; i++) M(uint32_t(v >> (i * 4) & 15) * 17); }
        else if (d.format == 0x0F) for (uint32_t b = 0; b < n / 16; b++) { const uint8_t* q = p + b * 16; uint32_t a = q[0], c = q[1], w[8] = {a, c}; for (uint32_t i = 1; i < 7; i++) w[i + 1] = a > c ? ((7 - i) * a + i * c) / 7 : i < 5 ? ((5 - i) * a + i * c) / 5 : i == 5 ? 0 : 255;
            uint64_t v = 0; memcpy(&v, q + 2, 6); for (int i = 0; i < 16; i++) M(w[v >> (i * 3) & 7]); }
        else if (d.format == 0x06 || d.format == 0x12) for (uint32_t i = 0; i < n; i++) M(p[i * 4 + 3]);
        else if (d.format == 0x04 || d.format == 0x1D) for (uint32_t i = 0; i < n; i++) M(uint32_t(p[i * 2 + 1] >> 4) * 17);
        return mid * 4 > n;
    }
    static bool HasAlpha(const gpu::TextureDesc& d, const uint8_t* p, uint32_t bytes) {
        if (d.format == 0x0C) { for (uint32_t i = 0; i + 8 <= bytes; i += 8) { uint16_t a, b; memcpy(&a, p + i, 2); memcpy(&b, p + i + 2, 2); if (a <= b) { uint32_t m; memcpy(&m, p + i + 4, 4); if (m & (m >> 1) & 0x55555555) return true; } } return false; }
        return !(d.format == 0x05 || d.format == 0x07 || d.format == 0x03);
    }
    struct ArrInfo { uint8_t cls = 0; uint16_t used = 0; std::vector<std::pair<uint16_t, uint32_t>> freed; };
    bool AllocLayer(uint8_t cls, ArrRef& a) {
        for (size_t i = 1; i < arrays_.size(); i++) { ArrInfo& v = arrays_[i]; if (v.cls != cls) continue;
            if (!v.freed.empty() && v.freed.front().second + 6 < frame_) { a = {uint16_t(i), v.freed.front().first}; v.freed.erase(v.freed.begin()); return true; }
            if (v.used < ClassLayers(cls)) { a = {uint16_t(i), v.used++}; return true; } }
        if (arrays_.size() >= 200) return false; arrays_.push_back({cls, 1, {}}); a = {uint16_t(arrays_.size() - 1), 0}; return true;
    }
    void FreeLayer(TexSlot& t) { arrays_[t.a.arr].freed.push_back({t.a.layer, frame_}); t.a = {}; }
    void Evict() {  // texturas que nao aparecem ha ~1 min voltam para a lista
        for (auto it = tex_.begin(); it != tex_.end();) { TexSlot& t = it->second; if (t.frame + 1800 > frame_) { ++it; continue; } if (t.a.arr) FreeLayer(t); else if (Hdr* h = Put<Hdr>(kTexFree, 16)) { reinterpret_cast<uint32_t*>(h + 1)[0] = t.id; Commit(); } it = tex_.erase(it); }
    }

    // ------------------------------------------------ fusao
    // Um "pedaco" e uma tira do jogo copiada uma vez para a arena, com os atributos juntos e a camada da textura em cada vertice.
    // Pedacos com o mesmo programa, estado, constantes e arranjo saem num desenho so. Num segmento (sem Clear nem troca de alvo) a ordem e:
    // opacos, recortados por alfa, mascara no alfa do destino, mistura pela mascara, aditivos e por fim o resto, na ordem do jogo.
    struct Field { uint8_t reg, fmt, stream, size; uint16_t in, out; };
    struct Layout { bool ok = false; uint8_t n = 0, stride = 0, lreg = 0, color = 0xFF; uint32_t streams = 0; Field f[9]; };
    struct Chunk { uint32_t first = 0, nverts = 0; std::vector<uint16_t> src; uint64_t ver = 0; uint32_t check = 0, frame = 0; uint8_t redo = 0, seen = 0, planar = 0; uint32_t vb = 0; float n[3], d, lo[3], hi[3]; uint32_t ioff = 0, icount = 0; bool opaque = false, colored = false; std::vector<uint32_t> over; uint32_t sf = 0, sn = 0 /* neste quadro: ja usado; quantas copias */; uint32_t uf = 0; std::vector<std::pair<uint64_t, uint8_t>> use; };  // over: no mesmo plano; use: neste quadro, com que constantes e em que nivel saiu (255 = adiado)
    struct Batch { uint32_t cmd = 0, size = 0, nc = 0; DrawCmd* out = nullptr; std::vector<Ref> chunks; std::vector<std::pair<uint64_t, uint32_t>> cs; };  // cs: constantes (hash, posicao em stage_) de cada faixa
    struct Test { uint32_t batch; Ref ref; uint32_t query; }; std::vector<Test> tests_; std::unordered_map<uint64_t, uint32_t> seen_ix_; bool slots_ = false; std::vector<float> stage_ = std::vector<float>(1u << 18); uint32_t stage_n_ = 0;

    const Layout& LayoutOf(const State& s, const VsInfo& vi) {
        auto& e = layouts_[s.vs.get()]; if (e) return *e; e = std::make_unique<Layout>(); Layout& l = *e; uint32_t out = 0;
        for (int r = 0; r < 16; r++) {
            if (!(vi.reads >> r & 1)) continue; const auto& in = s.vs->inputs[r]; if (in.stream < 0 || in.stream > 3 || !in.type || in.type == 2) continue;
            uint8_t f, z; switch (in.type) { case 0x12: f = 1; z = 4; break; case 0x22: f = 2; z = 8; break; case 0x32: f = 3; z = 12; break; case 0x42: f = 4; z = 16; break; case 0x40: case 0x44: f = 5; z = 4; break; case 0x16: f = 6; z = 4; break;
                case 0x21: f = 7; z = 4; break; case 0x41: f = 8; z = 8; break; case 0x25: f = 9; z = 4; break; case 0x45: f = 10; z = 8; break; case 0x34: f = 12; z = 4; break; case 0x24: f = 14; z = 4; break; case 0x14: f = 11; z = 4; break; case 0x11: f = 15; z = 4; break; case 0x31: f = 13; z = 8; break; default: LOGR_FIRST(8, "gles: tipo %02X fora do lote", in.type); return l; }
            if (l.n == 9) return l; if (r == 3 && f == 5) l.color = uint8_t(out);
            l.f[l.n++] = {uint8_t(r), f, uint8_t(in.stream), z, uint16_t(in.offset), uint16_t(out)}; l.streams |= 1u << in.stream; out += z;
        }
        l.stride = uint8_t(out + 4); l.lreg = uint8_t(LayerReg(vi.reads)); l.ok = l.n > 0; return l;
    }
    uint64_t Version(const Key& k, const Layout& l, const gpu::VertexShader& vs, uint32_t lo, uint32_t hi) {
        uint64_t v = 1; streams_ = 0;
        for (int i = 0; i < 4; i++) if (l.streams >> i & 1) { uint32_t st = k.vb[i][2] ? k.vb[i][2] : vs.stream_stride[i]; stream_[streams_++] = {uint8_t(i), false, st, (k.vb[i][0] & (kRam - 1)) + k.vb[i][1]}; }
        Pages(lo, hi);
        for (int i = 0; i < streams_; i++) { const auto& u = stream_[i]; uint32_t a = (u.at + lo * u.stride) / kPage, b = std::min((u.at + (hi + 1) * u.stride - 1) / kPage, kPages - 1); for (uint32_t p = a; p <= b; p++) v = v * 0x100000001B3ull + page_[p].ver; }
        return v;
    }

    // 0: nao serve, 1: entrou no segmento, 2: transparente comum, pode ir para o fim do segmento
    int Merge(const State& s, const Key& k, uint32_t prim, uint32_t count, const uint16_t* ix) {
        bool shadow = !k.rs[2] && Bpp(k.rtfmt >> 8 & 0xFF) == 2;  // silhuetas de cor lisa: a ordem nao importa
        if (((!k.rs[2] || !k.zs) && !shadow) || k.scissor || (k.simple[7] != 0x203 && k.simple[7] != 0x201)) return g_why[1]++, 0;
        uint32_t src = k.simple[4], dst = k.simple[5]; bool blend = k.simple[3], zw = k.simple[8]; int kind = -1;
        bool sub = k.simple[6] == 0x800B && dst == 1 && !zw;
        if (blend && !sub && k.simple[6] && k.simple[6] != 0x8006) return g_why[2]++, g_ops[k.simple[6] & 15]++, seg_ && !zw && SameTarget(k) ? 2 : 0;
        bool cover = blend && dst == 0 && zw && k.simple[6] != 0x800B;  // cor * alfa sobre nada: 1.a camada do terreno, cobre como um opaco
        if (sub) kind = 5; else if (!blend || cover || (src == 0x302 && dst == 0x303)) kind = zw ? 1 : -1; else if (dst == 0 && !(k.simple[9] & 0x010101) && !zw) kind = 2; else if (src == 0x304 && dst == 0x305) kind = 3; else if (dst == 1 && !zw) kind = 4;
        // transparente comum (mato, folhas: 302/303 sem gravar profundidade): sai depois dos opacos, na ordem do jogo; so se junta ao lote anterior
        static const int trans = Env("HP_TRANS", 1); if (kind < 0 && trans && slots_ && !zw && (!blend || (src == 0x302 && dst == 0x303) || (src == 1 && dst == 0))) kind = 6;
        if (g_prof && kind < 0) { static std::unordered_map<uint64_t, int> hm; static uint32_t f0 = 0; hm[uint64_t(src) << 32 | uint64_t(dst) << 8 | zw << 3 | (seg_ != 0) << 2 | (SameTarget(k)) << 1 | (k.simple[6] == 0x8006)]++; if (frame_ > f0 + 120) { f0 = frame_; for (auto& [h, n] : hm) if (n > 600) fprintf(stderr, "[n3] src=%X dst=%X zw=%d seg=%d alvo=%d add=%d: %d/quadro ult: at=%u/%X vs=%08X ps=%X rt=%08X/%08X prim=%u n=%u\n", unsigned(h >> 32), unsigned(h >> 8 & 0xFFFFFF), int(h >> 3 & 1), int(h >> 2 & 1), int(h >> 1 & 1), int(h & 1), n / 120, k.simple[0], k.simple[1], s.vs_handle, k.comb, k.rt, k.zs, prim, count); hm.clear(); } }
        if (kind < 0) return g_why[3]++, seg_ && !zw && SameTarget(k) ? 2 : 0;
        if (kind == 6 && late_n_ + (late_on_ && open_ ? cmd_->count : 0)) Segment();
        if (kind >= 2 && kind < 6 && !order_[kLevels + 6].empty() && SameTarget(k)) Segment();
        // o que se mistura nao pode passar a frente de uma transparencia ja adiada
        if (kind >= 2 && late_n_ + (late_on_ && open_ ? cmd_->count : 0) && seg_ && !zw && SameTarget(k)) return 2;
        static const int kinds = Env("HP_KINDS", 127); if (!(kinds >> kind & 1)) return 0;
        bool can = ix && !k.up && (prim == 6 || prim == 5) && count >= 3; if (!can) return g_why[4]++, seg_ && !zw && kind >= 4 && SameTarget(k) ? 2 : 0;
        if (mvs_ != s.vs.get()) { auto& e = infos_[s.vs.get()]; if (!e) e = std::make_unique<VsInfo>(Scan(s.vs->program)); mvi_ = e.get(); ml_ = &LayoutOf(s, *mvi_); mvs_ = s.vs.get(); }
        const VsInfo* vi = mvi_; const Layout& l = *ml_; if (!l.ok) return g_why[5]++, 0; for (int i = 0; i < 4; i++) if ((l.streams >> i & 1) && !k.vb[i][0]) return g_why[6]++, 0;
        // os transparentes por objeto chegam de tras para a frente: um segmento so para eles, na ordem em que os lotes nascem
        if (seg_ && (!SameTarget(k) || seg_fade_ != in.fade)) Segment(); seg_fade_ = in.fade;
        if (open_ && !late_on_) Cut();
        // textura do estagio 0
        TexSlot* t0 = nullptr; gpu::TextureDesc d;
        if (uint32_t h = k.tex[0][3]) {
            TexHit& c = hits_[(h >> 4 ^ h >> 13) & 511];
            if (c.frame == frame_ && c.marks == in.marks && !memcmp(c.id, k.tex[0], 16) && !(c.t && c.t->hot)) t0 = c.t;
            else if (!known_rt_.count(k.tex[0][0] & (kRam - 1)) && gpu::DescribeStage(s, 0, d)) { t0 = Texture(s, 0, d); c = {frame_, {k.tex[0][0], k.tex[0][1], k.tex[0][2], k.tex[0][3]}, in.marks, t0}; }
        }
        ArrRef ar = t0 ? t0->a : ArrRef{};
        // pedaco
        uint32_t lyr = ar.layer; auto mix = [](uint64_t a, uint64_t b) { a = (a ^ b) * 0x9E3779B97F4A7C15ull; return a ^ a >> 29; };
        uint64_t ch = mix(mix(uint64_t(uintptr_t(ix)) << 16 ^ count, uint64_t(uintptr_t(k.vs)) ^ uint64_t(lyr) << 48 ^ uint64_t(prim) << 60), k.base); for (int i = 0; i < 4; i++) if (l.streams >> i & 1) ch = mix(mix(ch, uint64_t(k.vb[i][0]) << 32 | k.vb[i][1]), k.vb[i][2]);
        auto find = [&](uint64_t ch) -> uint32_t { uint32_t at = uint32_t(ch >> 20) & 0xFFFF; while (ctab_[at].gen == cgen_ && ctab_[at].hash != ch) at = (at + 1) & 0xFFFF;
            if (ctab_[at].gen == cgen_) return ctab_[at].id; if (chunks_.size() > 40000) { full_ = true; return ~0u; } uint32_t id = uint32_t(chunks_.size()); chunks_.emplace_back(); ctab_[at] = {ch, id, cgen_}; return id; };
        uint32_t id = find(ch), id0 = id; if (id == ~0u) return g_why[8]++, 0;
        // o vertice leva o numero do pedaco, e o pedaco so aponta uma faixa de constantes por quadro: a mesma malha repetida usa outra copia
        if (slots_ && chunks_[id].sf == frame_) { id = find(mix(ch, chunks_[id].sn)); if (id == ~0u) return g_why[8]++, 0; }
        Chunk& c = chunks_[id]; uint64_t marks = in.marks; if (marks != marks_) { marks_ = marks; check_++; }
        if (c.redo > 6) return g_why[7]++, 0;  // geometria que muda sempre: caminho direto
        // indices conferidos nas primeiras vezes, quando o jogo mexeu em algum recurso e de tempos em tempos
        if (c.check != check_ || c.seen < 4 || ((id + frame_) & 15) == 0) {
            c.seen = uint8_t(std::min(c.seen + 1, 4)); g_why[10]++; bool same_ix = c.src.size() == count && !memcmp(c.src.data(), ix, count * 2);
            uint16_t a = 0xFFFF, b = 0; for (uint32_t i = 0; i < count; i++) { a = std::min(a, ix[i]); b = std::max(b, ix[i]); }
            uint64_t v = Version(k, l, *s.vs, a + k.base, b + k.base); c.check = check_;
            if (!same_ix || v != c.ver) { if (c.nverts && c.frame + 600 > frame_) c.redo++; if (!Build(s, k, l, c, prim, count, ix, a, b, lyr)) { c.src.clear(); return g_why[8]++, 0; } c.ver = v; c.frame = frame_; }
        }
        if (kind == 1 && c.opaque && !vi->relative && t0 && !t0->alpha && ar.arr) kind = 0;
        if (hash_epoch_ != in.epoch || hash_vs_ != s.vs.get()) {
            hash_epoch_ = in.epoch; hash_vs_ = s.vs.get();
            if (vi->relative) hash_c_ = gpu::Hash(s.vsc.data(), vi->max_const * 16); else { uint64_t h = 7; for (uint8_t r : vi->consts) { uint64_t w[2]; memcpy(w, s.vsc[r].data(), 16); unsigned __int128 m = static_cast<unsigned __int128>(w[0] ^ 0xE7037ED1A0B428DBull) * (w[1] ^ h ^ 0x9E3779B97F4A7C15ull); h = uint64_t(m) ^ uint64_t(m >> 64); } hash_c_ = h; }
        }
        // decalques: do mesmo objeto (mesmas constantes) e no mesmo plano, sai depois de quem o jogo ja desenhou neste quadro
        uint32_t lev = 0; bool after = false;
        if (!c.over.empty()) {
            auto see = [&](Chunk& o) { if (o.uf == frame_) for (auto& u : o.use) if (u.first == hash_c_) { if (u.second == 255) after = true; else lev = std::max(lev, u.second + 1u); } };
            see(c); for (uint32_t o : c.over) see(chunks_[o]); lev = std::min(lev, uint32_t(kLevels));
        }
        auto used = [&](uint8_t l) { if (c.over.empty()) return; if (c.uf != frame_) { c.uf = frame_; c.use.clear(); } c.use.push_back({hash_c_, l}); };
        if (after && seg_ && SameTarget(k)) { used(255); return g_why[13]++, 2; }
        // Translucida que grava profundidade (vidro de porta, piso com reflexo, luz no chao): tapa o que vem depois e cobre o que veio antes, entao
        // fecha o lote e sai na ordem do jogo. A transparencia pode vir da textura, da cor do vertice ou, sem cor no vertice, de uma constante; esta
        // ultima nao se ve daqui, e so conta quando ja houve brilho ou mistura no segmento.
        if (kind == 1 && blend && !cover && seg_ && !in.fade) {
            bool sure = (t0 && (t0->soft || (t0->alpha && (!k.simple[0] || (k.simple[1] & 7) == 7)))) || (c.colored && !c.opaque), maybe = !c.colored && (!t0 || !t0->alpha);
            if (sure || (maybe && (late_n_ || mixed_))) { used(255); return g_why[12]++, 0; }
        }
        if (kind >= 2) mixed_ = true;
        if (kind >= 2) lev = 0; used(uint8_t(lev)); if (lev) kind = 1, g_why[11]++;  // decalque: depois de tudo o que esta embaixo, opaco ou nao
        // lote
        uint64_t bh = mix(mix(state_hash_, slots_ ? 0x51 : hash_c_) + lev, ar.arr ? uint64_t(kArrTex | ar.arr) << 8 | uint32_t(kind) : (uint64_t(k.tex[0][0]) << 32 ^ uint64_t(k.tex[0][1]) << 20 ^ uint64_t(k.tex[0][2]) << 8) ^ uint32_t(kind)); uint32_t b, bt = uint32_t(bh >> 20) & 4095;
        while (btab_[bt].gen == bgen_ && btab_[bt].hash != bh) bt = (bt + 1) & 4095;
        const uint32_t cn = std::max<uint32_t>(vi->relative ? vi->max_const : uint32_t(vi->consts.size()), 1u), cap = std::min(255u, kCbMax / 16 / cn); int slot = -1; bool have = btab_[bt].gen == bgen_; b = have ? btab_[bt].id : 0;
        if (have && slots_) {
            auto& cs = batches_[b].cs; for (size_t i = cs.size(), e = i > 12 ? i - 12 : 0; i-- > e;) if (cs[i].first == hash_c_) { slot = int(i); break; }
            static const int strict = Env("HP_ORDEM", 0); if ((slot < 0 && cs.size() >= cap) || (strict && seg_fade_ && b != nbatches_ - 1) || (kind == 6 && (order_[kLevels + 6].empty() || order_[kLevels + 6].back() != b))) have = false, slot = -1;
        }
        if (slots_ && slot < 0 && stage_n_ + cn * 4 > stage_.size()) stage_.resize(stage_.size() * 2);
        if (!have) {
            if (nbatches_ > 3000) return g_why[9]++, 0; Key q; if (g_prof) { q = k; memset(q.vb, 0, sizeof q.vb); q.base = uint32_t(kind); for (int i = 0; i < 4; i++) q.tex[i][3] = 0; if (ar.arr) q.tex[0][0] = kArrTex | ar.arr, q.tex[0][1] = q.tex[0][2] = 0; }
            if (g_prof && kind < 2) for (uint32_t j = nbatches_; j-- > 0;) {
                const Key& p = bkeys_[j]; if (p.base != uint32_t(kind)) continue; int w = p.vs != q.vs ? 0 : p.comb != q.comb || p.psc != q.psc ? 1 : memcmp(p.simple, q.simple, sizeof p.simple) ? 2 : memcmp(p.rs, q.rs, sizeof p.rs) ? 3 : p.tex[0][0] != q.tex[0][0] ? (q.tex[0][0] & p.tex[0][0] & kArrTex ? 4 : 5) : memcmp(p.tex, q.tex, sizeof p.tex) ? 6 : memcmp(p.tss, q.tss, sizeof p.tss) ? 7 : 8; g_bd[w]++; break; }
            if (g_prof) { if (bkeys_.size() <= nbatches_) bkeys_.resize(nbatches_ + 1); bkeys_[nbatches_] = q; }
            b = nbatches_++; if (batches_.size() < nbatches_) batches_.emplace_back(); btab_[bt] = {bh, b, bgen_}; Batch& n = batches_[b]; n.chunks.clear(); n.cs.clear(); n.nc = cn;
            // o comando sai de Open(), gravado no rascunho
            bool lo = late_on_; DrawCmd* sc = cmd_; bool so = open_; Key sk = key_; float* scc = consts_; uint32_t se = vsc_epoch_; Pipe* sp = pipe_; uint32_t spi = pipe_id_; open_ = false;
            draft_ = true; bool ok = Open(s, k); draft_ = false; DrawCmd* cc = cmd_; cmd_ = sc; open_ = so; key_ = sk; consts_ = scc; vsc_epoch_ = se; pipe_ = sp; pipe_id_ = spi; late_on_ = lo;
            if (!ok) { nbatches_--; btab_[bt].hash = 0; return g_why[9]++, 0; }
            if (static int dl = Env("HP_LOTES", 0); dl && input::g_playing) { static uint32_t f0 = frame_; if (frame_ == f0 + uint32_t(dl)) { Key z = k; memset(z.vb, 0, sizeof z.vb); z.base = 0; for (int i = 0; i < 4; i++) z.tex[i][3] = 0; const uint32_t ao = ar.arr ? kArrTex | ar.arr : z.tex[0][0]; auto H = [](const void* p, size_t n) { return uint32_t(gpu::Hash(p, n)); };
                fprintf(stderr, "[lote] k=%d lev=%u prog=%u tex0=%08X tex=%08X simple=%08X rs=%08X tss=%08X psc=%08X rt=%08X vp=%08X c=%08X nc=%d st=%d ic=%u seg=%u rel=%d\n", kind, lev, cc->pipe, ao, H(z.tex[1], 48), H(z.simple, sizeof z.simple), H(z.rs, sizeof z.rs), H(z.tss, sizeof z.tss), uint32_t(z.psc), H(&z.rt, 16), H(z.vp, 24), uint32_t(hash_c_), int(cc->nconst), l.stride, c.icount, g_segs, int(vi->relative)); 
                static std::set<uint32_t> cs; for (int i = 0; i < cc->nconst; i++) { fprintf(stderr, " %d:%08X", vi->relative ? i : vi->consts[i], H(reinterpret_cast<const float*>(cc + 1) + i * 4, 16)); } fputc('\n', stderr); } }
            cc->big = 1; cc->nattr = 0; for (int i = 0; i < l.n; i++) cc->attr[cc->nattr++] = {l.f[i].reg, l.f[i].fmt, 2, l.stride, l.f[i].out};
            if (cc->lreg) cc->attr[cc->nattr++] = {uint8_t(cc->lreg - 1), uint8_t(cc->slots ? 19 : 16), 2, l.stride, uint32_t(l.stride - 4)};
            n.cmd = draft_n_; n.size = cc->h.size; draft_n_ += cc->h.size; order_[kind == 0 ? 0 : kind == 1 ? 1 + lev : kLevels + kind].push_back(b);
        }
        if (slots_) {
            if (slot < 0) { slot = int(batches_[b].cs.size()); batches_[b].cs.push_back({hash_c_, stage_n_}); float* o = stage_.data() + stage_n_; stage_n_ += cn * 4; if (vi->relative) memcpy(o, s.vsc.data(), cn * 16); else for (uint32_t i = 0; i < vi->consts.size(); i++) memcpy(o + i * 4, s.vsc[vi->consts[i]].data(), 16); }
            cur_->tab[id] = uint8_t(slot); c.sf = frame_; Chunk& c0 = chunks_[id0]; if (id == id0) c0.sn = 1; else c0.sn++;
        }
        batches_[b].chunks.push_back({c.first, c.nverts, c.ioff, c.icount});
        if (slots_ && vis::on && s.simple[gpu::kMCountEnable >> 2] && kind == 1) {
            auto& g = vis::g;
            uint64_t dk = mix(ch, 0x5EED + id0 * 0 + seen_ix_[ch]++); if (vis::draws.size() > 20000) vis::draws.clear(); vis::Mem& m = vis::draws[dk];
            if (m.pf) { if (uint8_t r = g.res[m.pf % vis::kFr][m.po].load(std::memory_order_acquire)) m.last = r, m.pf = 0; else if (m.pf + vis::kFr - 4 < frame_) m.pf = 0; }
            if (dec_ord_ != in.ord || dec_frame_ != frame_) dec_ord_ = in.ord, dec_frame_ = frame_, decided_ = -1;
            if (in.force >= 0) decided_ = in.force;
            if (decided_ < 0) { static const int hid = Env("HP_VISH", 3), viz = Env("HP_VISV", 14); uint32_t age = frame_ - m.frame; decided_ = !m.frame || age >= uint32_t(m.last == 1 ? hid : viz + int(dk % 7)); }
            if (decided_) { m.frame = frame_; m.pf = frame_; m.po = uint16_t(in.ord); g.tested++; tests_.push_back({b, {c.first, c.nverts, c.ioff, c.icount}, (frame_ & 0xFFFF) << 16 | in.ord}); }
        } if (!seg_) { seg_ = true; seg_rt_ = k.rt; seg_zs_ = k.zs; memcpy(seg_vp_, k.vp, sizeof seg_vp_); }
        return 1;
    }
    bool SameTarget(const Key& k) const { return k.rt == seg_rt_ && k.zs == seg_zs_ && !memcmp(k.vp, seg_vp_, sizeof seg_vp_); }

    bool Build(const State& s, const Key& k, const Layout& l, Chunk& c, uint32_t prim, uint32_t count, const uint16_t* ix, uint16_t lo, uint16_t hi, uint32_t layer) {
        remap_.assign(size_t(hi - lo) + 1, ~0u); uint32_t n = 0, st = l.stride; for (uint32_t i = 0; i < count; i++) { uint32_t& m = remap_[ix[i] - lo]; if (m == ~0u) m = n++; }
        uint32_t at = (arena_n_ + st - 1) / st * st; if (at + n * st > kArena || ipool_n_ + count * 2 + 8 > kIdxPool) { full_ = true; return false; } arena_n_ = at + n * st; c.first = at / st; c.nverts = n;
        const uint8_t* base[4] = {}; uint32_t stride[4] = {}; for (int i = 0; i < 4; i++) if (l.streams >> i & 1) { stride[i] = k.vb[i][2] ? k.vb[i][2] : s.vs->stream_stride[i]; base[i] = static_cast<const uint8_t*>(kernel::HostPtr(mem::VirtualFromPhysical(k.vb[i][0]) + k.vb[i][1])) + size_t(k.base) * stride[i]; }
        c.opaque = c.colored = l.color != 0xFF; uint8_t v[256];
        for (uint32_t i = 0; i < remap_.size(); i++) { if (remap_[i] == ~0u) continue; for (int j = 0; j < l.n; j++) { const Field& f = l.f[j]; memcpy(v + f.out, base[f.stream] + size_t(lo + i) * stride[f.stream] + f.in, f.size); }
            if (c.opaque && v[l.color + 3] != 255) c.opaque = false; uint32_t ly = (layer & 0xFFFF) | uint32_t(&c - chunks_.data()) << 16; memcpy(v + st - 4, &ly, 4); memcpy(arena_ + at + size_t(remap_[i]) * st, v, st); }
        c.src.assign(ix, ix + count); uint32_t* o = ipool_.get() + ipool_n_; c.ioff = ipool_n_;
        if (prim == 6) { for (uint32_t i = 0; i < count; i++) *o++ = c.first + remap_[ix[i] - lo]; *o++ = ~0u; }
        else for (uint32_t i = 0; i + 2 < count; i += 3) { for (int j = 0; j < 3; j++) *o++ = c.first + remap_[ix[i + j] - lo]; *o++ = ~0u; }
        c.icount = uint32_t(o - ipool_.get()) - c.ioff; ipool_n_ += c.icount;
        if (!mvi_->relative) Decal(l, c, at, k.vb[l.f[0].stream][0]); else c.over.clear();
        return true;
    }
    // Um decalque (trelica na janela, cartaz na parede) fica no mesmo plano do que cobre e so aparece por vir depois. Como a fusao troca a ordem,
    // quem cai sobre um pedaco ja visto do mesmo buffer ganha um nivel a mais e sai depois. Feito uma vez por pedaco.
    void Decal(const Layout& l, Chunk& c, uint32_t at, uint32_t vb) {
        uint32_t me = uint32_t(&c - chunks_.data()); for (uint32_t o : c.over) { auto& v = chunks_[o].over; v.erase(std::remove(v.begin(), v.end(), me), v.end()); } c.over.clear();
        c.planar = 0; c.vb = vb; if (l.f[0].reg || l.f[0].fmt != 3 || c.nverts < 3) return;
        const uint8_t* v = arena_ + at + l.f[0].out; auto P = [&](uint32_t i, float* p) { memcpy(p, v + size_t(i) * l.stride, 12); }; float a[3], b[3], p[3]; P(0, a); for (int j = 0; j < 3; j++) c.lo[j] = c.hi[j] = a[j];
        for (uint32_t i = 1; i < c.nverts; i++) { P(i, p); for (int j = 0; j < 3; j++) { c.lo[j] = std::min(c.lo[j], p[j]); c.hi[j] = std::max(c.hi[j], p[j]); } }
        float big = 0, size = std::max({c.hi[0] - c.lo[0], c.hi[1] - c.lo[1], c.hi[2] - c.lo[2]}), eps = size * 0.004f + 1e-4f;
        for (uint32_t i = 1; i + 1 < std::min(c.nverts, 24u); i++) { P(i, b); P(i + 1, p); float u[3], w[3], n[3]; for (int j = 0; j < 3; j++) u[j] = b[j] - a[j], w[j] = p[j] - a[j]; n[0] = u[1] * w[2] - u[2] * w[1]; n[1] = u[2] * w[0] - u[0] * w[2]; n[2] = u[0] * w[1] - u[1] * w[0]; float m = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (m > big) { big = m; for (int j = 0; j < 3; j++) c.n[j] = n[j] / m; } }
        if (big > 0) { c.d = c.n[0] * a[0] + c.n[1] * a[1] + c.n[2] * a[2]; c.planar = 1; for (uint32_t i = 0; i < c.nverts && c.planar; i++) { P(i, p); if (std::fabs(c.n[0] * p[0] + c.n[1] * p[1] + c.n[2] * p[2] - c.d) > eps) c.planar = 0; } }
        for (Chunk& o : chunks_) {
            if (&o == &c || o.vb != vb || !o.nverts) continue; bool out = false; for (int j = 0; j < 3; j++) out |= o.hi[j] < c.lo[j] - eps || o.lo[j] > c.hi[j] + eps; if (out) continue;
            bool on = !memcmp(o.lo, c.lo, 12) && !memcmp(o.hi, c.hi, 12) && o.nverts == c.nverts;
            if (!on && c.planar && o.planar) { float q = c.n[0] * o.n[0] + c.n[1] * o.n[1] + c.n[2] * o.n[2]; if (q > 0.999f && std::fabs(o.d - c.d) < eps) { int x = std::fabs(c.n[0]) > 0.6f ? 1 : 0, y = std::fabs(c.n[2]) > 0.6f ? 1 : 2; if (std::fabs(c.n[1]) > 0.6f) x = 0, y = 2; auto ov = [&](int j) { return std::min(o.hi[j], c.hi[j]) - std::max(o.lo[j], c.lo[j]); }; float ox = ov(x), oy = ov(y); on = ox > eps && oy > eps && ox * oy > 0.75f * std::min((c.hi[x] - c.lo[x]) * (c.hi[y] - c.lo[y]), (o.hi[x] - o.lo[x]) * (o.hi[y] - o.lo[y])); } }
            if (on) { c.over.push_back(uint32_t(&o - chunks_.data())); o.over.push_back(me); }
        }
    }

    void Segment() { g_segs++;  // fecha o segmento: emite os lotes e o que foi adiado
        Cut(); if (!seg_) return; late_on_ = false;
        g_why[16]++; for (int i = 0; i < kLevels + 8; i++) g_why[17 + (!i ? 0 : i <= kLevels + 1 ? 1 : i - kLevels)] += uint32_t(order_[i].size());
        static const bool sort = Env("HP_SORT", 1); for (auto& o : order_) {
            // dentro de um nivel a ordem nao muda a imagem (fora dos transparentes por objeto): programa e texturas iguais juntos
            if (sort && !seg_fade_ && &o != &order_[kLevels + 6] && o.size() > 2) std::stable_sort(o.begin(), o.end(), [&](uint32_t x, uint32_t y) { auto* p = reinterpret_cast<const DrawCmd*>(drafts_.data() + batches_[x].cmd); auto* q = reinterpret_cast<const DrawCmd*>(drafts_.data() + batches_[y].cmd); if (p->pipe != q->pipe) return p->pipe < q->pipe; return memcmp(p->tex, q->tex, sizeof p->tex) < 0; });
            for (uint32_t b : o) {
                Batch& n = batches_[b]; uint32_t rb = uint32_t(n.chunks.size() * sizeof(Ref)); DrawCmd* c = Put<DrawCmd>(kDraw, n.size - uint32_t(sizeof(DrawCmd)) + rb); if (!c) break;
                uint32_t z = c->h.size; memcpy(c, drafts_.data() + n.cmd, n.size); c->h.size = z; c->nref = uint32_t(n.chunks.size()); c->refs = n.size; memcpy(reinterpret_cast<uint8_t*>(c) + n.size, n.chunks.data(), rb);
                if (c->slots) { Frame& f = *cur_; uint32_t cb = (f.cb_n + 255) & ~255u, z = n.nc * 16, need = cb + z * uint32_t(n.cs.size()); if (f.cb.size() < need + kCbMax) f.cb.resize(need * 3 / 2 + kCbMax); for (size_t i = 0; i < n.cs.size(); i++) memcpy(f.cb.data() + cb + i * z, stage_.data() + n.cs[i].second, z); f.cb_n = need; c->cb = cb; }
                n.out = c; Commit();
            }
            o.clear();
        }
        // testes de visibilidade: o mesmo pedaco outra vez, sem cor nem profundidade, contra a cena solida ja pronta
        for (const Test& t : tests_) {
            Batch& n = batches_[t.batch]; if (!n.out) continue; uint32_t hz = n.size; DrawCmd* c = Put<DrawCmd>(kDraw, hz - uint32_t(sizeof(DrawCmd)) + uint32_t(sizeof(Ref))); if (!c) break;
            uint32_t z = c->h.size; memcpy(c, n.out, hz); c->h.size = z; c->nref = 1; c->refs = hz; memcpy(reinterpret_cast<uint8_t*>(c) + hz, &t.ref, sizeof(Ref)); c->r.cw = 0; c->r.zwrite = 0; c->r.blend = 0; c->query = t.query; Commit();
        }
        tests_.clear();
        for (uint32_t at = 0; at < late_n_;) { Hdr* h = reinterpret_cast<Hdr*>(late_.data() + at); void* c = Put<DrawCmd>(kDraw, h->size - uint32_t(sizeof(DrawCmd))); if (!c) break; memcpy(c, h, h->size); Commit(); at += h->size; }
        late_n_ = 0; nbatches_ = 0; stage_n_ = 0; draft_n_ = 0; bgen_++; seg_ = false; mixed_ = false;
    }

    // estado da gravacao
    struct PageInfo { uint64_t hash = 0; uint32_t check = 0, frame = 0, ver = 0; };
    struct StreamUse { uint8_t n; bool dyn; uint32_t stride, at; };
    
    uint32_t gw_ = 640, gh_ = 480; Frame fr_[kFrames]; Frame* cur_ = &fr_[0]; uint32_t pend_ = 0, since_ = 0; bool open_ = false; DrawCmd* cmd_ = nullptr; Key key_; float* consts_ = nullptr; uint32_t vsc_epoch_ = 0; uint32_t dyn_base_ = 0;
    Attr attr_[10]; uint8_t nattr_ = 0; StreamUse stream_[4]; int streams_ = 0; Pipe* pipe_ = nullptr; uint32_t pipe_id_ = 0; uint32_t frame_ = 1, verify_tex_ = 0, check_ = 1; uint64_t marks_ = 0;
    std::vector<PageInfo> page_ = std::vector<PageInfo>(kPages); std::vector<uint32_t> pages_; std::mutex page_lock_; std::vector<std::pair<uint32_t, std::vector<uint8_t>>> page_queue_;
    std::unordered_map<uint64_t, TexSlot> tex_; uint32_t next_tex_ = 0; std::unordered_map<uint32_t, uint32_t> known_rt_; std::unordered_map<const void*, std::unique_ptr<VsInfo>> infos_;
    std::array<std::unique_ptr<Pipe>, 512> pipes_; uint32_t npipes_ = 0; std::unordered_map<uint64_t, uint32_t> pipe_ids_;
    bool mixed_ = false;  // o segmento ja tem brilho ou mistura
    uint32_t dec_ord_ = 0, dec_frame_ = 0; int decided_ = -1; uint32_t seg_fade_ = 0, raw_zw_ = 0, raw_fade_ = 0; bool full_ = false, merge_ = Env("HP_MERGE", 1) != 0; bool seg_ = false, late_on_ = false, draft_ = false; uint32_t seg_rt_ = 0, seg_zs_ = 0, seg_vp_[6]; std::vector<uint8_t> late_ = std::vector<uint8_t>(1u << 20), drafts_ = std::vector<uint8_t>(3u << 20); uint32_t late_n_ = 0, draft_n_ = 0;
    static constexpr int kLevels = 24; std::vector<uint32_t> order_[kLevels + 8];  // opacos por nivel (4), recortados por nivel (4), demais tipos
     std::vector<Batch> batches_; uint32_t nbatches_ = 0; std::vector<Chunk> chunks_; std::vector<uint32_t> remap_; uint64_t arena_n_ = 0; TexHit hits_[512]; std::vector<Key> bkeys_;
    Key live_{}; const void* raw_ps_ = nullptr; uint32_t raw_count_ = 0, raw_rs_[11] = {}, raw_tss_[4][gpu::kTssBumpEnvMat00] = {}, raw_tex_[4] = {}, raw_rt_ = 0, raw_zs_ = 0, raw_zh_ = 0, raw_pc_[17] = {}; bool use0_ = false, raw_t0_ = false; uint64_t state_hash_ = 0;
    struct Slot { uint64_t hash = 0; uint32_t id = 0, gen = 0; }; std::vector<Slot> ctab_ = std::vector<Slot>(1u << 16), btab_ = std::vector<Slot>(1u << 12); uint32_t cgen_ = 1, bgen_ = 1, ipool_n_ = 0; std::unique_ptr<uint32_t[]> ipool_{new uint32_t[kIdxPool]}; const VsInfo* mvi_ = nullptr; const Layout* ml_ = nullptr; const void* mvs_ = nullptr;
    std::vector<ArrInfo> arrays_ = std::vector<ArrInfo>(1); std::unordered_map<const void*, std::unique_ptr<Layout>> layouts_; uint32_t hash_epoch_ = 0; const void* hash_vs_ = nullptr; uint64_t hash_c_ = 0; uint32_t g_resets = 0;
    std::mutex m_; std::condition_variable cv_; int ready_ = 0; std::atomic<uint64_t> rec_{0}, done_{0};

    static void Pointer(const Attr& a, const void* o) {
        auto P = [&](int cn, GLenum t, bool nm) { pVertexAttribPointer(a.reg, cn, t, nm, a.stride, o); };
        switch (a.fmt) { case 1: case 2: case 3: case 4: P(a.fmt, GL_FLOAT, false); break; case 5: P(4, GL_UNSIGNED_BYTE, true); break; case 6: pVertexAttribIPointer(a.reg, 1, GL_UNSIGNED_INT, a.stride, o); break; case 7: P(2, GL_SHORT, true); break; case 8: P(4, GL_SHORT, true); break;
                case 9: P(2, GL_SHORT, false); break; case 10: P(4, GL_SHORT, false); break; case 11: P(1, GL_UNSIGNED_BYTE, true); break; case 12: P(3, GL_UNSIGNED_BYTE, true); break; case 13: P(3, GL_SHORT, true); break; case 14: P(2, GL_UNSIGNED_BYTE, true); break; case 15: P(1, GL_SHORT, true); break; case 16: P(1, GL_UNSIGNED_SHORT, false); break; case 17: pVertexAttribIPointer(a.reg, 4, GL_UNSIGNED_BYTE, a.stride, o); break; case 18: pVertexAttribIPointer(a.reg, 4, GL_UNSIGNED_SHORT, a.stride, o); break; case 19: P(2, GL_UNSIGNED_SHORT, false); break; }
    }
    // ---------------------------------------------------------------- thread de desenho
    SDL_Window* win_ = nullptr; SDL_GLContext ctx_ = nullptr; uint8_t* mirror_ = nullptr; uint8_t* arena_ = nullptr; GLuint avbo_ = 0; std::vector<GLuint> arrs_; GLuint vbo_ = 0, dyn_[kFrames] = {}; bool border_ = false;
    int ow_ = 640, oh_ = 480, rot_ = 0; float scale_ = 1;
    struct RtTex { GLuint tex = 0; uint32_t w = 0, h = 0; bool r565 = false, side = false, read = false, used = false, mip = false; int good = 0, last = -1, front = -1; uint64_t seen = 0; GLuint st[3] = {}; };  // de side em diante: thread "passes"
    std::unordered_map<uint32_t, RtTex> rts_; std::unordered_map<uint32_t, GLuint> zss_; std::unordered_map<uint64_t, GLuint> fbos_;
    std::vector<GLuint> texs_; std::unordered_map<uint32_t, GLuint> samplers_; GLuint blit_ = 0, movie_ = 0; GLint blit_m_ = -1, blit_sw_ = -1; uint64_t shown_ = 0; int prof_n_ = 0; bool finish_ = false; GLsync sync_[kFrames] = {};
    // sombra do estado GL
    uint64_t c_fbo_ = ~0ull; uint32_t c_pipe_ = ~0u; Raster c_r_; bool c_rv_ = false; GLuint c_tex_[4] = {}, c_samp_[4] = {}; Attr c_attr_[16]; uint16_t c_en_ = 0; float c_fogc_[4]; int c_f_ = -1;

    bool Start() {
        if (SDL_InitSubSystem(SDL_INIT_VIDEO)) { LOGE("video: %s", SDL_GetError()); return false; }
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0); SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0); SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
        int w = Env("HP_W", 0), h = Env("HP_H", 0); uint32_t fl = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN; if (!w || !h) { w = 640; h = 480; fl |= SDL_WINDOW_FULLSCREEN_DESKTOP; }
        win_ = SDL_CreateWindow("Harry Potter", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, fl); if (!win_) { LOGE("janela: %s", SDL_GetError()); return false; }
        ctx_ = SDL_GL_CreateContext(win_); if (!ctx_) { LOGE("contexto: %s", SDL_GetError()); return false; }
        SDL_ShowCursor(0); SDL_GL_SetSwapInterval(Env("HP_VSYNC", 1)); SDL_GL_GetDrawableSize(win_, &ow_, &oh_);
#define X(n) p##n = reinterpret_cast<decltype(p##n)>(SDL_GL_GetProcAddress("gl" #n)); if (!p##n) { LOGE("falta gl" #n); return false; }
        GLF(X)
#undef X
        std::string ext = reinterpret_cast<const char*>(pGetString(GL_EXTENSIONS)); LOGR("gles: %s, %s, tela %dx%d", pGetString(GL_RENDERER), pGetString(GL_VERSION), ow_, oh_);
        if (Env("HP_GLINFO", 0)) LOGR("gles: %s", ext.c_str());
        border_ = ext.find("texture_border_clamp") != std::string::npos; rot_ = Env("HP_ROT", oh_ > ow_ ? 90 : 0); { bool side = rot_ == 90 || rot_ == 270; app::SetOutput(side ? oh_ : ow_, side ? ow_ : oh_); }
        
        { GLint mx = 0, al = 0; pGetIntegerv(GL_MAX_UNIFORM_BLOCK_SIZE, &mx); pGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &al); slots_ = Env("HP_BLOCO", 1) && mx >= 16384 && al <= 256; kCbMax = uint32_t(std::min({mx, 65536, Env("HP_BLOCOKB", 64) * 1024})); g_cb_vec = kCbMax / 16; pGenBuffers(kFrames, cbo_); pGenTextures(kFrames, tbt_);
            for (GLuint t : tbt_) { pActiveTexture(GL_TEXTURE4); pBindTexture(GL_TEXTURE_2D, t); pPixelStorei(GL_UNPACK_ALIGNMENT, 4); pTexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, 256, 160, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr); pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0); } pActiveTexture(GL_TEXTURE0); LOGR("gles: bloco de constantes %d (max %d, alinhamento %d)", int(slots_), mx, al); }
        pGenBuffers(1, &vbo_); pBindBuffer(GL_ARRAY_BUFFER, vbo_);
        auto storage = reinterpret_cast<void (*)(GLenum, GLsizeiptr, const void*, GLbitfield)>(ext.find("GL_EXT_buffer_storage") != std::string::npos ? SDL_GL_GetProcAddress("glBufferStorageEXT") : nullptr);
        if (storage && Env("HP_PERSIST", 1)) {
            const GLbitfield b = GL_MAP_WRITE_BIT | 0x40 /*PERSISTENT*/ | 0x80 /*COHERENT*/; storage(GL_ARRAY_BUFFER, kRam, nullptr, b); mirror_ = static_cast<uint8_t*>(pMapBufferRange(GL_ARRAY_BUFFER, 0, kRam, b));
        }
        if (mirror_ && merge_) {
            const GLbitfield b = GL_MAP_WRITE_BIT | 0x40 | 0x80; pGenBuffers(1, &avbo_); pBindBuffer(GL_ARRAY_BUFFER, avbo_); storage(GL_ARRAY_BUFFER, kArena, nullptr, b); arena_ = static_cast<uint8_t*>(pMapBufferRange(GL_ARRAY_BUFFER, 0, kArena, b));
        }
        if (!arena_) merge_ = false;
        if (!mirror_) { pDeleteOld(); pGenBuffers(1, &vbo_); pBindBuffer(GL_ARRAY_BUFFER, vbo_); pBufferData(GL_ARRAY_BUFFER, kRam, nullptr, GL_DYNAMIC_DRAW); }
        LOGR("gles: espelho %s", mirror_ ? "persistente" : "por copia");
        pGenBuffers(kFrames, dyn_);
        for (int i = 0; i < kFrames; i++) { fr_[i].idx.reset(new uint16_t[kIdxRing]); fr_[i].idx32.reset(new uint32_t[kIdx32]); fr_[i].dyn.reset(new uint8_t[kDynRing]); }
        pEnable(GL_PRIMITIVE_RESTART_FIXED_INDEX); pPixelStorei(GL_UNPACK_ALIGNMENT, 1); pEnable(GL_SCISSOR_TEST);
        LoadPrograms();
        blit_ = Link("#version 300 es\nprecision highp float; uniform vec4 m[2]; out vec2 uv; void main() { vec2 p = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1)); uv = p; vec2 q = p * 2.0 - 1.0; gl_Position = vec4(dot(m[0].xy, q), dot(m[1].xy, q), 0.0, 1.0); }",
                     "#version 300 es\nprecision mediump float; uniform sampler2D t; uniform float sw; in highp vec2 uv; out vec4 o; void main() { vec4 c = texture(t, uv); o = vec4(sw > 0.5 ? c.bgr : c.rgb, 1.0); }");
        blit_m_ = pGetUniformLocation(blit_, "m"); blit_sw_ = pGetUniformLocation(blit_, "sw");
        return blit_ != 0;
    }
    void pDeleteOld() {}

    void Run() {
        pthread_setname_np(pthread_self(), "render"); OffGuestCore();
        g_prof = Env("HP_PROF", 0); scale_ = Env("HP_SCALE", 100) / 100.f; finish_ = Env("HP_FINISH", 0); bool ok = Start(); if (ok) StartSwapper(); { std::lock_guard l(m_); ready_ = ok ? 1 : -1; } cv_.notify_all(); if (!ok) return;
        for (;;) {
            int n = int(done_ % kFrames); Frame& f = fr_[n]; uint32_t at = 0; bool end = false; uint32_t idx = 0, dyn = 0;
            uint64_t w0 = Tick(); if (sync_[n]) { pClientWaitSync(sync_[n], GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000ull); pDeleteSync(sync_[n]); sync_[n] = nullptr; }
            // indices e vertices soltos do quadro vao de uma vez: o quadro precisa estar fechado
            uint64_t w1 = Tick(); { std::unique_lock l(m_); cv_.wait(l, [&] { return rec_ > done_; }); }
            g_w[0] += w1 - w0; g_w[1] += Tick() - w1;
            (void)idx; (void)dyn;
            auto t = Clock::now(); uint64_t swap = 0;
            Lap lp;
            pBindBuffer(GL_ARRAY_BUFFER, dyn_[n]); pBufferData(GL_ARRAY_BUFFER, std::max<uint32_t>(f.dyn_n, 16), f.dyn.get(), GL_STREAM_DRAW);
            { std::lock_guard l(page_lock_); if (!page_queue_.empty()) { pBindBuffer(GL_ARRAY_BUFFER, vbo_); for (auto& [p, b] : page_queue_) pBufferSubData(GL_ARRAY_BUFFER, GLintptr(p) * kPage, kPage, b.data()); page_queue_.clear(); } }
            if (f.cb_n) { pBindBuffer(GL_UNIFORM_BUFFER, cbo_[n]); pBufferData(GL_UNIFORM_BUFFER, f.cb_n + kCbMax, f.cb.data(), GL_STREAM_DRAW); pActiveTexture(GL_TEXTURE4); pBindTexture(GL_TEXTURE_2D, tbt_[n]); pPixelStorei(GL_UNPACK_ALIGNMENT, 4); pTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, int(std::min(160u, (f.tab_n + 255) / 256)), GL_RED_INTEGER, GL_UNSIGNED_BYTE, f.tab.data()); pActiveTexture(GL_TEXTURE0); }
            while (!qout_.empty()) {
                GLuint ok = 0, v = 0; pGetQueryObjectuiv(qout_.front().first, GL_QUERY_RESULT_AVAILABLE, &ok); if (!ok) break; pGetQueryObjectuiv(qout_.front().first, GL_QUERY_RESULT, &v);
                uint32_t k = qout_.front().second; auto& x = vis::g.res[(k >> 16) % vis::kFr][k & 0xFFFF]; if (v) x.store(2, std::memory_order_release); else if (x.load(std::memory_order_relaxed) != 2) x.store(1, std::memory_order_release); qfree_.push_back(qout_.front().first); qout_.pop_front();
            }
            memset(c_attr_, 0xFF, sizeof c_attr_); c_f_ = n; f.idx32_n = 0; lp.At(kPBuf);
            while (!end && at < f.written.load(std::memory_order_acquire)) {
                Hdr* h = reinterpret_cast<Hdr*>(f.bytes.get() + at); at += h->size;
                switch (h->op) {
                    case kDraw: { DrawCmd& d = *reinterpret_cast<DrawCmd*>(h); for (int i = 0; i < 4; i++) if (d.rtex >> i & 1) d.tex[i] = Latest(d.tex[i]); Variant(d.rt); DoDraw(d, n); break; }
                    case kClear: { Lap l; ClearCmd& k = *reinterpret_cast<ClearCmd*>(h); Variant(k.rt); DoClear(k); l.At(kPClear); break; }
                    case kTexUp: { Lap l; DoTex(*reinterpret_cast<TexCmd*>(h)); l.At(kPUp); break; }
                    case kTexFree: { uint32_t id = reinterpret_cast<uint32_t*>(h + 1)[0]; if (id < texs_.size() && texs_[id]) { pDeleteTextures(1, &texs_[id]); texs_[id] = 0; memset(c_tex_, 0, sizeof c_tex_); } break; }
                    case kFinish: pFinish(); break;
                    case kPresent: { PresentCmd& k = *reinterpret_cast<PresentCmd*>(h); k.data = Latest(k.data); swap = DoPresent(k); } break;
                    case kEnd: end = true; break;
                }
            }
            sync_[n] = pFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            if (g_prof && ++prof_n_ == 60) {
                { static uint64_t gc = 0, uc = 0; uint64_t g = g_calls; fprintf(stderr, "[cham] glDraw=%.0f lotes=%.0f indices=%.0f/quadro\n", (g - gc) / 60., g_nl / 60., g_ni / 60.); gc = g; g_nl = g_ni = 0; }
                { int wait = 0, bad = 0; for (uint32_t i = 0; i < npipes_; i++) if (auto* q = pipes_[i].get(); q && q->tried && !q->prog) (q->linked ? wait : bad)++; fprintf(stderr, "[prog] %u, prontos sem uso %d, sem programa %d\n", unsigned(npipes_), wait, bad); }
                fprintf(stderr, "[passes] envios %.1f desenhos %.1f limpezas %.1f espera %.2f ms/quadro\n", snum_ / 60., sdrw_ / 60., sclr_ / 60., swait_); snum_ = 0; sdrw_ = sclr_ = 0; swait_ = 0;
                fprintf(stderr, "[fbo]"); for (auto& [k, e] : bind_ms_) if (e.first > 0.15) fprintf(stderr, " %07X>%07X %.2f(%d)", unsigned(k >> 32), unsigned(k), e.first, e.second); fputc('\n', stderr); bind_ms_.clear();
                fprintf(stderr, "[esp] gpu=%.2f semquadro=%.2f troca=%.2f jogo=%.2f | grava parada=%.2f jogo esperando grava=%.2f ms/quadro\n", g_w[0].exchange(0) / 6e7, g_w[1].exchange(0) / 6e7, g_w[2].exchange(0) / 6e7, g_w[3].exchange(0) / 6e7, g_relay_idle_ns.exchange(0) / 6e7, g_relay_wait_ns.exchange(0) / 6e7);
                static const char* nm[] = {"buf", "fbo", "uni", "tex", "ras", "attr", "draw", "clear", "up", "pres"}; char b[1200]; int o = 0; double f = 1e3 / 24e6 / 60;
                for (int i = 0; i < kPN; i++) o += snprintf(b + o, sizeof b - o, "%s=%.2f ", nm[i], g_pt[i] * f), g_pt[i] = 0;
                static const char* bn[] = {"vs", "comb", "simple", "rs", "tex", "tss", "rt", "vp", "vb", "base", "const", "corte"}; for (int i = 0; i < 12; i++) if (g_brk[i]) o += snprintf(b + o, sizeof b - o, "%s:%u ", bn[i], g_brk[i] / 60), g_brk[i] = 0;
                o += snprintf(b + o, sizeof b - o, "| "); for (int i = 0; i < 24; i++) if (g_why[i]) o += snprintf(b + o, sizeof b - o, i < 16 ? "n%d:%.1f " : i == 16 ? "seg%d:%.1f " : i < 23 ? "k%d:%.1f " : "x%d:%.1f ", i < 17 ? i : i - 17, g_why[i] / 60.), g_why[i] = 0;
                static const char* dn[] = {"vs", "comb", "simple", "rs", "arr", "solo", "tex1", "tss", "const"}; for (int i = 0; i < 9; i++) if (g_bd[i]) o += snprintf(b + o, sizeof b - o, "d-%s:%.1f ", dn[i], g_bd[i] / 60.), g_bd[i] = 0;
                for (int i = 0; i < 16; i++) if (g_ops[i]) o += snprintf(b + o, sizeof b - o, "op%X:%.1f ", i, g_ops[i] / 60.), g_ops[i] = 0;
                fprintf(stderr, "[gl] %s\n", b); prof_n_ = 0;
            }
            g_gl_ns += Ns(t) - swap; g_swap_ns += swap; g_presents++;
            { std::lock_guard l(m_); done_++; } cv_.notify_all();
        }
    }

    GLuint Fbo(const RtRef& r, bool& fresh) {
        uint64_t key = uint64_t(r.color) << 32 | r.depth; auto it = fbos_.find(key); if (it != fbos_.end()) { auto& t = rts_[r.color]; if (t.w == r.w && t.h == r.h) return it->second; for (auto j = fbos_.begin(); j != fbos_.end();) { if (j->first >> 32 == r.color) { pDeleteFramebuffers(1, &j->second); j = fbos_.erase(j); } else ++j; } }
        fresh = true; RtTex& t = rts_[r.color];
        if (!t.tex || t.w != r.w || t.h != r.h) {
            if (t.last >= 0) { SideSend(); SideWait(); for (GLuint& x : t.st) { if (x) pDeleteTextures(1, &x); x = 0; } memset(c_tex_, 0, sizeof c_tex_); t.last = t.front = -1; } t.side = t.used = t.mip = false; t.good = 0;  // tamanho novo: as copias da thread nao servem
            if (!t.tex) pGenTextures(1, &t.tex); t.w = r.w; t.h = r.h; t.r565 = r.cfmt == 0x05 || r.cfmt == 0x11; pActiveTexture(GL_TEXTURE0); pBindTexture(GL_TEXTURE_2D, t.tex); c_tex_[0] = 0;
            pTexImage2D(GL_TEXTURE_2D, 0, t.r565 ? GL_RGB565 : GL_RGBA8, SW(r.w), SW(r.h), 0, t.r565 ? GL_RGB : GL_RGBA, t.r565 ? GL_UNSIGNED_SHORT_5_6_5 : GL_UNSIGNED_BYTE, nullptr);
            pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0); pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            if (Env("HP_PASSLOG", 0)) LOGR("gles: alvo %08X %ux%u fmt %02X z %08X", r.color, r.w, r.h, r.cfmt, r.depth);
        }
        GLuint f; pGenFramebuffers(1, &f); pBindFramebuffer(GL_FRAMEBUFFER, f); pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
        if (r.depth) { GLuint& z = zss_[r.depth]; if (!z) { pGenRenderbuffers(1, &z); pBindRenderbuffer(GL_RENDERBUFFER, z); pRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, SW(r.w), SW(r.h)); } pFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, z); }
        if (pCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) LOGE("gles: FBO incompleto %08X/%08X", r.color, r.depth);
        fbos_[key] = f; return f;
    }
    int SW(int v) const { return int(v * scale_ + 0.5f); }
    void Bind(const RtRef& r) {
        uint64_t key = uint64_t(r.color) << 32 | r.depth; if (key == c_fbo_) return;
        // o fundo do quadro anterior nao interessa: poupa a leitura do bloco
        if (c_fbo_ != ~0ull && (c_fbo_ & 0xFFFFFFFF) && uint32_t(c_fbo_ >> 32) != r.color && false) { const GLenum a[] = {GL_DEPTH_STENCIL_ATTACHMENT}; pInvalidateFramebuffer(GL_FRAMEBUFFER, 1, a); }
        uint32_t was = c_fbo_ == ~0ull ? 0 : uint32_t(c_fbo_ >> 32); auto t0 = g_prof ? Clock::now() : Clock::time_point{}; bool fresh = false; GLuint f = Fbo(r, fresh); if (RtTex& t = rts_[r.color]; t.read) { t.read = false; SideWait(); } pBindFramebuffer(GL_FRAMEBUFFER, f); c_fbo_ = key; c_rv_ = false;
        if (g_prof) { auto& e = bind_ms_[uint64_t(was) << 32 | r.color]; e.first += Ns(t0) / 6e7; e.second++; }
    }

    std::map<uint64_t, std::pair<double, int>> bind_ms_;  // HP_PROF: tempo de cada troca de destino, de -> para
    void DoClear(const ClearCmd& c) {
        if (SideClear(c)) return; SideSend();
        Bind(c.rt); if (c.w <= 0 || c.h2 <= 0) return;
        GLbitfield m = 0; if (c.flags & 0xF0) { m |= GL_COLOR_BUFFER_BIT; pClearColor(c.c[0], c.c[1], c.c[2], c.c[3]); pColorMask(c.flags >> 4 & 1, c.flags >> 5 & 1, c.flags >> 6 & 1, c.flags >> 7 & 1); }
        if (c.flags & 1 && c.rt.depth) { m |= GL_DEPTH_BUFFER_BIT; pDepthMask(1); pClearDepthf(c.z); } if (c.flags & 2 && c.rt.depth) { m |= GL_STENCIL_BUFFER_BIT; pClearStencil(int(c.st)); }
        pScissor(SW(c.x), SW(c.y), SW(c.w), SW(c.h2)); pClear(m); c_rv_ = false;
    }

    // todos os niveis de uma textura para a camada do arranjo, esticada para o lado da classe
    void ToArray(TexCmd& c) {
        int side = ClassSide(c.cls), levels = ClassLevels(c.cls); bool al = c.cls & 1; if (arrs_.size() <= c.a.arr) arrs_.resize(c.a.arr + 1u); GLuint& t = arrs_[c.a.arr]; pActiveTexture(GL_TEXTURE0); memset(c_tex_, 0, sizeof c_tex_);
        if (!t) { pGenTextures(1, &t); pBindTexture(GL_TEXTURE_2D_ARRAY, t); for (int l = 0; l < levels; l++) pTexImage3D(GL_TEXTURE_2D_ARRAY, l, al ? GL_RGBA8 : GL_RGB565, std::max(ClassW(c.cls) >> l, 1), std::max(ClassH(c.cls) >> l, 1), ClassLayers(c.cls), 0, al ? GL_RGBA : GL_RGB, al ? GL_UNSIGNED_BYTE : GL_UNSIGNED_SHORT_5_6_5, nullptr); pTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, levels - 1); }
        else pBindTexture(GL_TEXTURE_2D_ARRAY, t);
        auto lg = [](uint32_t v) { return 31 - __builtin_clz(v); }; int sh = std::max(lg(uint32_t(side)) - lg(c.d.width), lg(uint32_t(side)) - lg(c.d.height)); std::vector<uint8_t> lv; std::vector<uint32_t> img, out; std::vector<uint16_t> o16; uint32_t pitch; int have = -1; uint32_t w = 1, h = 1;
        for (int l = 0; l < levels; l++) {
            int k = std::min(std::max(l - sh, 0), int(c.d.levels) - 1), T = std::max(ClassW(c.cls) >> l, 1), U = std::max(ClassH(c.cls) >> l, 1);
            if (k != have) { have = k; w = std::max(c.d.width >> k, 1u); h = std::max(c.d.height >> k, 1u); img.resize(size_t(w) * h); gpu::DecodeLevel(c.d, uint32_t(k), 0, c.raw, c.pal, lv, pitch);
                if (c.d.format == 0x0C) { std::vector<uint16_t> t16(size_t(w) * h); Dxt1(lv.data(), w, h, t16.data(), al); for (size_t i = 0; i < t16.size(); i++) { uint32_t v = t16[i], R = v >> 11, G = al ? (v >> 6 & 31) << 1 | (v >> 10 & 1) : v >> 5 & 63, B = al ? v >> 1 & 31 : v & 31; img[i] = (R << 3 | R >> 2) | (G << 2 | G >> 4) << 8 | (B << 3 | B >> 2) << 16 | (al && !(v & 1) ? 0u : 255u << 24); } }
                else if (gpu::Format(c.d.format).compressed) Dxt35(lv.data(), w, h, img.data(), c.d.format == 0x0F); else for (size_t i = 0; i < img.size() && i * 4 + 3 < lv.size(); i++) img[i] = uint32_t(lv[i * 4 + 2] | lv[i * 4 + 1] << 8 | lv[i * 4] << 16 | lv[i * 4 + 3] << 24); }
            const uint32_t* px = img.data();
            if (int(w) != T || int(h) != U) {
                out.resize(size_t(T) * U);
                auto pos = [](int i, int T, int n, bool wrap, int& a, int& b, int& f) { int v = ((2 * i + 1) * n * 128) / T - 128; a = v >> 8; f = v & 255; b = a + 1; if (wrap) { a = (a + n) % n; b = b % n; } else { a = std::max(a, 0); b = std::min(b, n - 1); } };
                for (int y = 0; y < U; y++) { int y0, y1, fy; pos(y, U, int(h), c.wrap >> 1 & 1, y0, y1, fy); for (int x = 0; x < T; x++) { int x0, x1, fx; pos(x, T, int(w), c.wrap & 1, x0, x1, fx);
                    uint32_t p[4] = {img[size_t(y0) * w + x0], img[size_t(y0) * w + x1], img[size_t(y1) * w + x0], img[size_t(y1) * w + x1]}; uint32_t r = 0; for (int s = 0; s < 32; s += 8) { uint32_t u = (p[0] >> s & 255) * (256 - fx) + (p[1] >> s & 255) * fx, v = (p[2] >> s & 255) * (256 - fx) + (p[3] >> s & 255) * fx; r |= ((u * (256 - fy) + v * fy + 32768) >> 16) << s; } out[size_t(y) * T + x] = r; } }
                px = out.data();
            }
            if (!al) { o16.resize(size_t(T) * U); for (size_t i = 0; i < o16.size(); i++) { uint32_t v = px[i]; o16[i] = uint16_t((v & 0xF8) << 8 | (v >> 5 & 0x7E0) | (v >> 19 & 31)); } px = reinterpret_cast<const uint32_t*>(o16.data()); }
            pTexSubImage3D(GL_TEXTURE_2D_ARRAY, l, 0, 0, c.a.layer, T, U, 1, al ? GL_RGBA : GL_RGB, al ? GL_UNSIGNED_BYTE : GL_UNSIGNED_SHORT_5_6_5, px);
        }
        free(c.raw); free(c.pal);
    }
    void DoTex(TexCmd& c) {
        if (c.a.arr) { ToArray(c); return; }
        if (texs_.size() <= c.id) texs_.resize(c.id + 256); GLuint& t = texs_[c.id]; if (t) pDeleteTextures(1, &t); pGenTextures(1, &t); GLenum tg = c.d.cube ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
        pActiveTexture(GL_TEXTURE0); pBindTexture(tg, t); c_tex_[0] = 0; for (auto& x : c_tex_) x = 0;
        if (g_prof) fprintf(stderr, "tex %u %ux%u fmt %02X niveis %u alfa %d\n", c.id, c.d.width, c.d.height, c.d.format, c.d.levels, Alpha(c));
        std::vector<uint8_t> lv, out; uint32_t pitch, n = c.d.levels, faces = c.d.cube ? 6 : 1; bool alpha = Alpha(c);
        for (uint32_t f = 0; f < faces; f++) for (uint32_t l = 0; l < n; l++) {
            uint32_t w = std::max(c.d.width >> l, 1u), h = std::max(c.d.height >> l, 1u); gpu::DecodeLevel(c.d, l, f, c.raw, c.pal, lv, pitch); GLenum ft = c.d.cube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + f : GL_TEXTURE_2D;
            if (gpu::Format(c.d.format).compressed) {
                if (c.d.format == 0x0C) { out.resize(size_t(w) * h * 2); Dxt1(lv.data(), w, h, reinterpret_cast<uint16_t*>(out.data()), alpha); pTexImage2D(ft, int(l), alpha ? GL_RGB5_A1 : GL_RGB565, int(w), int(h), 0, alpha ? GL_RGBA : GL_RGB, alpha ? GL_UNSIGNED_SHORT_5_5_5_1 : GL_UNSIGNED_SHORT_5_6_5, out.data()); }
                else { out.resize(size_t(w) * h * 4); Dxt35(lv.data(), w, h, reinterpret_cast<uint32_t*>(out.data()), c.d.format == 0x0F); pTexImage2D(ft, int(l), GL_RGBA8, int(w), int(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, out.data()); }
            } else { for (size_t i = 0; i + 3 < lv.size(); i += 4) std::swap(lv[i], lv[i + 2]); pTexImage2D(ft, int(l), GL_RGBA8, int(w), int(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, lv.data()); }
        }
        pTexParameteri(tg, GL_TEXTURE_MAX_LEVEL, int(n - 1)); free(c.raw); free(c.pal);
    }
    static bool Alpha(const TexCmd& c) { if (c.d.format != 0x0C) return true; for (uint32_t i = 0; i + 8 <= c.bytes; i += 8) { uint16_t a, b; memcpy(&a, c.raw + i, 2); memcpy(&b, c.raw + i + 2, 2); if (a <= b) { uint32_t m; memcpy(&m, c.raw + i + 4, 4); if (m & (m >> 1) & 0x55555555) return true; } } return false; }
    static void Dxt1(const uint8_t* p, uint32_t w, uint32_t h, uint16_t* o, bool al) {
        for (uint32_t y = 0; y < h; y += 4) for (uint32_t x = 0; x < w; x += 4, p += 8) {
            uint16_t a, b; uint32_t m; memcpy(&a, p, 2); memcpy(&b, p + 2, 2); memcpy(&m, p + 4, 4); uint32_t c[4]; auto R = [](uint16_t v, int k) { return k == 0 ? v >> 11 : k == 1 ? (v >> 5 & 63) : (v & 31); };
            uint32_t q[4][3]; for (int k = 0; k < 3; k++) { uint32_t u = R(a, k), v = R(b, k); q[0][k] = u; q[1][k] = v; if (a > b) { q[2][k] = (2 * u + v + 1) / 3; q[3][k] = (u + 2 * v + 1) / 3; } else { q[2][k] = (u + v) / 2; q[3][k] = 0; } }
            for (int i = 0; i < 4; i++) c[i] = al ? (q[i][0] << 11 | (q[i][1] >> 1) << 6 | q[i][2] << 1 | (a > b || i < 3)) : (q[i][0] << 11 | q[i][1] << 5 | q[i][2]);
            for (uint32_t j = 0; j < 4; j++) for (uint32_t i = 0; i < 4; i++, m >>= 2) if (x + i < w && y + j < h) o[(y + j) * w + x + i] = uint16_t(c[m & 3]);
        }
    }
    static void Dxt35(const uint8_t* p, uint32_t w, uint32_t h, uint32_t* o, bool five) {
        for (uint32_t y = 0; y < h; y += 4) for (uint32_t x = 0; x < w; x += 4, p += 16) {
            uint16_t a, b; uint32_t m; memcpy(&a, p + 8, 2); memcpy(&b, p + 10, 2); memcpy(&m, p + 12, 4); uint32_t c[4]; int q[4][3]; auto E = [](uint16_t v, int k) { int r = k == 0 ? v >> 11 : k == 1 ? (v >> 5 & 63) : (v & 31); return k == 1 ? r << 2 | r >> 4 : r << 3 | r >> 2; };
            for (int k = 0; k < 3; k++) { q[0][k] = E(a, k); q[1][k] = E(b, k); q[2][k] = (2 * q[0][k] + q[1][k]) / 3; q[3][k] = (q[0][k] + 2 * q[1][k]) / 3; } for (int i = 0; i < 4; i++) c[i] = uint32_t(q[i][0] | q[i][1] << 8 | q[i][2] << 16);
            uint64_t al; memcpy(&al, p, 8); int t[8]; if (five) { t[0] = p[0]; t[1] = p[1]; for (int i = 1; i < 7; i++) t[i + 1] = t[0] > t[1] ? ((7 - i) * t[0] + i * t[1]) / 7 : i < 5 ? ((5 - i) * t[0] + i * t[1]) / 5 : i == 5 ? 0 : 255; al >>= 16; }
            for (uint32_t j = 0; j < 4; j++) for (uint32_t i = 0; i < 4; i++, m >>= 2) { uint32_t A; if (five) { A = uint32_t(t[al & 7]); al >>= 3; } else { A = uint32_t(al & 15) * 17; al >>= 4; } if (x + i < w && y + j < h) o[(y + j) * w + x + i] = c[m & 3] | A << 24; }
        }
    }

    GLuint Sampler(uint32_t b) {
        GLuint& s = samplers_[b]; if (s) return s; pGenSamplers(1, &s);
        auto wrap = [&](uint32_t a) -> GLint { return a == 1 ? GL_REPEAT : a == 2 ? GL_MIRRORED_REPEAT : a == 4 && border_ ? 0x812D : GL_CLAMP_TO_EDGE; };
        pSamplerParameteri(s, GL_TEXTURE_WRAP_S, wrap(b & 7)); pSamplerParameteri(s, GL_TEXTURE_WRAP_T, wrap(b >> 3 & 7)); pSamplerParameteri(s, GL_TEXTURE_MAG_FILTER, b >> 6 & 1 ? GL_LINEAR : GL_NEAREST);
        static int tri = Env("HP_TRI", 0); uint32_t mip = b >> 8 & 3; bool lin = b >> 7 & 1; if (mip == 2 && !tri) mip = 1;
        pSamplerParameteri(s, GL_TEXTURE_MIN_FILTER, mip == 0 ? (lin ? GL_LINEAR : GL_NEAREST) : mip == 1 ? (lin ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST) : (lin ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR));
        if (border_) { float g = (b >> 16 & 0xFF) / 255.f, c[4] = {g, g, g, (b >> 24) / 255.f}; pSamplerParameterfv(s, 0x1004, c); }
        return s;
    }

    // Programa fora do cache custa 0,3 a 1 s no driver do Mali: vai para a thread "compila" (contexto compartilhado) e o desenho espera sem parar o jogo. false: ainda nao da para usar.
    bool Compile(Pipe& p) {
        if (p.tried) { if (!p.linked.load(std::memory_order_acquire)) return false; p.linked = false; p.prog = p.made; return p.prog && Ready(p, Clock::now()); }
        p.tried = true; auto t = Clock::now(); std::string v = Vertex(p.vs->program, p.vi, p.x), f = Pixel(p.pk, p.vi, p.x);
        if (Env("HP_GLSL", 0)) fprintf(stderr, "---- %s\n---- %s\n", v.c_str(), f.c_str());
        if (ctx3_ && !g_prog_cache.count(LinkKey(v, f))) { { std::lock_guard l(jm_); jobs_.push_back({&p, std::move(v), std::move(f)}); } jcv_.notify_one(); return false; }
        p.prog = Link(v, f); return p.prog && Ready(p, t);
    }
    static void Locate(Pipe& p) {
        pUseProgram(p.prog); p.c = pGetUniformLocation(p.prog, "c"); { GLint c1 = pGetUniformLocation(p.prog, "c[1]"), c2 = pGetUniformLocation(p.prog, "c[2]"); p.seq = c1 == p.c + 1 && (c2 < 0 || c2 == p.c + 2); } p.fogp = pGetUniformLocation(p.prog, "fogp"); if (p.x.slots) { GLuint a = pGetUniformBlockIndex(p.prog, "CB"); if (a != GL_INVALID_INDEX) pUniformBlockBinding(p.prog, a, 0); pUniform1i(pGetUniformLocation(p.prog, "tb"), 4); } p.surf = pGetUniformLocation(p.prog, "surf"); p.ts = pGetUniformLocation(p.prog, "ts"); p.fogc = pGetUniformLocation(p.prog, "fogc"); p.tf = pGetUniformLocation(p.prog, "tfactor"); p.aref = pGetUniformLocation(p.prog, "aref"); p.pc = pGetUniformLocation(p.prog, "pc");
        for (int i = 0; i < 4; i++) { char n[4] = {'s', char('0' + i), 0}; pUniform1i(pGetUniformLocation(p.prog, n), i); }
    }
    bool Ready(Pipe& p, Clock::time_point t) {
        Locate(p);
        { uint32_t us = uint32_t(Ns(t) / 1000); g_linked++; g_link_us += us; g_link_max = std::max(g_link_max, us); if (us > 5000) LOGI("gles: programa %u em %.1f ms (%u do cache)", g_linked, us / 1e3, g_from_cache); } return true;
    }

    // HP_PROBE=x,y: no quadro seguinte a uma captura de HP_SHOTP, diz que desenhos mudam aquele ponto
    void DoDraw(const DrawCmd& c, int n) {
        static int px = -1, py = 0; static bool init = false; if (!init) { init = true; if (const char* e = getenv("HP_PROBE")) sscanf(e, "%d,%d", &px, &py); }
        if (px < 0 || !probe_ || c.rt.w < 600) { DrawOne(c, n); return; }
        auto at = [&] { uint32_t v = 0; pReadPixels(px, py, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &v); return v; }; Bind(c.rt); uint32_t a = at(); DrawOne(c, n); uint32_t b = at(); static int k = 0; k++;
        if (a != b) { const Pipe& p = *pipes_[c.pipe]; fprintf(stderr, "[ponto] #%d %08X -> %08X pipe=%u tex=%X lote=%d/%d mistura=%d %x/%x op=%x teste=%d ref=%.2f z=%d%d %x cw=%x cull=%d bias=%d\n", k, a, b, c.pipe, c.tex[0], c.big, c.big ? c.nref : 0, c.r.blend, c.r.src, c.r.dst, c.r.op, p.x.atfunc, c.aref, c.r.zen, c.r.zwrite, c.r.zfunc, c.r.cw, c.r.cull, c.r.bias); }
    }
    // O jogo pinta o mesmo endereco com tamanhos diferentes no mesmo quadro (2EA1080: 256 e 128). Uma textura por tamanho, senao tudo e recriado a cada troca.
    // Os enderecos sao multiplos de 128: os bits baixos da chave dizem qual tamanho; quem le recebe o ultimo pintado.
    struct Sizes { uint32_t wh[8] = {}; uint8_t n = 0, now = 0; }; std::unordered_map<uint32_t, Sizes> sizes_;
    void Variant(RtRef& r) { if (r.color & 127) return; Sizes& z = sizes_[r.color]; uint32_t wh = uint32_t(r.w) << 16 | r.h; int i = 0; while (i < z.n && z.wh[i] != wh) i++; if (i == z.n) { if (z.n < 8) z.n++; else i = 7; z.wh[i] = wh; } z.now = uint8_t(i); r.color |= uint32_t(i); }
    uint32_t Latest(uint32_t a) const { if (a & 127) return a; auto it = sizes_.find(a); return it == sizes_.end() ? a : a | it->second.now; }
    // ---------------------------------------------------------------- thread "passes"
    // Alvos pequenos pintados so com retangulos (borrao do brilho, ondas da agua): cada troca de destino custa ~0,5-0,9 ms no driver, entao saem numa thread com contexto proprio.
    // Tres copias de cada alvo; quem le usa a ultima pronta (um quadro de atraso). Um alvo entra depois de 30 quadros so com esse uso e sai para sempre ao primeiro uso diferente. HP_PASSES=0 desliga.
    struct SideCmd { bool clear = false; ClearCmd cc; GLuint target = 0; int w = 0, h = 0; Pipe* pipe = nullptr; Raster r; GLuint tex[4] = {}, samp[4] = {}; GLenum tt[4] = {}; std::vector<float> k; DrawCmd c; std::vector<uint8_t> v[10]; std::vector<uint16_t> ix; };
    struct SideJob { std::vector<SideCmd> cmds; std::vector<std::pair<RtTex*, int>> out; GLsync wait = nullptr, done = nullptr; };
    SideJob* sjob_ = nullptr; std::deque<SideJob*> sq_, sdone_; std::mutex sm_; std::condition_variable scv_, sidle_; int sbusy_ = 0; SDL_GLContext ctx4_ = nullptr; uint64_t snum_ = 0; int sclr_ = 0, sdrw_ = 0; double swait_ = 0;
    static bool Small(const RtTex& t) { return t.tex && t.w * t.h <= 256 * 256; }
    // serve para a thread? (so retangulos soltos, sem profundidade nem consulta, vertices no anel do quadro)
    bool SideOk(const DrawCmd& c) {
        if (c.big || c.slots || c.query || c.count > 64 || c.r.zen || c.r.bias) return false; for (int i = 0; i < c.nattr; i++) if (c.attr[i].dyn != 1) return false;
        for (int i = 0; i < 4; i++) if (c.rtex >> i & 1) { auto it = rts_.find(c.tex[i]); if (it == rts_.end() || !Small(it->second)) return false; } return true;
    }
    // acompanha o uso do alvo; true: o comando vai para a thread
    bool SideTarget(const RtRef& r, bool ok) {
        if (!ctx4_ || uint32_t(r.w) * r.h > 256 * 256) return false; RtTex& t = rts_[r.color];
        // uso diferente: sai e so volta depois de 300 quadros limpos (as cargas usam os mesmos enderecos para outras coisas)
        if (!ok) { if (t.side) LOGR("passes: alvo %07X %ux%u volta ao modo normal", r.color, r.w, r.h); t.good = -300; t.side = false; t.last = t.front = -1; return false; }
        if (!t.tex || t.w != r.w || t.h != r.h) { t.good = 0; return false; }
        if (t.seen != shown_ + 1) { t.seen = shown_ + 1; if (++t.good == 30) { t.side = true;
            // nivel menor de outra textura de destino (colado depois do nivel de cima): so o primeiro nivel e lido aqui, pintar os outros nao serve a ninguem
            t.mip = false; for (auto& [k, q] : rts_) if (q.w == r.w * 2u && q.h == r.h * 2u && (k & ~127u) + q.w * q.h * (q.r565 ? 2 : 4) == (r.color & ~127u)) t.mip = true; t.mip = t.mip && !t.used;
            LOGR("passes: alvo %07X %ux%u %s", r.color, r.w, r.h, t.mip ? "dispensado" : "na thread"); } } return t.side;
    }
    bool InJob(const RtTex& t) const { if (sjob_) for (auto& o : sjob_->out) if (o.first == &t) return true; return false; }
    GLuint SideOut(RtTex& t) {
        if (!sjob_) sjob_ = new SideJob; if (!InJob(t)) {
            t.last = (t.last + 1) % 3; sjob_->out.push_back({&t, t.last}); GLuint& x = t.st[t.last]; if (!x) { pGenTextures(1, &x); pActiveTexture(GL_TEXTURE0); pBindTexture(GL_TEXTURE_2D, x); c_tex_[0] = 0; pTexImage2D(GL_TEXTURE_2D, 0, t.r565 ? GL_RGB565 : GL_RGBA8, SW(int(t.w)), SW(int(t.h)), 0, t.r565 ? GL_RGB : GL_RGBA, t.r565 ? GL_UNSIGNED_SHORT_5_6_5 : GL_UNSIGNED_BYTE, nullptr); pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0); pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); } }
        return t.st[t.last];
    }
    // textura de um alvo para quem desenha na tela
    GLuint RtOf(RtTex& t) { t.used = true; if (t.last < 0) return t.tex; SideDrain(); return t.front >= 0 ? t.st[t.front] : t.tex; }
    void SideDrain() { std::deque<SideJob*> d; { std::lock_guard l(sm_); d.swap(sdone_); } for (SideJob* j : d) { pWaitSync(j->done, 0, GL_TIMEOUT_IGNORED); pDeleteSync(j->done); for (auto [t, i] : j->out) if (t->last >= 0) t->front = i; delete j; } }
    void SideWait() { auto t = Clock::now(); { std::unique_lock l(sm_); sidle_.wait(l, [&] { return !sbusy_; }); } swait_ += Ns(t) / 6e7; SideDrain(); }
    bool SideDraw(const DrawCmd& c, int n) {
        if (!SideTarget(c.rt, SideOk(c))) { if (static int lg = Env("HP_PASSLOG", 0); lg && uint32_t(c.rt.w) * c.rt.h <= 65536 && !SideOk(c)) LOGR("passes: recusa %07X big %d slots %d query %X count %u zen %d bias %d rtex %X dyn %d%d%d", c.rt.color, c.big, c.slots, c.query, c.count, c.r.zen, c.r.bias, c.rtex, c.attr[0].dyn, c.attr[1].dyn, c.attr[2].dyn); return false; } RtTex& t = rts_[c.rt.color]; if (t.mip && !t.used) return true; Frame& f = fr_[n]; Pipe& p = *pipes_[c.pipe];
        GLuint out = SideOut(t); sjob_->cmds.emplace_back(); SideCmd& s = sjob_->cmds.back(); s.target = out; s.w = int(t.w); s.h = int(t.h); s.pipe = &p; s.r = c.r; s.c = c; const float* k = reinterpret_cast<const float*>(&c + 1); s.k.assign(k, k + (c.nconst + 18) * 4);
        s.ix.assign(f.idx.get() + c.idx, f.idx.get() + c.idx + c.count); uint32_t hi = 0; for (uint16_t i : s.ix) if (i != 0xFFFF) hi = std::max<uint32_t>(hi, i);
        for (int i = 0; i < c.nattr; i++) { const uint8_t* a = f.dyn.get() + c.attr[i].at; s.v[i].assign(a, a + hi * c.attr[i].stride + 16); }
        for (int i = 0; i < 4; i++) if (p.pk.tex[i].kind) {
            s.tt[i] = p.pk.tex[i].kind == gpu::kTexCube ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D; s.samp[i] = Sampler(c.samp[i]);
            if (c.rtex >> i & 1) { RtTex& q = rts_[c.tex[i]]; q.used = true; if (q.last >= 0) { bool mine = InJob(q); s.tex[i] = mine ? q.st[q.last] : RtOf(q); } else { s.tex[i] = q.tex; q.read = true; if (!sjob_->wait) sjob_->wait = pFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); } }
            else if (!i && (c.tex[0] & kArrTex)) { uint32_t a = c.tex[0] & ~kArrTex; if (a < arrs_.size()) s.tex[i] = arrs_[a]; s.tt[i] = GL_TEXTURE_2D_ARRAY; }
            else if (c.tex[i] < texs_.size()) s.tex[i] = texs_[c.tex[i]];
        }
        sdrw_++; return true;
    }
    bool SideClear(const ClearCmd& c) {
        if (!SideTarget(c.rt, !(c.flags & 3) || !c.rt.depth)) { if (static int lg = Env("HP_PASSLOG", 0); lg && c.rt.w <= 256) LOGR("passes: limpeza %07X %X prof %X", c.rt.color, c.flags, c.rt.depth); return false; } RtTex& t = rts_[c.rt.color]; if (t.mip && !t.used) return true; GLuint out = SideOut(t); sjob_->cmds.emplace_back(); SideCmd& s = sjob_->cmds.back(); s.clear = true; s.cc = c; s.target = out; s.w = int(t.w); s.h = int(t.h); sclr_++; return true;
    }
    void SideSend() { if (!sjob_) return; if (sjob_->wait) pFlush(); { std::lock_guard l(sm_); sq_.push_back(sjob_); sbusy_++; } sjob_ = nullptr; scv_.notify_one(); snum_++; }
    void SideRun(unsigned (*mk)(void*, void*, void*, void*), void* dpy) {
        pthread_setname_np(pthread_self(), "passes"); OffGuestCore(); if (!mk(dpy, nullptr, nullptr, ctx4_)) LOGE("passes: sem contexto");
        std::unordered_map<GLuint, GLuint> fb; std::unordered_map<Pipe*, std::unique_ptr<Pipe>> pr; uint32_t en = 0; pEnable(GL_PRIMITIVE_RESTART_FIXED_INDEX); pEnable(GL_SCISSOR_TEST); pDisable(GL_DEPTH_TEST);
        for (;;) {
            SideJob* j; { std::unique_lock l(sm_); scv_.wait(l, [&] { return !sq_.empty(); }); j = sq_.front(); sq_.pop_front(); }
            if (j->wait) { pWaitSync(j->wait, 0, GL_TIMEOUT_IGNORED); pDeleteSync(j->wait); } GLuint at = 0;
            for (SideCmd& s : j->cmds) {
                if (at != s.target) { GLuint& f = fb[s.target]; if (!f) { pGenFramebuffers(1, &f); pBindFramebuffer(GL_FRAMEBUFFER, f); pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s.target, 0); } else pBindFramebuffer(GL_FRAMEBUFFER, f); at = s.target; }
                if (s.clear) { const ClearCmd& c = s.cc; if (c.w <= 0 || c.h2 <= 0 || !(c.flags & 0xF0)) continue; pClearColor(c.c[0], c.c[1], c.c[2], c.c[3]); pColorMask(c.flags >> 4 & 1, c.flags >> 5 & 1, c.flags >> 6 & 1, c.flags >> 7 & 1); pScissor(SW(c.x), SW(c.y), SW(c.w), SW(c.h2)); pClear(GL_COLOR_BUFFER_BIT); continue; }
                // programa proprio: os uniformes pertencem ao programa e a outra thread pode estar usando o mesmo
                auto& q = pr[s.pipe]; if (!q) { q.reset(new Pipe); q->vs = s.pipe->vs; q->vi = s.pipe->vi; q->x = s.pipe->x; q->pk = s.pipe->pk; q->prog = Link(Vertex(q->vs->program, q->vi, q->x), Pixel(q->pk, q->vi, q->x)); if (q->prog) Locate(*q); }
                Pipe& p = *q; if (!p.prog) continue; pUseProgram(p.prog); const DrawCmd& c = s.c; const float* k = s.k.data();
                if (p.c >= 0 && c.nconst) pUniform4fv(p.c, c.nconst, k); if (p.pc >= 0) pUniform4fv(p.pc, 18, k + c.nconst * 4);
                const float sf[4] = {c.surf[0], c.surf[1], c.surf[2], 0}, fp[4] = {c.fogp[0], c.fogp[1], 0, 0}; if (p.surf >= 0) pUniform4fv(p.surf, 1, sf); if (p.fogp >= 0) pUniform4fv(p.fogp, 1, fp); if (p.fogc >= 0) pUniform4fv(p.fogc, 1, c.fogc); if (p.tf >= 0) pUniform4fv(p.tf, 1, c.tf); if (p.aref >= 0) pUniform1f(p.aref, c.aref);
                if (p.ts >= 0) { float t[16] = {}; for (int i = 0; i < 4; i++) { t[i * 4] = c.ts[i][0]; t[i * 4 + 1] = c.ts[i][1]; } pUniform4fv(p.ts, 4, t); }
                for (int i = 0; i < 4; i++) if (p.pk.tex[i].kind) { pActiveTexture(GLenum(GL_TEXTURE0 + i)); pBindTexture(s.tt[i], s.tex[i]); pBindSampler(GLuint(i), s.samp[i]); }
                const Raster& r = s.r; r.blend ? pEnable(GL_BLEND) : pDisable(GL_BLEND); if (r.blend) { pBlendFunc(r.src, r.dst); pBlendEquation(r.op ? r.op : GL_FUNC_ADD); } if (r.cull) { pEnable(GL_CULL_FACE); pFrontFace(r.cull == 2 ? GL_CCW : GL_CW); } else pDisable(GL_CULL_FACE);
                pColorMask(r.cw & 1, r.cw >> 1 & 1, r.cw >> 2 & 1, r.cw >> 3 & 1); pViewport(SW(r.vx), SW(r.vy), SW(r.vw), SW(r.vh)); if (r.sw > 0) pScissor(SW(r.sx), SW(r.sy), SW(r.sw), SW(r.sh)); else pScissor(SW(std::max<int>(r.vx, 0)), SW(std::max<int>(r.vy, 0)), SW(r.vw), SW(r.vh));
                uint32_t now = 0; for (int i = 0; i < c.nattr; i++) { Attr a = c.attr[i]; now |= 1u << a.reg; if (!(en >> a.reg & 1)) pEnableVertexAttribArray(a.reg); Pointer(a, s.v[i].data()); }
                for (uint32_t off = en & ~now; off; off &= off - 1) pDisableVertexAttribArray(GLuint(__builtin_ctz(off))); en = now;
                for (int i = 0; i < 16; i++) if (!(now >> i & 1)) { float w = i == 3 || i == 7 ? 1.f : 0.f; pVertexAttrib4f(GLuint(i), w, w, w, 1.f); } if (c.lreg) pVertexAttrib4f(GLuint(c.lreg - 1), c.layer, 0, 0, 1);
                pDrawElements(r.mode == 0 ? GL_TRIANGLE_STRIP : r.mode == 1 ? GL_LINES : GL_POINTS, int(c.count), GL_UNSIGNED_SHORT, s.ix.data());
            }
            j->done = pFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); pFlush(); if (GLenum e = pGetError()) LOGR_FIRST(8, "passes: erro %X", e);
            { std::lock_guard l(sm_); sdone_.push_back(j); sbusy_--; } sidle_.notify_all();
        }
    }
    bool probe_ = false;
    // HP_DRLOG=quadro: anota 60 quadros a partir dele, um desenho por linha, e escreve em drlog.txt (de onde saem os custos por tipo de troca)
    struct Dr { uint32_t frame, rt, pipe, ni, nc, us; uint16_t calls; uint8_t bind, prog, uni, tex, ras, attr, big, nattr; uint32_t usb, usd; }; std::vector<Dr> dr_;
    void DrawOne(const DrawCmd& c, int n) {
        static int at = Env("HP_DRLOG", -1); if (at < 0 || shown_ < uint64_t(at)) { DrawOne2(c, n); return; }
        if (shown_ >= uint64_t(at) + 60) { if (!dr_.empty()) { if (FILE* f = fopen("drlog.txt", "w")) { for (auto& d : dr_) fprintf(f, "%u %X %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u\n", d.frame, d.rt, d.pipe, d.ni, d.nc, d.us, d.calls, d.bind, d.prog, d.uni, d.tex, d.ras, d.attr, d.big, d.nattr, d.usb, d.usd); fclose(f); } dr_.clear(); } DrawOne2(c, n); return; }
        Dr d{}; d.frame = uint32_t(shown_); d.rt = c.rt.color; d.pipe = c.pipe; d.nc = c.nconst; d.big = c.big != 0; d.nattr = uint8_t(c.nattr); d.bind = c_fbo_ != (uint64_t(c.rt.color) << 32 | c.rt.depth); d.prog = c_pipe_ != c.pipe; d.ras = !c_rv_ || memcmp(&c.r, &c_r_, sizeof c.r);
        for (int i = 0; i < c.nattr; i++) if (memcmp(&c.attr[i], &c_attr_[c.attr[i].reg], sizeof(Attr))) d.attr++;
        GLuint t0[4]; memcpy(t0, c_tex_, sizeof t0); uint32_t ni = g_ni, ca = g_calls; auto t = Clock::now(); if (d.bind) { Bind(c.rt); d.usb = uint32_t(Ns(t) / 1000); }
        drt_ = Clock::now(); DrawOne2(c, n); d.usd = uint32_t(Ns(drt_) / 1000); d.us = uint32_t(Ns(t) / 1000); d.ni = uint32_t(g_ni - ni); d.calls = uint16_t(g_calls - ca); for (int i = 0; i < 4; i++) d.tex += t0[i] != c_tex_[i]; dr_.push_back(d);
    }
    Clock::time_point drt_;
    void DrawOne2(const DrawCmd& c, int n) { if (SideDraw(c, n)) return; SideSend(); g_nl++;
        static int dump = -1, rel = Env("HP_DUMP", -1); if (dump < 0 && rel >= 0 && input::g_playing) dump = int(shown_) + rel;  // quadro a descrever, contado do inicio da partida
        if (dump >= 0 && shown_ == uint64_t(dump)) fprintf(stderr, "[d] rt=%X pipe=%u tex=%X,%X rtex=%X n=%u blend=%d %x/%x at=%d z=%d%d %x cull=%d cw=%x attr=%d nc=%d at0=%u\n", c.rt.color, c.pipe, c.tex[0], c.tex[1], c.rtex, c.count, c.r.blend, c.r.src, c.r.dst, pipes_[c.pipe]->x.atfunc, c.r.zen, c.r.zwrite, c.r.zfunc, c.r.cull, c.r.cw, c.nattr, c.nconst, c.attr[0].at);
        Pipe& p = *pipes_[c.pipe]; if (!p.prog) { if (!Compile(p)) { if (c.query) vis::g.res[(c.query >> 16) % vis::kFr][c.query & 0xFFFF].store(2, std::memory_order_release); return; } c_pipe_ = ~0u; }  // sem programa ainda: vale como visivel, senao o objeto pode ficar escondido para sempre
        Lap l; Bind(c.rt); l.At(kPFbo);
        if (c_pipe_ != c.pipe) { pUseProgram(p.prog); c_pipe_ = c.pipe; }
        const float* k = reinterpret_cast<const float*>(&c + 1);
        const auto Put4 = [&](int slot, GLint at, const float* v, int cnt) {  // slot: posicao na copia do programa
            float* o = p.sent.data() + slot; if (at < 0 || !memcmp(o, v, size_t(cnt) * 16)) return; memcpy(o, v, size_t(cnt) * 16); pUniform4fv(at, cnt, v); };
        if (p.sent.empty()) { p.sent.resize((192 + 18 + 1 + 1 + 1 + 4 + 8) * 4); for (float& x : p.sent) x = NAN; }
        if (p.c >= 0) { float* o = p.sent.data(); int a = 0, b = c.nconst; if (!p.seq) { if (!memcmp(o, k, size_t(b) * 16)) b = 0; } else while (a < b && !memcmp(o + a * 4, k + a * 4, 16)) a++; while (p.seq && b > a && !memcmp(o + b * 4 - 4, k + b * 4 - 4, 16)) b--; if (a < b) { memcpy(o + a * 4, k + a * 4, size_t(b - a) * 16); pUniform4fv(p.c + a, b - a, k + a * 4); } }
        if (c.slots) pBindBufferRange(GL_UNIFORM_BUFFER, 0, cbo_[n], c.cb, kCbMax);
        const float sf[4] = {c.surf[0], c.surf[1], c.surf[2], 0}, fp[4] = {c.fogp[0], c.fogp[1], 0, 0};
        Put4(192 * 4, p.pc, k + c.nconst * 4, 18); Put4(210 * 4, p.surf, sf, 1); Put4(211 * 4, p.fogp, fp, 1); Put4(212 * 4, p.fogc, c.fogc, 1); Put4(213 * 4, p.tf, c.tf, 1);
        if (p.aref >= 0 && p.sent[214 * 4] != c.aref) { p.sent[214 * 4] = c.aref; pUniform1f(p.aref, c.aref); }
        if (p.ts >= 0) { float t[16] = {}; for (int i = 0; i < 4; i++) { t[i * 4] = c.ts[i][0]; t[i * 4 + 1] = c.ts[i][1]; } Put4(215 * 4, p.ts, t, 4); }
        l.At(kPUni);
        for (int i = 0; i < 4; i++) if (p.pk.tex[i].kind) {
            GLuint t = 0; bool ar = !i && (c.tex[0] & kArrTex) && !(c.rtex & 1); if (ar) { uint32_t a = c.tex[0] & ~kArrTex; if (a < arrs_.size()) t = arrs_[a]; } else if (c.rtex >> i & 1) { auto it = rts_.find(c.tex[i]); if (it != rts_.end()) t = RtOf(it->second); } else if (c.tex[i] < texs_.size()) t = texs_[c.tex[i]];
            if (t != c_tex_[i]) { pActiveTexture(GL_TEXTURE0 + i); pBindTexture(ar ? GL_TEXTURE_2D_ARRAY : p.pk.tex[i].kind == gpu::kTexCube ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D, t); c_tex_[i] = t; }
            GLuint s = Sampler(c.samp[i]); if (s != c_samp_[i]) { pBindSampler(GLuint(i), s); c_samp_[i] = s; }
        }
        l.At(kPTex); if (!c_rv_ || memcmp(&c.r, &c_r_, sizeof c.r)) SetRaster(c); l.At(kPRas);
        uint16_t en = 0;
        for (int i = 0; i < c.nattr; i++) {
            const Attr& a = c.attr[i]; en |= uint16_t(1u << a.reg); if (!(c_en_ >> a.reg & 1)) pEnableVertexAttribArray(a.reg); if (!memcmp(&a, &c_attr_[a.reg], sizeof a)) continue; c_attr_[a.reg] = a;
            pBindBuffer(GL_ARRAY_BUFFER, a.dyn == 2 ? avbo_ : a.dyn ? dyn_[n] : vbo_); const void* o = reinterpret_cast<const void*>(uintptr_t(a.at)); Pointer(a, o);
        }
        for (uint16_t off = c_en_ & ~en; off; off &= uint16_t(off - 1)) { int r = __builtin_ctz(off); pDisableVertexAttribArray(GLuint(r)); float w = r == 3 || r == 7 ? 1.f : 0.f; pVertexAttrib4f(GLuint(r), w, w, w, 1.f); memset(&c_attr_[r], 0xFF, sizeof(Attr)); }
        c_en_ = en; if (c.lreg && !c.big) pVertexAttrib4f(GLuint(c.lreg - 1), c.layer, 0, 0, 1);
        l.At(kPAttr); drt_ = Clock::now(); struct Q { Gl* g; ~Q() { if (g) pEndQuery(GL_ANY_SAMPLES_PASSED); } } qend{c.query ? this : nullptr};
        if (c.query) { GLuint q; if (qfree_.empty()) pGenQueries(1, &q); else q = qfree_.back(), qfree_.pop_back(); pBeginQuery(GL_ANY_SAMPLES_PASSED, q); qout_.push_back({q, c.query}); }
        // Indices na memoria do processo: o driver varre atras do menor e do maior e o faz ~10x mais devagar num buffer (sem cache). Com a faixa dita ele nem varre.
        GLenum mode = c.r.mode == 0 ? GL_TRIANGLE_STRIP : c.r.mode == 1 ? GL_LINES : GL_POINTS; Frame& f = fr_[n];
        if (!c.big) { pDrawElements(mode, int(c.count), GL_UNSIGNED_SHORT, f.idx.get() + c.idx); g_calls++; g_ni += c.count; l.At(kPDraw); return; }
        static const uint32_t gap = uint32_t(Env("HP_GAP", 3000)); Ref* q = reinterpret_cast<Ref*>(reinterpret_cast<uint8_t*>(const_cast<DrawCmd*>(&c)) + c.refs); std::stable_sort(q, q + c.nref, [](const Ref& a, const Ref& b) { return a.first < b.first; });
        for (uint32_t i = 0; i < c.nref;) {
            uint32_t at = f.idx32_n, lo = q[i].first, hi = lo;
            for (; i < c.nref && (hi == lo || q[i].first <= hi + gap); i++) { if (f.idx32_n + q[i].icount > kIdx32) { LOGR_FIRST(4, "gles: indices fundidos demais"); break; } memcpy(f.idx32.get() + f.idx32_n, ipool_.get() + q[i].ioff, q[i].icount * 4); f.idx32_n += q[i].icount; hi = std::max(hi, q[i].first + q[i].nverts); }
            if (f.idx32_n == at) break; pDrawRangeElements(mode, lo, hi - 1, int(f.idx32_n - at), GL_UNSIGNED_INT, f.idx32.get() + at); g_calls++; g_ni += f.idx32_n - at;
        }
        l.At(kPDraw);
    }
    void SetRaster(const DrawCmd& c) {
        const Raster& r = c.r; bool all = !c_rv_; const Raster& o = c_r_; auto En = [](GLenum e, bool on) { on ? pEnable(e) : pDisable(e); };
        if (all || r.blend != o.blend) En(GL_BLEND, r.blend); if (r.blend && (all || r.src != o.src || r.dst != o.dst || r.op != o.op || !o.blend)) { pBlendFunc(r.src, r.dst); pBlendEquation(r.op ? r.op : GL_FUNC_ADD); }
        if (all || r.zen != o.zen) En(GL_DEPTH_TEST, r.zen); if (all || r.zfunc != o.zfunc) pDepthFunc(r.zfunc ? r.zfunc : GL_LEQUAL); if (all || r.zwrite != o.zwrite) pDepthMask(r.zwrite);
        if (all || r.cull != o.cull) { En(GL_CULL_FACE, r.cull); if (r.cull) pFrontFace(r.cull == 2 ? GL_CCW : GL_CW); }
        if (all || r.cw != o.cw) pColorMask(r.cw & 1, r.cw >> 1 & 1, r.cw >> 2 & 1, r.cw >> 3 & 1);
        if (all || r.bias != o.bias) { En(GL_POLYGON_OFFSET_FILL, r.bias); if (r.bias) pPolygonOffset(-1, -1); }
        if (all || memcmp(&r.vx, &o.vx, 8)) pViewport(SW(r.vx), SW(r.vy), SW(r.vw), SW(r.vh)); if (all || r.zmin != o.zmin || r.zmax != o.zmax) pDepthRangef(r.zmin, r.zmax);
        if (r.sw > 0) pScissor(SW(r.sx), SW(r.sy), SW(r.sw), SW(r.sh)); else pScissor(SW(std::max<int>(r.vx, 0)), SW(std::max<int>(r.vy, 0)), SW(r.vw), SW(r.vh));
        c_r_ = r; c_rv_ = true;
    }

    // A troca de imagem espera a GPU acabar o quadro (~11 ms no R36S): fica numa thread propria, com contexto que divide as texturas. HP_TROCA=0 volta ao modo antigo.
    struct Shown { uint64_t n = 0; uint32_t tag = 0, data = 0; uint16_t w = 0, ht = 0; uint8_t* raw = nullptr; GLuint tex = 0; GLsync ready = nullptr; };
    std::deque<std::pair<GLuint, uint32_t>> qout_; std::vector<GLuint> qfree_; GLuint cbo_[kFrames] = {}, tbt_[kFrames] = {}; SDL_GLContext ctx2_ = nullptr; std::mutex pm_; std::condition_variable pcv_; Shown pj_; bool pbusy_ = false; uint32_t plast_ = ~0u;
    struct Job { Pipe* p; std::string v, f; }; std::mutex jm_; std::condition_variable jcv_; std::deque<Job> jobs_; SDL_GLContext ctx3_ = nullptr;
    void StartSwapper() {
        if (!Env("HP_TROCA", 1)) return;
        typedef void* (*Cur)(); typedef unsigned (*Mk)(void*, void*, void*, void*);
        Cur cur = reinterpret_cast<Cur>(SDL_GL_GetProcAddress("eglGetCurrentDisplay")); Mk mk = reinterpret_cast<Mk>(SDL_GL_GetProcAddress("eglMakeCurrent")); void* dpy = cur ? cur() : nullptr; if (!dpy || !mk) return;
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 1); ctx2_ = SDL_GL_CreateContext(win_); if (!ctx2_) { LOGR("gles: sem segundo contexto (%s)", SDL_GetError()); SDL_GL_MakeCurrent(win_, ctx_); return; }
        if (!mk(dpy, nullptr, nullptr, ctx_)) { LOGR("gles: contexto sem janela recusado"); SDL_GL_DeleteContext(ctx2_); ctx2_ = nullptr; SDL_GL_MakeCurrent(win_, ctx_); return; }
        if (Env("HP_COMPILA", 1)) { SDL_GLContext keep = ctx_; ctx3_ = SDL_GL_CreateContext(win_); if (ctx3_ && !mk(dpy, nullptr, nullptr, ctx3_)) { SDL_GL_DeleteContext(ctx3_); ctx3_ = nullptr; } mk(dpy, nullptr, nullptr, keep); }
        if (Env("HP_PASSES", 1)) { SDL_GLContext keep = ctx_; ctx4_ = SDL_GL_CreateContext(win_); if (ctx4_ && !mk(dpy, nullptr, nullptr, ctx4_)) { SDL_GL_DeleteContext(ctx4_); ctx4_ = nullptr; } mk(dpy, nullptr, nullptr, keep); if (ctx4_) std::thread([this, mk, dpy] { SideRun(mk, dpy); }).detach(); }
        if (ctx3_) std::thread([this, mk, dpy] {
            pthread_setname_np(pthread_self(), "compila"); if (!mk(dpy, nullptr, nullptr, ctx3_)) { LOGE("compila: sem contexto"); } setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), 10);
            for (;;) {
                Job j; { std::unique_lock l(jm_); jcv_.wait(l, [&] { return !jobs_.empty(); }); j = std::move(jobs_.front()); jobs_.pop_front(); }
                auto t = Clock::now(); GLuint p = Link(j.v, j.f); pFinish(); LOGR("gles: programa novo em %.0f ms", Ns(t) / 1e6); j.p->made = p; j.p->linked.store(true, std::memory_order_release);
            }
        }).detach();
        std::thread([this] {
            pthread_setname_np(pthread_self(), "troca"); if (SDL_GL_MakeCurrent(win_, ctx2_)) LOGE("troca: %s", SDL_GetError()); SDL_GL_SetSwapInterval(Env("HP_VSYNC", 1));
            for (;;) {
                Shown j; { std::unique_lock l(pm_); pcv_.wait(l, [&] { return pbusy_; }); j = pj_; }
                if (j.ready) { pWaitSync(j.ready, 0, GL_TIMEOUT_IGNORED); pDeleteSync(j.ready); }
                Show(j); { std::lock_guard l(pm_); pbusy_ = false; } pcv_.notify_all();
            }
        }).detach();
        LOGR("gles: troca de imagem em thread propria");
    }
    uint64_t DoPresent(PresentCmd& c) {
        SideSend();
        Shown j; j.tag = c.tag; j.data = c.data; j.w = c.w; j.ht = c.ht; j.raw = c.raw; if (finish_) { Lap l; pFinish(); l.At(kPPres); }
        if (!c.raw) { auto it = rts_.find(c.data); if (it != rts_.end()) j.tex = it->second.tex;
            if (c_fbo_ != ~0ull && uint32_t(c_fbo_)) { const GLenum a[] = {GL_DEPTH_STENCIL_ATTACHMENT}; pInvalidateFramebuffer(GL_FRAMEBUFFER, 1, a); } }
        if (g_fps && !c.raw) Fps(c.data);
        j.n = ++shown_; probe_ = c.tag != 0; uint64_t ns;
        if (ctx2_) {
            c_fbo_ = ~0ull; c_rv_ = false; auto s = Clock::now();
            { std::unique_lock l(pm_); pcv_.wait(l, [&] { return !pbusy_; }); j.ready = pFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); pFlush(); pj_ = j; pbusy_ = true; } pcv_.notify_all();
            if (!c.raw && plast_ == c.data) { std::unique_lock l(pm_); pcv_.wait(l, [&] { return !pbusy_; }); }  // o jogo so tem este alvo: nao pode ser repintado antes de aparecer
            plast_ = c.raw ? ~0u : c.data; ns = Ns(s); g_w[2] += ns;
        } else {
            c_fbo_ = ~0ull; c_rv_ = false; c_pipe_ = ~0u; for (int r = 0; r < 16; r++) if (c_en_ >> r & 1) pDisableVertexAttribArray(GLuint(r)); c_en_ = 0; memset(c_attr_, 0xFF, sizeof c_attr_); c_tex_[0] = 0; c_samp_[0] = 0;
            ns = Show(j); pEnable(GL_SCISSOR_TEST);
        }
        SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) g_quit = true;
        GLenum er = pGetError(); if (er) LOGR_FIRST(8, "gles: erro %X no quadro %llu", er, (unsigned long long)shown_);
        return ns;
    }
    uint64_t Show(Shown& c) {
        GLuint t = c.tex; float sw = 0;
        if (c.raw) { if (!movie_) pGenTextures(1, &movie_); pActiveTexture(GL_TEXTURE0); pBindTexture(GL_TEXTURE_2D, movie_); pTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, c.w, c.ht, 0, GL_RGBA, GL_UNSIGNED_BYTE, c.raw); pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0); free(c.raw); t = movie_; sw = 1; }
        pBindFramebuffer(GL_FRAMEBUFFER, 0);
        pDisable(GL_SCISSOR_TEST); pDisable(GL_BLEND); pDisable(GL_DEPTH_TEST); pDisable(GL_CULL_FACE); pColorMask(1, 1, 1, 1); pViewport(0, 0, ow_, oh_); pClearColor(0, 0, 0, 1); pClear(GL_COLOR_BUFFER_BIT);
        bool side = rot_ == 90 || rot_ == 270; int W = side ? oh_ : ow_, H = side ? ow_ : oh_; float asp = app::Film() ? 4.0f / 3 : app::FrameAspect(); int w = W, h = int(W / asp + 0.5f); if (h > H) { h = H; w = int(H * asp + 0.5f); } if (Env2()) { w = W; h = H; }
        float sx = float(w) / W, sy = float(h) / H;  // quadro da imagem na tela logica
        float m[8] = {}; // a textura tem a linha 0 em cima
        switch (rot_) { case 90: m[0] = 0; m[1] = -sy; m[4] = -sx; m[5] = 0; break; case 180: m[0] = -sx; m[5] = sy; break; case 270: m[1] = sy; m[4] = sx; break; default: m[0] = sx; m[5] = -sy; }
        pUseProgram(blit_); pUniform4fv(blit_m_, 2, m); pUniform1f(blit_sw_, sw); pActiveTexture(GL_TEXTURE0); pBindTexture(GL_TEXTURE_2D, t); pBindSampler(0, Sampler(3 | 3 << 3 | 1 << 6 | 1 << 7));
        if (t) pDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        if (static int bars = getenv("HP_PAD") && !strncmp(getenv("HP_PAD"), "auto", 4); bars && shown_ % 12 == 0) {
            uint32_t px = 0; bool dark = true; for (int i = 1; i < 8 && dark; i++) { pReadPixels(ow_ * i / 8, oh_ - oh_ / 40, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &px); dark = !(px & 0xF0F0F0); } g_bars = dark; }
        Shot(c.tag, c.n); auto s = Clock::now(); SDL_GL_SwapWindow(win_); uint64_t ns = Ns(s); if (!ctx2_) g_w[2] += ns;
        return ns;
    }
    // contador (L3): algarismos de sete segmentos pintados com recortes no alvo do jogo, ja na orientacao da imagem
    void Fps(uint32_t data) {
        static uint64_t t0 = 0; static uint32_t n = 0, val = 0; uint64_t now = uint64_t(Clock::now().time_since_epoch().count()); n++; if (now - t0 >= 1000000000ull) { val = t0 ? uint32_t(n * 1000000000ull / (now - t0) + 0) : 0; n = 0; t0 = now; }
        RtTex* t = nullptr; for (auto& [k, f] : fbos_) if (uint32_t(k >> 32) == data) { pBindFramebuffer(GL_FRAMEBUFFER, f); t = &rts_[data]; break; } if (!t) return;
        pColorMask(1, 1, 1, 1); int u = std::max(2, int(t->w) / 160); auto R = [&](int x, int y, int w, int h, float c) { pScissor(SW(x), SW(y), SW(w), SW(h)); pClearColor(c, c, c * 0.2f, 1); pClear(GL_COLOR_BUFFER_BIT); };
        static const uint8_t seg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F}; int x = int(t->w) - 14 * u, y = 4 * u; R(x - u, y - u, 12 * u, 9 * u + u, 0);
        for (int d : {int(val / 10 % 10), int(val % 10)}) { uint8_t s = seg[d]; if (s & 1) R(x, y, 4 * u, u, 1); if (s & 2) R(x + 3 * u, y, u, 4 * u, 1); if (s & 4) R(x + 3 * u, y + 3 * u, u, 5 * u, 1); if (s & 8) R(x, y + 7 * u, 4 * u, u, 1); if (s & 16) R(x, y + 3 * u, u, 5 * u, 1); if (s & 32) R(x, y, u, 4 * u, 1); if (s & 64) R(x, y + 3 * u, 4 * u, u, 1); x += 6 * u; }
    }
    static bool Env2() { static bool b = Env("HP_STRETCH", 0); return b; }
    // HP_SHOT="pasta:n1,n2,..." (quadros mostrados) ou "pasta:*cada"
    void Shot(uint32_t tag, uint64_t shown) {
        static std::string dir, list; static int every = 0; static bool init = false;
        if (!init) { init = true; if (const char* e = getenv("HP_SHOT")) { const char* c = strrchr(e, ':'); if (c) { dir.assign(e, c); list = std::string(",") + (c + 1) + ","; if (c[1] == '*') every = atoi(c + 2); } } }
                if (dir.empty()) return; if (tag) ; else if (every ? shown % uint64_t(every) != 0 : list.find("," + std::to_string(shown) + ",") == std::string::npos) return;
        std::vector<uint8_t> px(size_t(ow_) * oh_ * 4); pReadPixels(0, 0, ow_, oh_, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); std::string n = dir + (tag ? "/p" + std::to_string(tag) : "/q" + std::to_string(shown)) + ".ppm"; FILE* f = fopen(n.c_str(), "wb"); if (!f) return; if (g_prof) fprintf(stderr, "[shot] %s\n", n.c_str()); fprintf(f, "P6\n%d %d\n255\n", ow_, oh_);
        std::vector<uint8_t> row(size_t(ow_) * 3); for (int y = oh_ - 1; y >= 0; y--) { for (int x = 0; x < ow_; x++) memcpy(&row[size_t(x) * 3], &px[(size_t(y) * ow_ + x) * 4], 3); fwrite(row.data(), 1, row.size(), f); } fclose(f);
    }
};
static Gl* g_gl;
int Pending() { return g_gl ? g_gl->Pending() : 0; }
}  // namespace gles
std::unique_ptr<gpu::Backend> gpu::CreateGles() { auto p = std::make_unique<gles::Gl>(); gles::g_gl = p.get(); return p; }

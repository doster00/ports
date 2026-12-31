#!/usr/bin/env python3
"""Copia o runtime do XBERecomp (TGP482, MIT) e o adapta ao Linux. uso: patch_runtime.py <xbrec/runtime> <destino>"""
import re, shutil, sys, os
S, D = sys.argv[1:3]
shutil.rmtree(D, ignore_errors=True); shutil.copytree(S, D)
def rd(p): return open(f'{D}/{p}', encoding='utf-8', newline='').read().replace('\r\n', '\n')
def wr(p, t): open(f'{D}/{p}', 'w', encoding='utf-8', newline='\n').write(t)
def sub(p, *pairs):
    t = rd(p)
    for a, b in pairs:
        if t.count(a) != 1: sys.exit(f'{p}: {t.count(a)}x {a[:70]!r}')
        t = t.replace(a, b)
    wr(p, t)
def cut(t, a, b, new):  # troca de a (inclusive) ate b (exclusive)
    i = t.index(a); j = t.index(b, i); return t[:i] + new + t[j:]

# --- cpu
sub('cpu/x86_ops.h',
 ('#ifdef X86_GAME_CODE\n', '#if 1\n#define X86_HOST_API\n#define X86_HOST_EXPORT\n#define X86_WEAK_FUNC(name, impl) '
  'extern "C" __attribute__((weak, alias(#impl))) void name(X86Context& __restrict ctx, uint8_t* base);\n#elif defined(X86_GAME_CODE)\n'))
t = rd('cpu/dispatch.cpp')
t = t.replace('#include <intrin.h>\n', '')
t = re.sub(r'#pragma comment\(linker.*\n', '', t)
t = cut(t, 'bool Load(const std::filesystem::path& dll) {', 'uint32_t EntryPoint()', '''bool Load(const std::filesystem::path&) {
    g_mappings = X86FuncMappings; g_continuations = X86Continuations;
    g_lo = X86CodeBase; g_hi = X86CodeEnd; g_entry = X86EntryPoint;
    return true;
}

''')
t = t.replace('__debugbreak();', '')
wr('cpu/dispatch.cpp', t)

# escrita que falha: o jogo nao trata (espera para sempre o aviso), entao que ao menos apareca no log
sub('kernel/files.cpp', ('    if (write && n < len) return Finish(', '    if (write && n < len) LOGE("escrita falhou: %s pos %llu, %u de %u em %08X (%s)", f->host.c_str(), (unsigned long long)pos, n, len, buf, strerror(errno));\n    if (write && n < len) return Finish('),
 ('    if (!f || (!f->fp && !f->entry)) return kInvalidHandle;\n    if (write && f->entry)', '    if (!f || (!f->fp && !f->entry)) { LOGE("transferencia em arquivo fechado: %X", h); return kInvalidHandle; }\n    if (write && f->entry)'))
# --- kernel/memory
t = rd('kernel/memory.cpp').replace('#define WIN32_LEAN_AND_MEAN\n#include <windows.h>\n', '#include <sys/mman.h>\n#include <unistd.h>\n')
t = cut(t, 'bool Init() {', '// page commit map', '''bool Init() {
    const uint64_t size = 1ull << 32;
    int ram = memfd_create("xbox-ram", 0);
    if (ram < 0 || ftruncate(ram, kPhysicalSize)) { LOGE("memory: memfd failed"); return false; }
    for (uint64_t hint : {0x1000000000ull, 0x2000000000ull, 0ull}) {
        void* p = mmap(reinterpret_cast<void*>(hint), size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (p == MAP_FAILED) continue;
        g_base = static_cast<uint8_t*>(p);
        break;
    }
    if (!g_base) { LOGE("memory: could not reserve the 4 GB guest space"); return false; }
    for (uint32_t va : {kContiguousBase, kWriteCombineBase})
        if (mmap(g_base + va, kPhysicalSize, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, ram, 0) == MAP_FAILED) return false;
    close(ram);
    LOGI("memory: guest space at %p", static_cast<void*>(g_base));
    return true;
}

''')
t = t.replace('if (!VirtualAlloc(g_base + first, size_t(end - first), MEM_COMMIT, PAGE_READWRITE)) {',
              'if (mprotect(g_base + first, size_t(end - first), PROT_READ | PROT_WRITE)) {')
t = t.replace('VirtualFree(g_base + first, size_t(end - first), MEM_DECOMMIT);',
              'mmap(g_base + first, size_t(end - first), PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED, -1, 0);')
wr('kernel/memory.cpp', t)

# --- kernel/threads
t = rd('kernel/threads.cpp').replace('#define WIN32_LEAN_AND_MEAN\n#include <windows.h>\n', '#include <pthread.h>\n')
t = cut(t, 'void NameHostThread(', '}  // namespace\n', '''void NameHostThread(const char* name) {
    char n[16]; std::snprintf(n, sizeof n, "%s", name); pthread_setname_np(pthread_self(), n);
    // o Xbox tem um processador so: um "inc [mem]" nunca e cortado ao meio e o jogo conta referencias sem LOCK entre threads. Todas as threads do jogo no mesmo nucleo.
    static int core = [] { const char* e = std::getenv("HP_CORE"); return e ? std::atoi(e) : 3; }();
    if (core >= 0 && core < int(sysconf(_SC_NPROCESSORS_ONLN))) { cpu_set_t c; CPU_ZERO(&c); CPU_SET(core, &c); pthread_setaffinity_np(pthread_self(), sizeof c, &c); }
}

struct GuestExit {};

// recompiled code nests host frames as deep as the guest's calls, give it room
void Spawn(std::function<void()> fn) {
    auto* f = new std::function<void()>(std::move(fn));
    auto entry = [](void* p) -> void* {
        std::unique_ptr<std::function<void()>> g(static_cast<std::function<void()>*>(p));
        try { (*g)(); } catch (const GuestExit&) {}
        return nullptr;
    };
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 16u << 20); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_t h; if (pthread_create(&h, &a, entry, f)) LOGE("threads: pthread_create failed");
    pthread_attr_destroy(&a);
}

''').replace('::ExitThread(code);', 'throw GuestExit{};')
wr('kernel/threads.cpp', t)

# --- kernel/boot
t = rd('kernel/boot.cpp').replace('#include <windows.h>\n', '')
t = cut(t, 'std::wstring HandoverEvent(', 'void Shutdown(int code)', '''std::wstring HandoverEvent(unsigned long) { return {}; }
void Relaunch(const char* exe) { LOGE("relaunch: %s is not supported", exe); logx::Flush(); std::_Exit(0); }

''')
t = t.replace('namespace xnet {\nvoid CloseSockets();  // xdk/xnet.cpp\n}\n', '')
wr('kernel/boot.cpp', t)

# --- kernel/disc
t = rd('kernel/disc.cpp').replace('#include <windows.h>\n', '#include <fcntl.h>\n#include <unistd.h>\n')
t = t.replace('CloseHandle(HANDLE(file_));', 'close(int(file_));')
t = cut(t, 'uint32_t Disc::ReadAt(', 'bool Disc::Open(', '''uint32_t Disc::ReadAt(uint64_t at, void* out, uint32_t len) const {
    uint32_t n = 0;
    while (n < len) { ssize_t r = pread(int(file_), static_cast<char*>(out) + n, len - n, off_t(at + n)); if (r <= 0) break; n += uint32_t(r); }
    return n;
}

''')
t = re.sub(r'file_ = intptr_t\(CreateFileW\(.*\)\);', 'file_ = open(path.c_str(), O_RDONLY | O_CLOEXEC);', t)
wr('kernel/disc.cpp', t)

# --- gpu/render_thread
t = rd('gpu/render_thread.cpp').replace('#include <windows.h>\n#include <smmintrin.h>\n', '#include <pthread.h>\n')
t = cut(t, 'bool Same(const uint8_t* a', 'using Clock', 'bool Same(const uint8_t* a, const uint8_t* b, size_t n) { return !std::memcmp(a, b, n); }\n\n')
t = cut(t, '        using SetDescription', '        for (;;) {', '        pthread_setname_np(pthread_self(), "render");\n')
wr('gpu/render_thread.cpp', t)

# --- backend GLES: epoca das constantes de vertice, desenho UP, salto de quadro
sub('gpu/backend.h', ('// perf diagnostic:', 'inline uint32_t g_vsc_epoch = 1;  // sobe a cada escrita em State::vsc\ninline bool g_up = false;         // vertices de DrawVerticesUP\ninline bool g_skip = false;       // quadro so de logica: nada se desenha\n// perf diagnostic:'))
t = rd('xdk/d3d8.cpp')
t, n = re.subn(r'(std::memcpy\((?:&g_state\.vsc|g_state\.vsc)\[)', r'gpu::g_vsc_epoch++, \1', t)
if n != 6: sys.exit(f'd3d8: {n} escritas de vsc')
for a, b in (('g_state.vsc[58] = {', 'gpu::g_vsc_epoch++; g_state.vsc[58] = {'), ('if (reg < 192) g_state.vsc[reg] = v;', 'if (reg < 192) gpu::g_vsc_epoch++, g_state.vsc[reg] = v;'),
             ('    g_backend->Draw(g_state, prim, 0, count, reinterpret_cast<const uint8_t*>(indices));', '    gpu::g_up = true;\n    g_backend->Draw(g_state, prim, 0, count, reinterpret_cast<const uint8_t*>(indices));\n    gpu::g_up = false;')):
    if t.count(a) != 1: sys.exit(f'd3d8: {t.count(a)}x {a}')
    t = t.replace(a, b)
wr('xdk/d3d8.cpp', t)

# --- listas de comandos gravadas (Begin/EndPushBuffer do jogo, ganchos 855C90/855D10): enquanto dev+8 tem o bit 4, constantes,
# troca de textura e desenhos vao para a lista no lugar de valer na hora. O desenho leva marca propria (cabecalho invalido na NV2A)
# e os indices copiados; as constantes e a textura usam a codificacao da placa, porque as correcoes (fixups) apontam para dentro delas.
sub('xdk/d3d8.cpp',
 ('            ApplyVisibilityMethod(m, v);\n            if (!ApplyConstant', """            ApplyVisibilityMethod(m, v);
            if (m >= 0x1B00 && m < 0x1C00) TextureMethod(m, v);
            else if (!ApplyConstant"""),
 ('void Walk(uint32_t end);\n', 'void Walk(uint32_t end);\nvoid TextureMethod(uint32_t m, uint32_t v);\n'),
 ('HLE_FASTCALL(D3DDevice_SetVertexShaderConstant1, 0) {\n    uint32_t reg = a[0];\n',
  """constexpr uint32_t kRecordedDraw = 0xFAB1D003;
static bool Recording() { return Dev(8) & 4; }
void Push(std::initializer_list<uint32_t> v) { uint32_t p = Dev(kDevPush); for (uint32_t x : v) W32(p, x), p += 4; SetDev(kDevPush, p); }
void RecordConstants(uint32_t reg, uint32_t src, uint32_t dwords) {
    Push({0x41EA4, reg});
    while (dwords) {
        uint32_t n = std::min(dwords, 16u); Push({n << 18 | 0xB80});
        uint32_t p = Dev(kDevPush); std::memcpy(HostPtr(p), HostPtr(src), n * 4); SetDev(kDevPush, p + n * 4);
        src += n * 4; dwords -= n;
    }
}
HLE_FASTCALL(D3DDevice_SetVertexShaderConstant1, 0) {
    uint32_t reg = a[0];
    if (Recording()) { RecordConstants(reg, a[1], 4); return 0; }
"""),
 ('HLE_FASTCALL(D3DDevice_SetVertexShaderConstant4, 0) {\n    uint32_t reg = a[0], src = a[1];\n', 'HLE_FASTCALL(D3DDevice_SetVertexShaderConstant4, 0) {\n    uint32_t reg = a[0], src = a[1];\n    if (Recording()) { RecordConstants(reg, src, 16); return 0; }\n'),
 ('HLE_FASTCALL(D3DDevice_SetVertexShaderConstantNotInlineFast, 1) {\n    uint32_t reg = a[0], src = a[1], dwords = a[2];\n', 'HLE_FASTCALL(D3DDevice_SetVertexShaderConstantNotInlineFast, 1) {\n    uint32_t reg = a[0], src = a[1], dwords = a[2];\n    if (Recording()) { RecordConstants(reg, src, dwords); return 0; }\n'),
 ('HLE_FASTCALL(D3DDevice_SwitchTexture, 1) {\n    std::lock_guard<std::recursive_mutex> lock(g_lock);\n', """static void SwitchTexture(uint32_t method, uint32_t data, uint32_t format);
static bool Recording();
HLE_FASTCALL(D3DDevice_SwitchTexture, 1) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (Recording()) { uint32_t p = Dev(kDevPush); W32(p, a[0]); W32(p + 4, a[1]); W32(p + 8, a[2]); SetDev(kDevPush, p + 12); return 0; }
    SwitchTexture(a[0], a[1], a[2]);
    return 0;
}
namespace d3d { namespace {
// metodos 0x1B00 + 0x40 por estagio: dados da textura, depois o formato
void TextureMethod(uint32_t m, uint32_t v) {
    static uint32_t switched[4];
    uint32_t stage = (m - 0x1B00) >> 6;
    if (!(m & 0x3C)) switched[stage] = v;
    if ((m & 0x3C) == 4) SwitchTexture(m - 4, switched[stage], v);
    if ((m & 0x3C) == 0x1C && v) LOG_FIRST(4, "d3d: lista troca textura linear, tamanho %08X ignorado", v);
}
} }
static void SwitchTexture(uint32_t method, uint32_t data, uint32_t format) {
"""),
 ('(((a[0] & 0x1FFC) - 0x1B00) >> 6)', '(((method & 0x1FFC) - 0x1B00) >> 6)'),
 ('    W32(h + 4, a[1]);\n    W32(h + 12, a[2]);\n    g_state.textures[stage] = h;\n    return 0;\n', '    W32(h + 4, data);\n    W32(h + 12, format);\n    g_state.textures[stage] = h;\n'),
 ('HLE_STDCALL(D3DDevice_DrawIndexedVertices, 3) {\n    std::lock_guard<std::recursive_mutex> lock(g_lock);\n', """HLE_STDCALL(D3DDevice_DrawIndexedVertices, 3) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (Recording()) {
        Push({kRecordedDraw, a[0], a[1]});
        uint32_t p = Dev(kDevPush), bytes = a[1] * 2; std::memcpy(HostPtr(p), HostPtr(a[2]), bytes); SetDev(kDevPush, p + ((bytes + 3) & ~3u));
        return 0;
    }
"""),
 ('        p += 4;\n        if ((head & 0xA0030003) || n * 4 > end - p) {  // anything but a method header\n            LOG_FIRST(8,', """        p += 4;
        if (head == kRecordedDraw) {
            uint32_t prim = R32(p), count = R32(p + 4), bytes = (count * 2 + 3) & ~3u;
            SyncDeferred();
            if (g_backend) g_backend->Draw(g_state, prim, 0, count, static_cast<const uint8_t*>(HostPtr(p + 8)));
            p += 8 + bytes;
            continue;
        }
        if ((head & 0xA0030003) || n * 4 > end - p) {  // anything but a method header
            LOG_FIRST(8,"""),
 ('            ApplyVisibilityMethod(m, v);\n            if ((m >= kArrayOffsets', """            ApplyVisibilityMethod(m, v);
            if (m >= 0x1B00 && m < 0x1C00) {
                TextureMethod(m, v);
                continue;
            }
            if ((m >= kArrayOffsets"""),
 ('    if (a[1]) LOG_FIRST(1, "d3d: RunPushBuffer fixups are not applied");\n', """    // correcoes: D3DFixup = Common, Data, Lock, Run; a partir de Data+Run, [bytes][posicao na lista][dados]... ate -1
    if (a[1]) for (uint32_t f = R32(a[1] + 4) + R32(a[1] + 12), n; (n = R32(f)) != 0xFFFFFFFF; f += 8 + n) {
        uint32_t at = R32(f + 4);
        if (at > size || n > size - at) { LOG_FIRST(4, "d3d: correcao fora da lista: %u bytes em %X de %X", n, at, size); break; }
        std::memcpy(HostPtr(data + at), HostPtr(f + 8), n);
    }
"""),
)

# DeleteVertexShader embutido no jogo: zera o contador e libera o registro com XMemFree; o gancho 1EC2C0 desvia para ca
t = rd('xdk/d3d8.cpp')
t += """
bool FreeShaderRecord(uint32_t p) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (auto it = g_vs.find(p | 1); it != g_vs.end()) g_vs.erase(it);
    else if (!g_ps.erase(p)) return false;
    mem::FreeSystem(p);
    return true;
}
"""
wr('xdk/d3d8.cpp', t)

# o console leva um instante para enumerar os controles; anunciado ja no XInitDevices, o jogo o ve antes de zerar os proprios registros
sub('xdk/xapi.cpp', ('    UpdatePorts();\n    if (!g_poller) {', '    if (!g_poller) {'))

# --- SSE -> SIMDe
for p in ('xdk/resampler.h', 'xdk/hrtf.h'):
    t = rd(p)
    if '#include <xmmintrin.h>' in t: wr(p, t.replace('#include <xmmintrin.h>', '#define SIMDE_ENABLE_NATIVE_ALIASES\n#include <x86/sse.h>'))
print('runtime adaptado em', D)

# SelectedShader copiava e recalculava o programa inteiro a cada troca (5% da thread do jogo no Fable): guarda o ultimo por (shader, posicao) e so confere o conteudo
sub('xdk/d3d8.cpp', ('''std::shared_ptr<gpu::VertexShader> SelectedShader(uint32_t handle, uint32_t slot) {
    gpu::VertexShader vs;''', '''std::shared_ptr<gpu::VertexShader> SelectedShaderSlow(uint32_t handle, uint32_t slot);
std::shared_ptr<gpu::VertexShader> SelectedShader(uint32_t handle, uint32_t slot) {
    struct Memo { uint32_t handle = 0, slot = 0; std::shared_ptr<gpu::VertexShader> vs, bound; uint8_t in[kInputRegisters * kShaderInputBytes]; };
    static std::vector<Memo> memo(512);
    Memo& m = memo[(handle >> 4 ^ handle >> 11 ^ slot * 7) & 511];
    auto made = handle ? g_vs.find(handle) : g_vs.end();
    const uint8_t* in = handle && made == g_vs.end() ? kernel::g_base + ((handle & ~1u) + kShaderInputs) : nullptr;
    if (m.vs && m.handle == handle && m.slot == slot && (handle || m.bound == g_state.vs) && (!in || !std::memcmp(m.in, in, sizeof m.in)) &&
        (made == g_vs.end() || (!std::memcmp(&m.vs->inputs, &made->second->inputs, sizeof m.vs->inputs) && m.vs->stream_stride == made->second->stream_stride)) &&
        slot * kInstructionDwords + m.vs->program.size() <= g_program_memory.size() && !std::memcmp(m.vs->program.data(), &g_program_memory[slot * kInstructionDwords], m.vs->program.size() * 4)) return m.vs;
    auto bound = g_state.vs; m.vs = SelectedShaderSlow(handle, slot); m.handle = handle; m.slot = slot; m.bound = handle ? nullptr : bound; if (in) std::memcpy(m.in, in, sizeof m.in);
    if (m.vs->program.empty()) { auto r = m.vs; m.vs = nullptr; return r; }
    return m.vs;
}
std::shared_ptr<gpu::VertexShader> SelectedShaderSlow(uint32_t handle, uint32_t slot) {
    gpu::VertexShader vs;'''))

# HP_CLOCK=porcento: relogio do jogo mais lento (teste: o mesmo passo de tempo de um console rapido)
sub('kernel/guest_time.cpp', ('return duration_cast<nanoseconds>(steady_clock::now() - start).count();', 'static const int pc = std::getenv("HP_CLOCK") ? std::atoi(std::getenv("HP_CLOCK")) : 100; auto n = duration_cast<nanoseconds>(steady_clock::now() - start).count(); return pc == 100 ? n : n / 100 * pc;'))

# Constantes chegam por dois caminhos: funcoes (na hora) e comandos escritos pelo proprio jogo na fila (so no desenho seguinte). A fila pendente entra antes, senao um osso velho cai por cima do novo.
t = rd('xdk/d3d8.cpp')
t, n = re.subn(r'(HLE_\w+\(D3DDevice_SetVertexShaderConstant\w*, \d\) \{\n)', r'\1    WalkPending();\n', t)
if n < 4: sys.exit(f'd3d8: {n} funcoes de constantes')
i = t.index('HLE_FASTCALL(D3DDevice_SetVertexShaderConstant1Fast') if t.index('HLE_FASTCALL(D3DDevice_SetVertexShaderConstant1Fast') < t.index('HLE_STDCALL(D3DDevice_SetVertexShaderConstant,') else t.index('HLE_STDCALL(D3DDevice_SetVertexShaderConstant,')
t = t[:i] + 'static void WalkPending();\n' + t[i:]
i = t.index('HLE_STDCALL(D3DDevice_DrawVerticesUP, 4) {')
t = t[:i] + 'static void WalkPending() { static const bool on = !std::getenv("HP_ORDCONST") || std::atoi(std::getenv("HP_ORDCONST")); if (on && !Recording()) d3d::Walk(Dev(kDevPush)); }\n' + t[i:]
wr('xdk/d3d8.cpp', t)

# Quais grupos de 4 constantes foram escritos: a thread do jogo so compara esses (relay.cpp).
h = rd('gpu/backend.h')
h = h.replace('inline uint32_t g_vsc_epoch = 1;', 'inline uint64_t g_vsc_dirty = ~0ull;  // bit = 4 registradores\ninline void VscMark(uint32_t reg);\ninline uint32_t g_vsc_epoch = 1;', 1)
h = h.replace('inline bool g_up = false;', 'inline void VscMark(uint32_t reg) { g_vsc_epoch++; g_vsc_dirty |= 1ull << (reg / 4 & 63); }\ninline bool g_up = false;', 1)
wr('gpu/backend.h', h)
for f in ('xdk/d3d8.cpp', 'gpu/backend_common.cpp'):
    t = rd(f)
    t = re.sub(r'gpu::g_vsc_epoch\+\+, (std::memcpy\(&?)?g_state\.vsc\[([^\]]+)\]', lambda m: f'gpu::VscMark({m[2]}), {m[1] or ""}g_state.vsc[{m[2]}]', t)
    t = t.replace('gpu::g_vsc_epoch++; g_state.vsc[58]', 'gpu::VscMark(58); g_state.vsc[58]')
    print(f, 'epocas sem registro:', [l.strip()[:120] for l in t.split('\n') if 'g_vsc_epoch' in l])
    wr(f, t)

# medidor do som (HP_PROF): ms por segundo de audio em vozes, efeitos do DSP e saida
sub('xdk/dsound.cpp',
 ('void Mix(float* bins) {\n', 'static uint64_t g_mt[3], g_mn, g_mv, g_me; static uint64_t MNow() { return uint64_t(std::chrono::steady_clock::now().time_since_epoch().count()); }\nstatic const bool g_mp = std::getenv("HP_PROF") && std::atoi(std::getenv("HP_PROF"));\nvoid Mix(float* bins) {\n    uint64_t m0 = g_mp ? MNow() : 0;\n'),
 ('    if (g_voice_list.out) AddToBins(bins, kFrame);\n    if (dsp::Loaded() && !g_own_effects) dsp::Run(bins, kFrame);\n', '''    if (g_voice_list.out) AddToBins(bins, kFrame);
    uint64_t m1 = g_mp ? MNow() : 0;
    if (dsp::Loaded() && !g_own_effects) dsp::Run(bins, kFrame);
    if (g_mp) { uint64_t m2 = MNow(); g_mt[0] += m1 - m0; g_mt[1] += m2 - m1; for (auto& [o, v] : g_voices) if (IsHeard(v)) { g_mv++; g_me += v.ears; }
        if (++g_mn == 1500) { std::fprintf(stderr, "[som] por segundo: vozes %.1f ms, efeitos %.1f ms; ouvidas %.1f, com ouvido %.1f\\n", g_mt[0] / 1e6, g_mt[1] / 1e6, g_mv / 1500., g_me / 1500.); g_mt[0] = g_mt[1] = g_mn = g_mv = g_me = 0; } }
'''))

# efeitos do som: mesma conta, sem divisoes na linha de atraso, sem arvore por endereco e sem crosstalk no silencio
sub('xdk/dsp_image.cpp',
 ('''            size_t size = samples.size();
            return samples[(oldest + size - n % size) % size];
''', '''            uint32_t size = uint32_t(samples.size());
            if (n >= size) n %= size;
            uint32_t i = oldest >= n ? oldest - n : oldest + size - n;
            return samples[i];
'''),
 ('            oldest = (oldest + 1) % uint32_t(samples.size());\n', '            if (++oldest == uint32_t(samples.size())) oldest = 0;\n'),
 ('as the effects name them\n', 'as the effects name them\nBuffer* g_direct[0x2000];  // enderecos baixos sem procurar no map: os nos dele nao mudam de lugar\n'),
 ('    g_x.clear();\n', '    g_x.clear();\n    std::fill(std::begin(g_direct), std::end(g_direct), nullptr);\n'),
 ('    return g_x[address];\n', '    if (address >= 0x2000) return g_x[address];\n    Buffer*& p = g_direct[address];\n    if (!p) p = &g_x[address];\n    return *p;\n'),
 ('    void Run(const Buffer* in[2], Buffer* out[2], uint32_t n, bool cancel, bool brief) {\n', '''    void Run(const Buffer* in[2], Buffer* out[2], uint32_t n, bool cancel, bool brief) {
        bool quiet = std::fabs(side[0].leak) < 1e-9f && std::fabs(side[1].leak) < 1e-9f;
        for (uint32_t k = 0; quiet && k < 2; k++) {
            float most = 0;
            for (uint32_t i = 0; i < n; i++) most = std::max(most, std::fabs((*in[k])[i]));
            for (uint32_t i = 0; i < kDelay; i++) most = std::max(most, std::fabs(side[k].played[i]));
            quiet = most < 1e-9f;
        }
        if (quiet) return;
'''))

# vozes: pesos do interpolador em tabela (256 fases) e o trecho em que a voz esta achado uma vez por bloco de 32 amostras, nao a cada amostra
sub('xdk/resampler.h', ('#include <cstdint>\n', '#include <cstdint>\n#include <cstdlib>\n'),
 ('    explicit Resampler(float t) {\n', """    explicit Resampler(float t) {
        struct Table { alignas(16) float w[257][kPoints]; Table() { for (int i = 0; i < 257; i++) { Resampler r(float(i) / 256, 0); for (uint32_t k = 0; k < kPoints; k++) w[i][k] = r.own_[k]; } } };
        static const Table table;
        static const bool full = std::getenv("HP_SOMCHEIO");  // prova: conta exata
        if (full) { *this = Resampler(t, 0); weight_ = own_; return; }
        weight_ = table.w[int(t * 256 + 0.5f) & 511];
    }
    Resampler(float t, int) : weight_(own_) {
"""),
 ('            weight_[i] = before * kApart[i];', '            own_[i] = before * kApart[i];'), ('            weight_[i] *= after;', '            own_[i] *= after;'),
 ('    float weight_[kPoints];\n', '    const float* weight_;\n    float own_[kPoints];\n'))
sub('xdk/dsound.cpp',
 ('    float recent[kMaxChannels][dsound::Resampler::kPoints] = {};\n', '    float recent[kMaxChannels][dsound::Resampler::kPoints] = {};\n    uint32_t run_from = 0, run_to = 0, run_data = 0, run_block = ~0u; const int16_t* run_pcm = nullptr;  // trecho ja conferido, vale durante um MixVoice\n    double bent_for = 1e9, bent_speed = 0;\n'),
 ('bool ReadFrame(Voice& v) {\n', """bool ReadFrame(Voice& v) {
    if (uint32_t f = uint32_t(v.pos); f >= v.run_from && f < v.run_to) {
        const uint32_t channels = v.channels; const int16_t* pcm;
        if (v.tag == 0x69) {
            if (f / 64 != v.run_block) {
                const uint32_t at = v.run_data + f / 64 * 36 * channels;
                if (!mem::IsCommitted(at) || !mem::IsCommitted(at + 36 * channels - 1)) { v.run_to = 0; return ReadFrame(v); }
                v.run_pcm = DecodedBlock(v, at); v.run_block = f / 64;
            }
            pcm = v.run_pcm + f % 64 * channels;
        } else pcm = reinterpret_cast<const int16_t*>(static_cast<const uint8_t*>(HostPtr(v.run_data)) + f * v.align);
        for (uint32_t c = 0; c < channels; c++) {
            float* recent = v.recent[c];
            std::memmove(recent, recent + 1, (dsound::Resampler::kPoints - 1) * sizeof(float));
            int16_t s; std::memcpy(&s, pcm + c, 2); recent[dsound::Resampler::kPoints - 1] = s / 32768.0f;
        }
        v.has_read = true;
        return true;
    }
"""),
 ('    bool there = mem::IsCommitted(first) && mem::IsCommitted(last);\n', """    bool there = mem::IsCommitted(first) && mem::IsCommitted(last);
    if (there && v.channels <= kMaxChannels && (v.tag == 0x69 || (v.bits == 16 && v.align == v.channels * 2))) {
        v.run_from = v.stream || !v.looping ? 0 : FramesOf(v, v.loop_start); v.run_data = at->data; v.run_block = ~0u;
        v.run_to = v.stream ? FramesOf(v, v.packets.front().size) : FramesOf(v, v.looping ? v.loop_start + v.loop_len : v.play_len);
        if (v.tag != 0x69) {  // so ate onde a memoria foi conferida
            v.run_to = std::min(v.run_to, at->frame + 256);
            if (!mem::IsCommitted(at->data + BytesOf(v, v.run_to) - 1)) v.run_to = 0;
        }
    } else v.run_to = 0;
    static const bool full = std::getenv("HP_SOMCHEIO"); if (full) v.run_to = 0;
"""),
 ('    v.block[v.last ^ 1] = -1;', '    v.run_to = 0; v.block[v.last ^ 1] = -1;'),
 ('    double speed = std::floor(std::exp2((PitchOf(v, at) + bent) / 4096.0) * 65536) / 65536;\n', """    double tune = PitchOf(v, at) + bent;
    if (tune != v.bent_for) { v.bent_for = tune; v.bent_speed = std::floor(std::exp2(tune / 4096.0) * 65536) / 65536; }
    double speed = v.bent_speed;
"""))

# estados de desenho: relidos da memoria do jogo so quando ela mudou, e com marca para a thread "grava" nao comparar tudo a cada desenho
sub('gpu/simple_dirty.h', ('inline bool g_simple_tracked = false;\n', 'inline bool g_simple_tracked = false;\ninline bool g_rs_dirty = true, g_tss_dirty = true;  // State::rs e State::tss escritos desde a ultima leitura\n'))
sub('xdk/d3d8.cpp',
 ('void SyncDeferred() {\n', '''bool g_sync_valid = false;
void SyncDeferred() {
    static const uint32_t words = [] { uint32_t most = 0; for (uint32_t i = 0; i < gpu::kRsMax; i++) if (uint32_t g = GuestRs(i); g != kNoState) most = std::max(most, g + 1); return most; }();
    static std::vector<uint32_t> rs_seen(words); static std::array<uint32_t, 4 * kStageStates> tss_seen;
    const void* rs_now = HostPtr(kRenderState); const void* tss_now = HostPtr(kTextureState);
    static const bool always = std::getenv("HP_SYNC") && !std::atoi(std::getenv("HP_SYNC"));
    if (g_sync_valid && !always && !std::memcmp(rs_seen.data(), rs_now, words * 4) && !std::memcmp(tss_seen.data(), tss_now, sizeof tss_seen)) return;
    std::memcpy(rs_seen.data(), rs_now, words * 4); std::memcpy(tss_seen.data(), tss_now, sizeof tss_seen);
    g_sync_valid = true; gpu::g_rs_dirty = gpu::g_tss_dirty = true;
'''),
 ('void SetComplex(uint32_t rs, uint32_t v) {\n', 'void SetComplex(uint32_t rs, uint32_t v) {\n    gpu::g_rs_dirty = true;\n'),
 ('    g_state.tss[stage][state] = v;\n', '    gpu::g_tss_dirty = true;\n    g_state.tss[stage][state] = v;\n'),
 ('        g_state.tss[stage][HostTss(guest)] = v;\n', '        gpu::g_tss_dirty = true;\n        g_state.tss[stage][HostTss(guest)] = v;\n'),
 ('    g_state = gpu::State{};\n', '    g_state = gpu::State{};\n    g_sync_valid = false; gpu::g_rs_dirty = gpu::g_tss_dirty = true;\n'))
t = rd('xdk/d3d8.cpp'); assert t.count('        if (take) g_state.rs[gpu::kRsComplexFirst + i] = value;') == 1
wr('xdk/d3d8.cpp', t.replace('        if (take) g_state.rs[gpu::kRsComplexFirst + i] = value;', '        if (take) g_state.rs[gpu::kRsComplexFirst + i] = value, gpu::g_rs_dirty = true;'))
if 'gpu/simple_dirty.h' not in t:
    t = rd('xdk/d3d8.cpp'); wr('xdk/d3d8.cpp', t.replace('#include "', '#include "gpu/simple_dirty.h"\n#include "', 1))
# chamada indireta: memoria pequena por thread antes das duas tabelas de 8 e 64 MB
sub('cpu/dispatch.cpp', ('    if (target >= g_lo && target < g_hi && g_continuation[target - g_lo]) throw X86Resume{target, ctx.esp};\n    if (X86Func* f = dispatch::Find(target)) {\n', '''    struct Near { uint32_t va; X86Func* f; };
    static thread_local constinit Near near[512] = {};
    Near& n = near[(target >> 4 ^ target >> 13) & 511];
    if (n.va == target && n.f) { n.f(ctx, base); return; }
    if (target >= g_lo && target < g_hi && g_continuation[target - g_lo]) throw X86Resume{target, ctx.esp};
    if (X86Func* f = dispatch::Find(target)) {
        n = {target, f};
'''))

# Lock2 de buffer de vertices tem de marcar a mudanca, senao a captura fica com a copia velha. Os de malha com ossos (ganchos do jogo) vao sempre direto e nao marcam
sub('xdk/d3d8.cpp',
 ('HLE_STDCALL(D3DVertexBuffer_Lock2, 2) {\n', 'extern "C++" { namespace app { bool Skinned(uint32_t data); } }\nHLE_STDCALL(D3DVertexBuffer_Lock2, 2) {\n    if (!(a[1] & 0x80) && !app::Skinned(R32(a[0] + 4))) gpu::MarkDirty(a[0]);\n'))

# HP_LOG=1: todas as linhas do runtime (arquivos, ligacoes, avisos), que na versao final ficam caladas
sub('core/log.cpp', ('    if (!kVerbose && lv < Level::Error) return;\n', '    static const bool all = std::getenv("HP_LOG");\n    if (!kVerbose && !all && lv < Level::Error) return;\n'))

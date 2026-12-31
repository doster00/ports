// Host Linux do port: configuracao, relogio, entrada (SDL2 ou roteiro), som (SDL2 ou nulo) e partida.
#include <SDL2/SDL.h>
#include <execinfo.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <thread>
#include "app/app.h"
#include "audio/audio.h"
#include "core/input.h"
#include "core/log.h"
#include "gpu/backend.h"
#include "kernel/kernel.h"
#include "gles.h"
#include "null_gpu.h"
#include "relay.h"

using Clock = std::chrono::steady_clock;
static int Env(const char* n, int d) { const char* v = std::getenv(n); return v && *v ? std::atoi(v) : d; }
namespace dispatch { bool Load(const std::filesystem::path&); }

namespace input { extern std::atomic<bool> g_playing; extern Clock::time_point g_play_t0; }
namespace app {
const GameInfo kGame = [] {
    GameInfo g{};
    g.title = g.short_title = L"Harry Potter and the Sorcerer's Stone"; g.name = L"hp1"; g.log = "hp1"; g.settings = "hp1.toml";
    g.images = {{"default.xbe", "hp1"}};
    return g;
}();
Renderer DefaultRenderer() { return Renderer::Vulkan; }
static Settings g_settings;
Settings& Get() { return g_settings; }
void Load() {}
void Save() {}
std::filesystem::path ExeDir() { return std::filesystem::read_symlink("/proc/self/exe").parent_path(); }
int Instance() { return 0; }
void* Window() { return nullptr; }
void FilmTick(uint32_t draws);
bool Widescreen() { return Env("HP_WIDE", 0) != 0; }
Mode Desktop() { return {640, 480}; }
Mode Output() { return {640, 480}; }
Mode CachedOutput() { return {640, 480}; }
float RenderScale(uint32_t) { return 1; }
std::recursive_mutex& UiLock() { static std::recursive_mutex m; return m; }
void SplashFirstFrame() {}
bool HandingOver() { return false; }
void FinishHandover() {}
void WaitForFocus() {}
void LoadUiFont(std::vector<uint8_t>) {}
void LoadUiFont(PictureFont) {}
// Atrasado mais de um passo, ou com a GPU ainda nos quadros anteriores: o proximo passo e so logica, sem desenho.
static void Skip(double behind) {
    static int max = Env("HP_SKIP", 0), run = 0;  // 0: o mundo do Fable anda pelo relogio (medido: mesma distancia a 14 e a 22 passos/s) e um passo sem desenho ainda custa ~30 ms
    static uint32_t d0 = 0, heavy = 0; uint32_t d = gles::g_draws; if (!gpu::g_skip) heavy = d - d0; if (d != d0) FilmTick(d - d0); d0 = d;  // filme e livro de abertura: 1 a 3 desenhos; pular la so some com imagens
    bool s = max && run < max && heavy > 12 && (behind > 1.0 || gles::Pending() > 1);
    run = s ? run + 1 : 0; gpu::g_skip = s;
    // teste: 12 passos seguidos de cena cheia = o jogador ja esta em Oakvale; "auto" para de apertar botoes e o roteiro "play" passa a contar daqui
    static int full = 0, need = Env("HP_PLAYDRAWS", 700); full = heavy > uint32_t(need) ? full + 1 : 0;
    if (full == 12 && !input::g_playing.exchange(true)) { input::g_play_t0 = Clock::now(); LOGR("teste: jogo alcancado (%u desenhos)", heavy); }
}
using gles::g_paces;
void Pace(uint32_t rate) {
    g_paces++;
    static int uncap = Env("HP_UNCAP", 0);
    if (uncap) { gpu::g_skip = false; return; }
    static auto next = Clock::now();
    static uint32_t most = uint32_t(Env("HP_RATE", 60));  // imagens por segundo no maximo; a logica e de 25 passos fixos, entao isto nao muda a velocidade
    auto period = std::chrono::nanoseconds(1001000000ull / std::min(rate ? rate : 60, most));
    auto now = Clock::now();
    next += period;
    if (next < now - period * 6) next = now;  // carga ou travada: nao tenta recuperar
    Skip(std::chrono::duration<double>(now - next) / std::chrono::duration<double>(period) + 1);
    std::this_thread::sleep_until(next);
}
}  // namespace app

namespace gles { void OffGuestCore(); }
namespace gpu {
std::unique_ptr<Backend> CreateThreadedBackend(std::unique_ptr<Backend> b) { return b; }
std::unique_ptr<Backend> CreateThreadedBackend(std::unique_ptr<Backend> b, app::Renderer) { return b; }
app::Renderer Renderer(app::Renderer r) { return r; }
std::unique_ptr<Backend> CreateRenderer(app::Renderer) {
#ifdef HP_GLES
    if (!Env("HP_NULL", 0)) return CreateRelay(CreateGles());
#endif
    return CreateNull();
}
}  // namespace gpu

namespace input {
static std::mutex g_lock;
static SDL_GameController* g_pad;
// HP_PAD="t1-t2:start,t3-t4:a ..." em segundos; "auto" alterna Start e A ate haver jogo
struct Step { double from, to; std::string key; };
static std::vector<Step> g_steps;
static bool g_auto;
static double g_talk; }
namespace gles { extern std::atomic<bool> g_bars; }
namespace input {
static Clock::time_point g_t0;
Clock::time_point g_play_t0;
std::atomic<bool> g_playing{false};  // hooks.cpp: o Harry ja se move
void Init() {
    g_t0 = Clock::now();
    if (const char* s = std::getenv("HP_PAD")) {
        g_auto = !std::strncmp(s, "auto", 4);
        for (const char* p = std::strchr(s, g_auto ? ' ' : *s); p && *p;) {
            Step st; char key[32]; int n = 0;
            while (*p == ' ' || *p == ',') p++;
            if (std::sscanf(p, "%lf-%lf:%31[a-z+]%n", &st.from, &st.to, key, &n) != 3) break;
            st.key = key; g_steps.push_back(st); p += n;
        }
    }
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)) LOGE("input: %s", SDL_GetError());
}
static void Press(Pad& p, const std::string& k) {
    static const char* b[] = {"up", "down", "left", "right", "start", "back", "lthumb", "rthumb"};
    static const char* an[] = {"a", "b", "x", "y", "black", "white", "lt", "rt"};
    for (int i = 0; i < 8; i++) { if (k == b[i]) p.buttons |= 1 << i; if (k == an[i]) p.analog[i] = 255; }
    if (k == "fwd") p.ly = 32767; if (k == "bwd") p.ly = -32768; if (k == "stl") p.lx = -32768; if (k == "str") p.lx = 32767;
    if (k == "caml") p.rx = -32768; if (k == "camr") p.rx = 32767;
}
Pad Poll(int port) {
    Pad p;
    if (port) return p;
    std::lock_guard<std::mutex> l(g_lock);
    p.connected = true;  // o console tem sempre o controle embutido
    SDL_GameControllerUpdate();
    if (!g_pad)
        for (int i = 0; i < SDL_NumJoysticks() && !g_pad; i++)
            if (SDL_IsGameController(i) && (g_pad = SDL_GameControllerOpen(i))) LOGR("input: %s", SDL_GameControllerName(g_pad));
    if (g_pad) {
        auto B = [&](SDL_GameControllerButton b) { return SDL_GameControllerGetButton(g_pad, b); };
        auto A = [&](SDL_GameControllerAxis a) { return int(SDL_GameControllerGetAxis(g_pad, a)); };
        const SDL_GameControllerButton d[] = {SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT,
            SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK};
        for (int i = 0; i < 8; i++) p.buttons |= uint16_t(B(d[i]) << i);
        const SDL_GameControllerButton f[] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
            SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_LEFTSHOULDER};
        for (int i = 0; i < 6; i++) p.analog[i] = B(f[i]) ? 255 : 0;
        p.analog[6] = uint8_t(std::max(A(SDL_CONTROLLER_AXIS_TRIGGERLEFT), 0) >> 7);
        p.analog[7] = uint8_t(std::max(A(SDL_CONTROLLER_AXIS_TRIGGERRIGHT), 0) >> 7);
        p.lx = int16_t(A(SDL_CONTROLLER_AXIS_LEFTX)); p.ly = int16_t(-1 - A(SDL_CONTROLLER_AXIS_LEFTY));
        p.rx = int16_t(A(SDL_CONTROLLER_AXIS_RIGHTX)); p.ry = int16_t(-1 - A(SDL_CONTROLLER_AXIS_RIGHTY));
    }
    // Select+Start fecha o jogo; Select+L3 liga o contador (L3 sozinho e do jogo)
    static int held = 0; bool both = (p.buttons >> 4 & 3) == 3; held = both ? held + 1 : 0;
    if (held == 6) { LOGR("Select+Start: fim"); logx::Flush(); kernel::Shutdown(0); }
    static bool l3 = false; bool now3 = (p.buttons >> 5 & 3) == 3; if (now3 && !l3) gles::g_fps = !gles::g_fps; l3 = now3;
    static bool byframe = Env("HP_FRAMECLK", 0);  // roteiro contado em quadros: repetivel
    double t = byframe ? gles::g_paces / 60.0 : std::chrono::duration<double>(Clock::now() - g_t0).count();
    if (g_auto && !g_playing) {
        double c = std::fmod(t, 2.0);
        if (c < 0.2) Press(p, "start"); else if (c > 1.0 && c < 1.2) Press(p, "a"); else if (c > 1.5 && c < 1.7) Press(p, "y");
    }
    if (g_auto) t = g_playing ? std::chrono::duration<double>(Clock::now() - g_play_t0).count() : -1;  // roteiro conta a partir do jogo
    // conversa ou cena (faixas pretas): aperta A e para o relogio do roteiro, para todas as rodadas de medida andarem o mesmo caminho
    if (g_auto && g_playing) {
        static double last = t; double dt = t - last; last = t; if (gles::g_bars) { g_talk += dt; if (std::fmod(t, 1.0) < 0.2) Press(p, "a"); return p; } t -= g_talk;
    }
    for (auto& s : g_steps) if (t >= s.from && t < s.to) Press(p, s.key);
    return p;
}
uint16_t PolledButtons() { return 0; }
bool AnyController() { return g_pad; }
bool PadConnected(int s) { return s == 0; }
uint16_t HeldOnAnyController() { return 0; }
void Rumble(int, uint16_t, uint16_t) {}
}  // namespace input

namespace audio {
static std::function<void(float*, uint32_t)> g_render;
static std::atomic<bool> g_paused{false};
static FILE* g_wav = [] { const char* e = std::getenv("HP_WAV"); return e && *e ? std::fopen(e, "wb") : nullptr; }();  // copia crua: estereo f32 48000
static void Down(const float* in, float* out, uint32_t n) {  // FL FR C SUB BL BR -> estereo
    for (uint32_t i = 0; i < n; i++, in += kChannels, out += 2) {
        float c = in[2] * 0.7071f;
        out[0] = in[0] + c + in[4] * 0.7071f; out[1] = in[1] + c + in[5] * 0.7071f;
    }
}
void StartOutput(std::function<void(float*, uint32_t)> render) {
    g_render = std::move(render);
    SDL_AudioSpec want{}, have{};
    want.freq = kRate; want.format = AUDIO_F32SYS; want.channels = 2; want.samples = uint16_t(Env("HP_AUDIO_SAMPLES", 1024));
    want.callback = [](void*, uint8_t* s, int bytes) { static thread_local bool off = false; if (!off) { off = true; gles::OffGuestCore(); }
        static std::vector<float> mix;
        uint32_t n = uint32_t(bytes) / 8;
        mix.assign(size_t(n) * kChannels, 0.0f);
        if (!g_paused) g_render(mix.data(), n);
        Down(mix.data(), reinterpret_cast<float*>(s), n); static const bool mute = Env("HP_MUDO", 0); if (mute) std::memset(s, 0, size_t(bytes));  // teste em silencio: mistura tudo e nao toca
        if (g_wav) std::fwrite(s, 8, n, g_wav);
    };
    if (Env("HP_AUDIO", 1) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        if (SDL_AudioDeviceID d = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0)) {
            LOGR("audio: %s, %d Hz, %d", SDL_GetCurrentAudioDriver(), have.freq, have.samples);
            SDL_PauseAudioDevice(d, 0);
            return;
        }
        LOGE("audio: %s", SDL_GetError());
    }
    // sem saida: a mistura anda no tempo real e se perde
    std::thread([] {
        pthread_setname_np(pthread_self(), "audio-null");
        std::vector<float> mix(480 * kChannels);
        for (auto next = Clock::now();;) { std::fill(mix.begin(), mix.end(), 0.0f); g_render(mix.data(), 480); if (g_wav) { float o[960]; Down(mix.data(), o, 480); std::fwrite(o, 8, 480, g_wav); } next += std::chrono::milliseconds(10); std::this_thread::sleep_until(next); }
    }).detach();
}
bool IsSurround() { return false; }
bool IsMono() { return false; }
void SetOutputMode(uint32_t) {}
void SetPaused(bool p) { g_paused = p; }
}  // namespace audio

namespace kernel { void WriteState(const std::filesystem::path&) {} }

static void Crash(int sig, siginfo_t* si, void* uc) {
    uint64_t pc = 0;
#ifdef __aarch64__
    pc = static_cast<ucontext_t*>(uc)->uc_mcontext.pc;
#else
    pc = uint64_t(static_cast<ucontext_t*>(uc)->uc_mcontext.gregs[REG_RIP]);
#endif
    std::fprintf(stderr, "sinal %d pc %llx (base %p) endereco %p guest %08llx\n", sig, (unsigned long long)pc, (void*)kernel::g_base, si->si_addr,
                 (unsigned long long)(uint64_t(si->si_addr) - uint64_t(kernel::g_base)));
    void* bt[40]; backtrace_symbols_fd(bt, backtrace(bt, 40), 2);
    if (kernel::Thread* t = kernel::Current(); t && t->ctx) kernel::LogGuestStack(*t->ctx, 128);
    if (kernel::Thread* t = kernel::Current(); t && t->ctx) {  // memoria em volta de esi/edi/ebx: acha quem escreveu por cima
        int fd[2]; if (!pipe(fd)) for (uint32_t r : {t->ctx->esi, t->ctx->edi, t->ctx->ebx}) {
            std::fprintf(stderr, "--- %08X\n", r);
            for (uint32_t p = (r & ~15u) - 128; p < (r & ~15u) + 160; p += 16) {
                uint32_t w[4]; if (write(fd[1], kernel::g_base + p, 16) != 16) continue;  // endereco invalido: EFAULT, sem nova queda
                if (read(fd[0], w, 16) != 16) break;
                std::fprintf(stderr, "%08X  %08X %08X %08X %08X\n", p, w[0], w[1], w[2], w[3]);
            }
        }
    }
    logx::Flush();
    std::_Exit(128 + sig);
}

// uma linha a cada HP_STATLOG segundos: compassos (Swap), desenhos, vertices e CPU do processo
namespace app { extern std::atomic<uint32_t> g_logic; }
namespace sampler { void Stacks(const char* thread); }
static void Stats() {
    pthread_setname_np(pthread_self(), "stats");
    uint32_t l0 = 0, p0 = 0, d0 = 0, v0 = 0, i0 = 0; double c0 = 0;
    const int every = std::max(1, Env("HP_STATLOG", 1)); uint32_t seen = 0; int still = 0;
    for (int s = 1;; s++) {
        sleep(1); if (uint32_t p = gles::g_paces; p != seen) { if (still >= 20) std::fprintf(stderr, "voltou a andar depois de %d s\n", still); seen = p; still = 0; }
        else if (++still == 20) { std::fprintf(stderr, "PARADO: %d s sem imagem nova, aos %d s; pilhas:\n", still, s); sampler::Stacks("guest"); sampler::Stacks("grava"); sampler::Stacks("render"); }
        if (s % every) continue; timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); double c = t.tv_sec + t.tv_nsec / 1e9;
        int rss = 0, heat = 0; if (FILE* f = std::fopen("/proc/self/statm", "r")) { int a = 0, b = 0; if (std::fscanf(f, "%d %d", &a, &b) == 2) rss = b / 256; std::fclose(f); } if (FILE* f = std::fopen("/sys/class/thermal/thermal_zone0/temp", "r")) { if (std::fscanf(f, "%d", &heat) == 1) heat /= 1000; std::fclose(f); }
        uint32_t p = gles::g_paces, d = gpu::g_null.draws + gles::g_draws, v = gpu::g_null.verts + gles::g_verts, i = gles::g_presents;
        std::fprintf(stderr, "[hp1] %d s: passos=%u logica=%u imagens=%u desenhos=%u vert=%u cpu=%.0f%% rss=%d t=%d%s\n", s, (p - p0) / every, (app::g_logic - l0) / every, (i - i0) / every, (d - d0) / every, (v - v0) / every, (c - c0) * 100 / every, rss, heat, gles::g_bars ? " conversa" : "");
        l0 = app::g_logic; p0 = p; d0 = d; v0 = v; i0 = i; c0 = c;
    }
}
namespace sampler { void Start(); void Dump(); }
extern "C" __attribute__((weak)) int __llvm_profile_write_file();  // so na compilacao de perfil
int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : (app::ExeDir() / "assets").string(), hdd = argc > 2 ? argv[2] : (app::ExeDir() / "hdd").string();
    logx::Init((app::ExeDir() / "logs").string(), "hp1");
    struct sigaction sa{}; sa.sa_sigaction = Crash; sa.sa_flags = SA_SIGINFO;
    for (int s : {SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE}) sigaction(s, &sa, nullptr);
    std::ifstream f(dir + "/default.xbe", std::ios::binary);
    std::vector<uint8_t> xbe((std::istreambuf_iterator<char>(f)), {});
    if (xbe.empty()) { LOGE("sem %s/default.xbe", dir.c_str()); return 1; }
    gles::g_fps = Env("HP_FPS", 0) != 0;
    signal(SIGTERM, [](int) { std::_Exit(0); });
    input::Init();
    sampler::Start();
    if (Env("HP_STATLOG", 1)) std::thread(Stats).detach();
    dispatch::Load({});
    if (!kernel::Boot(std::move(xbe), "default.xbe", dir, hdd)) return 1;
    for (int limit = Env("HP_SECS", 0), s = 0;; s++) { if (limit && s >= limit) { sampler::Dump(); if (__llvm_profile_write_file) __llvm_profile_write_file(); kernel::Shutdown(0); } sleep(1); }
}

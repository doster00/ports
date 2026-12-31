// Perfil por amostragem sem perf: HP_SAMPLE="thread:arquivo" grava PC e LR a cada ms de CPU da thread; ../../scripts/perfil.sh traduz.
#include <dlfcn.h>
#include <execinfo.h>
#include <sys/prctl.h>
#include <signal.h>
#include <sys/syscall.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include <dirent.h>
#include <link.h>
#include "kernel/kernel.h"
namespace input { extern std::atomic<bool> g_playing; }
namespace sampler {
static constexpr size_t kMax = 1 << 17;
static uint64_t (*g_buf)[2]; static constexpr int kDeep = 40; static uint32_t (*g_stk)[kDeep]; static std::atomic<size_t> g_n{0}; static std::string g_file; static std::atomic<bool> g_on{false};
static void Hit(int, siginfo_t*, void* uc) {
#ifdef __aarch64__
    size_t i = g_n++; if (i >= kMax) return; auto& m = static_cast<ucontext_t*>(uc)->uc_mcontext; g_buf[i][0] = m.pc; g_buf[i][1] = m.regs[30];
    if (kernel::Thread* t = kernel::Current(); t && t->ctx && g_stk) {  // enderecos de volta na pilha do jogo: valor no codigo e precedido de um call
        const uint8_t* b = kernel::g_base; uint32_t sp = t->ctx->esp & ~3u; int k = 0;
        for (int j = 0; j < 1500 && k < kDeep; j++, sp += 4) { if (sp >= t->stack_top && t->stack_top > t->ctx->esp) break; if (sp - t->stack_top + 0x1000000u > 0x2000000u) break; uint32_t v; memcpy(&v, b + sp, 4); if (v < 0x11000 || v > 0x1FA4E0) continue; const uint8_t* c = b + v; if (c[-5] == 0xE8 || (c[-2] == 0xFF && (c[-1] & 0x38) == 0x10) || (c[-3] == 0xFF && (c[-2] & 0x38) == 0x10) || (c[-6] == 0xFF && (c[-5] & 0x38) == 0x10)) g_stk[i][k++] = v; }
    }
#endif
}
void Dump() {
    if (g_file.empty() || !g_buf) return; FILE* f = fopen(g_file.c_str(), "w"); if (!f) return; size_t n = std::min(g_n.load(), kMax);
    struct Map { uint64_t a, b, base; std::string so; }; std::vector<Map> maps; char l[600];  // dladdr por amostra levava minutos com 50 mil simbolos
    if (FILE* m = fopen("/proc/self/maps", "r")) { while (fgets(l, sizeof l, m)) { unsigned long long a, b, o; char pr[8], path[400] = "?"; if (sscanf(l, "%llx-%llx %7s %llx %*s %*s %399s", &a, &b, pr, &o, path) < 4) continue; const char* s = strrchr(path, '/'); std::string so = s ? s + 1 : path; uint64_t base = a - o; for (auto& q : maps) if (q.so == so) { base = q.base; break; } maps.push_back({a, b, base, so}); } fclose(m); }
    for (size_t i = 0; i < n; i++) for (int j = 0; j < 2; j++) { const char* so = "?"; uint64_t p = g_buf[i][j], off = p; for (auto& q : maps) if (p >= q.a && p < q.b) { so = q.so.c_str(); off = p - q.base; break; } fprintf(f, "%s %llx%c", so, (unsigned long long)off, ' '); if (j) { for (int q = 0; q < kDeep && g_stk[i][q]; q++) fprintf(f, "%x ", g_stk[i][q]); fputc('\n', f); } }
    fclose(f);
}
// HP_BT="segundo:vezes:intervalo_ms[:nome]"  mostra a pilha das threads "guest" (tempo de parede: acha esperas)
static void Bt(int) { void* bt[24]; char n[32] = {}; prctl(PR_GET_NAME, n); int k = backtrace(bt, 24); static std::atomic_flag busy; while (busy.test_and_set()) usleep(100); dprintf(2, "[bt] %s %d\n", n, int(syscall(SYS_gettid))); backtrace_symbols_fd(bt + 2, k - 2, 2); busy.clear(); }
// pilha de agora de cada thread cujo nome comeca assim (para o registro, quando o jogo para)
void Stacks(const char* name) {
    struct sigaction sa{}; sa.sa_handler = Bt; sa.sa_flags = SA_RESTART; sigaction(SIGUSR2, &sa, nullptr); DIR* d = opendir("/proc/self/task"); if (!d) return;
    while (dirent* t = readdir(d)) { char p[300], c[32] = {}; snprintf(p, sizeof p, "/proc/self/task/%s/comm", t->d_name); FILE* f = fopen(p, "r"); if (!f) continue; if (!fgets(c, sizeof c, f)) c[0] = 0; fclose(f); if (!strncmp(c, name, strlen(name))) syscall(SYS_tgkill, getpid(), atoi(t->d_name), SIGUSR2); }
    closedir(d);
}
static void StartBt() {
    const char* e = getenv("HP_BT"); if (!e) return; static int at, n, ms; static char name[32] = "guest"; if (sscanf(e, "%d:%d:%d:%31[^\n]", &at, &n, &ms, name) < 3) return;
    struct sigaction sa{}; sa.sa_handler = Bt; sa.sa_flags = SA_RESTART; sigaction(SIGUSR2, &sa, nullptr);
    std::thread([] {
        sleep(unsigned(at)); for (int i = 0; i < n; i++) {
            dprintf(2, "[bt] ==== amostra %d\n", i); DIR* d = opendir("/proc/self/task");
            while (dirent* t = readdir(d)) { char p[300], c[32] = {}; snprintf(p, sizeof p, "/proc/self/task/%s/comm", t->d_name); FILE* f = fopen(p, "r"); if (!f) continue; if (!fgets(c, sizeof c, f)) c[0] = 0; fclose(f); if (!strncmp(c, name, strlen(name))) syscall(SYS_tgkill, getpid(), atoi(t->d_name), SIGUSR2); }
            closedir(d); usleep(unsigned(ms) * 1000);
        }
    }).detach();
}
void Start() {
    StartBt();
    const char* e = getenv("HP_SAMPLE"); if (!e) return; const char* c = strchr(e, ':'); if (!c) return; std::string name(e, c); g_file = c + 1; int delay = getenv("HP_SAMPLE_AT") ? atoi(getenv("HP_SAMPLE_AT")) : 30;
    g_buf = static_cast<uint64_t(*)[2]>(calloc(kMax, 16)); g_stk = static_cast<uint32_t(*)[kDeep]>(calloc(kMax, sizeof *g_stk)); struct sigaction sa{}; sa.sa_sigaction = Hit; sa.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGPROF, &sa, nullptr);
    std::thread([name, delay] {
        if (delay >= 0) sleep(unsigned(delay)); else { while (!input::g_playing) sleep(1); sleep(unsigned(-delay)); }  // negativo: conta do inicio do jogo
        DIR* d = opendir("/proc/self/task"); while (dirent* t = readdir(d)) {
            char p[300], n[32] = {}; snprintf(p, sizeof p, "/proc/self/task/%s/comm", t->d_name); FILE* f = fopen(p, "r"); if (!f) continue; if (!fgets(n, sizeof n, f)) n[0] = 0; fclose(f); n[strcspn(n, "\n")] = 0; if (strncmp(n, name.c_str(), name.size())) continue;
            int tid = atoi(t->d_name); sigevent ev{}; ev.sigev_notify = SIGEV_THREAD_ID; ev.sigev_signo = SIGPROF; ev._sigev_un._tid = tid; clockid_t ck = clockid_t((~unsigned(tid) << 3) | 6); timer_t tm;
            if (!timer_create(ck, &ev, &tm)) { itimerspec it{{0, 1000000}, {0, 1000000}}; timer_settime(tm, 0, &it, nullptr); fprintf(stderr, "[perfil] %s tid %d\n", n, tid), ({ if (!getenv("HP_SAMPLE_ALL")) break; }); } else perror("timer_create");
        } closedir(d);
    }).detach();
}
}

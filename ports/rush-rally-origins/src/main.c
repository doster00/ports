/*
 * main.c -- carregador do Rush Rally Origins (libRushRallyRemastered.so, arm64)
 * para Linux/glibc (dArkOS). Usa o android_native_app_glue embutido na .so:
 * chama ANativeActivity_onCreate e simula o ciclo de vida da Activity.
 *
 * Variáveis: RR_SO (caminho da .so), RR_ASSETS (pasta de assets),
 *            RR_SAVEDIR (dados do jogo), RR_SWAPAB=1, RR_UIMODE (1 normal, 4 TV).
 */
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#include "elf_loader.h"
#include "jni.h"
#include "ndk.h"

void bionic_init(void);
void *bionic_resolve(const char *name);

static void crash(int sig, siginfo_t *si, void *uc_) {
  ucontext_t *uc = uc_;
  uintptr_t pc = uc->uc_mcontext.pc, lr = uc->uc_mcontext.regs[30];
  fprintf(stderr, "\n=== FALHA sinal %d em %p (endereço %p), thread %ld ===\n", sig, (void *)pc,
          si->si_addr, (long)gettid());
  uintptr_t off;
  const char *n;
  if ((n = so_addr_name(&g_so, pc, &off)))
    fprintf(stderr, "  pc = so+0x%lx (%s+0x%lx)\n", (unsigned long)(pc - (uintptr_t)g_so.base), n, (unsigned long)off);
  if ((n = so_addr_name(&g_so, lr, &off)))
    fprintf(stderr, "  lr = so+0x%lx (%s+0x%lx)\n", (unsigned long)(lr - (uintptr_t)g_so.base), n, (unsigned long)off);
  else
    fprintf(stderr, "  lr = %p\n", (void *)lr);
  uintptr_t fp = uc->uc_mcontext.regs[29];
  for (int i = 0; i < 24 && fp; i++) {
    uintptr_t *f = (uintptr_t *)fp;
    uintptr_t ra = f[1];
    if (!ra) break;
    if ((n = so_addr_name(&g_so, ra, &off)))
      fprintf(stderr, "  #%d so+0x%lx (%s+0x%lx)\n", i, (unsigned long)(ra - (uintptr_t)g_so.base), n, (unsigned long)off);
    else
      fprintf(stderr, "  #%d %p\n", i, (void *)ra);
    if (f[0] <= fp) break;
    fp = f[0];
  }
  for (int i = 0; i < 31; i++)
    fprintf(stderr, "x%-2d=%016lx%s", i, (unsigned long)uc->uc_mcontext.regs[i], i % 4 == 3 ? "\n" : " ");
  fprintf(stderr, "\n");
  fflush(stderr);
  _exit(128 + sig);
}

static void install_crash(void) {
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_sigaction = crash;
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
  static char altstack[64 * 1024];
  stack_t ss = {.ss_sp = altstack, .ss_size = sizeof altstack};
  sigaltstack(&ss, NULL);
  int sigs[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
  for (unsigned i = 0; i < sizeof sigs / sizeof sigs[0]; i++) sigaction(sigs[i], &sa, NULL);
  signal(SIGPIPE, SIG_IGN);
}

static void on_term(int s) { g_quit_requested = 1; }

/* RuApp::SetFixedFDT(float): intervalo-alvo do limitador de quadro em RuApp::Update. Ao entrar na corrida
 * o jogo passava inf (1/0, lista de fps vazia por MIN/MAX_SWAP_INTERVAL=0) e o limitador girava para sempre
 * (tela preta, thread principal em R). A causa foi corrigida em glue.c; o gancho fica como rede de segurança:
 * troca valor não finito por RR_FDT (padrão 1/30) e loga cada valor novo com quem chamou. */
#include <math.h>
#include <sys/mman.h>
static float g_fdt_fallback = 1.0f / 30.0f;
__attribute__((noinline)) static void hook_SetFixedFDT(uint8_t *app, float v) {
  static float last = -12345.f;
  uintptr_t ra = (uintptr_t)__builtin_return_address(0);
  float use = isfinite(v) ? v : g_fdt_fallback; /* -1 = sem limite fixo (legítimo) */
  if (v != last) {
    fprintf(stderr, "[fdt] SetFixedFDT(%g) -> %g, chamador so+0x%lx\n", v, use, (unsigned long)(ra - (uintptr_t)g_so.base));
    last = v;
  }
  float *cur = (float *)(app + 452);
  if (use != *cur) *(float *)(app + 456) = 0.f;
  *cur = use;
}
static void install_hooks(void) {
  const char *e = getenv("RR_FDT");
  if (e && atof(e) >= 0) g_fdt_fallback = (float)atof(e);
  uint32_t *f = so_sym(&g_so, "_ZN5RuApp11SetFixedFDTEf");
  if (!f || f[0] != 0xbd41c401 /* ldr s1,[x0,#452] */) {
    fprintf(stderr, "[main] aviso: SetFixedFDT não encontrada/diferente, sem gancho\n");
    return;
  }
  uintptr_t pg = (uintptr_t)f & ~4095UL;
  mprotect((void *)pg, 8192, PROT_READ | PROT_WRITE | PROT_EXEC);
  f[0] = 0x58000050; /* ldr x16, #8 */
  f[1] = 0xd61f0200; /* br x16 */
  *(uint64_t *)&f[2] = (uint64_t)(uintptr_t)hook_SetFixedFDT;
  mprotect((void *)pg, 8192, PROT_READ | PROT_EXEC);
  __builtin___clear_cache((char *)f, (char *)(f + 4));
  fprintf(stderr, "[main] gancho SetFixedFDT (inf -> %g)\n", g_fdt_fallback);
}

static void msleep(int ms) {
  struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
  nanosleep(&ts, NULL);
}

int main(int argc, char **argv) {
  setvbuf(stderr, NULL, _IOLBF, 0);
  install_crash();
  signal(SIGTERM, on_term);
  signal(SIGINT, on_term);
  bionic_init();

  const char *so = getenv("RR_SO");
  if (!so) so = "libRushRallyRemastered.so";
  char savedir[4096]; /* realpath com fortify exige PATH_MAX */
  const char *sd = getenv("RR_SAVEDIR");
  if (!sd) sd = "save";
  mkdir(sd, 0755);
  if (!realpath(sd, savedir)) snprintf(savedir, sizeof savedir, "%s", sd);

  if (so_load_file(&g_so, so, bionic_resolve) != 0) return 1;
  if (g_so.unresolved) fprintf(stderr, "[main] aviso: %d imports sem resolução\n", g_so.unresolved);
  so_run_init(&g_so);
  install_hooks();
  /* o jogo grava globaldata.dat, savedata.rr e o cache de shaders em caminho relativo */
  if (chdir(savedir) != 0) fprintf(stderr, "[main] aviso: chdir(%s) falhou\n", savedir);

  void *vm, *env, *act_obj;
  jni_init(&vm, &env, &act_obj, savedir);
  jni_set_text_callbacks(so_sym(&g_so, "Java_brownmonster_rusdk_ruapp_RuAppHelpers_onTextInputRecieved"),
                         so_sym(&g_so, "Java_brownmonster_rusdk_ruapp_RuAppHelpers_onTextInputCancelled"));

  int (*jni_onload)(void *, void *) = (int (*)(void *, void *))so_sym(&g_so, "JNI_OnLoad");
  if (jni_onload) fprintf(stderr, "[main] JNI_OnLoad -> 0x%x\n", jni_onload(vm, NULL));

  void (*on_create)(ANativeActivity *, void *, size_t) =
      (void (*)(ANativeActivity *, void *, size_t))so_sym(&g_so, "ANativeActivity_onCreate");
  if (!on_create) { fprintf(stderr, "[main] sem ANativeActivity_onCreate\n"); return 1; }

  static ANativeActivityCallbacks cbs;
  static ANativeActivity act;
  act.callbacks = &cbs;
  act.vm = vm;
  act.env = env;
  act.clazz = act_obj;
  act.internalDataPath = strdup(savedir);
  act.externalDataPath = strdup(savedir);
  act.sdkVersion = 30;
  act.assetManager = ndk_asset_manager();
  act.obbPath = strdup(savedir);

  fprintf(stderr, "[main] ANativeActivity_onCreate (dados em %s)\n", savedir);
  on_create(&act, NULL, 0);
  if (cbs.onStart) cbs.onStart(&act);
  if (cbs.onResume) cbs.onResume(&act);
  if (cbs.onNativeWindowCreated) cbs.onNativeWindowCreated(&act, ndk_window());
  if (cbs.onInputQueueCreated) cbs.onInputQueueCreated(&act, ndk_input_queue());
  if (cbs.onWindowFocusChanged) cbs.onWindowFocusChanged(&act, 1);
  fprintf(stderr, "[main] ciclo de vida inicial enviado\n");

  while (!g_quit_requested) msleep(50);

  fprintf(stderr, "[main] saindo: onPause/onStop (o jogo grava aqui)\n");
  if (cbs.onWindowFocusChanged) cbs.onWindowFocusChanged(&act, 0);
  if (cbs.onPause) cbs.onPause(&act);
  if (cbs.onSaveInstanceState) { size_t sz; free(cbs.onSaveInstanceState(&act, &sz)); }
  if (cbs.onStop) cbs.onStop(&act);
  msleep(500);
  sync();
  fprintf(stderr, "[main] fim\n");
  _exit(0);
}

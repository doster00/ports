/*
 * main.c -- carregador de Wonder Boy: The Dragon's Trap (libwb.so, arm64)
 * para Linux/glibc (dArkOS). O jogo usa SDL2 diretamente + JNI mínimo + AAssetManager/OBB.
 *
 * Variáveis: WB_SO (caminho da libwb.so), WB_ASSETS (pasta com conteúdo do OBB),
 *            WB_SAVEDIR (dados/saves do jogo), WB_LOCALE (padrão "en").
 */
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>

#include "elf_loader.h"
#include "jni.h"
#include "ndk.h"

/* Código Bionic lê slots TLS em tpidr_el0+N (canário da pilha = slot 5, +40). No glibc aarch64 o TLS do
 * executável começa em tp+16; este bloco (primeiro TLS do binário) cobre tp+16..tp+80 para que nenhuma
 * biblioteca glibc (Mali, SDL) grave ali. Conferir com readelf que bionic_tls_reserve fica no offset 0. */
__thread uintptr_t bionic_tls_reserve[8] __attribute__((aligned(16), used));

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

int main(int argc, char **argv) {
  setvbuf(stderr, NULL, _IOLBF, 0);
  setvbuf(stdout, NULL, _IOLBF, 0);
  install_crash();
  signal(SIGTERM, on_term);
  signal(SIGINT, on_term);
  bionic_init();

  const char *so = getenv("WB_SO");
  if (!so) so = "libwb.so";

  const char *assets_env = getenv("WB_ASSETS");
  char resdir[4096];
  if (assets_env && *assets_env) {
    if (!realpath(assets_env, resdir)) snprintf(resdir, sizeof resdir, "%s", assets_env);
  } else {
    snprintf(resdir, sizeof resdir, "assets");
  }
  setenv("WB_ASSETS", resdir, 1);

  char savedir[4096];
  const char *sd = getenv("WB_SAVEDIR");
  if (!sd) sd = "save";
  mkdir(sd, 0755);
  if (!realpath(sd, savedir)) snprintf(savedir, sizeof savedir, "%s", sd);

  if (so_load_file(&g_so, so, bionic_resolve) != 0) return 1;
  if (g_so.unresolved) fprintf(stderr, "[main] aviso: %d imports sem resolução\n", g_so.unresolved);
  so_run_init(&g_so);

  if (chdir(savedir) != 0) fprintf(stderr, "[main] aviso: chdir(%s) falhou\n", savedir);

  void *vm, *env, *act_obj;
  jni_init(&vm, &env, &act_obj, savedir);

  int (*jni_onload)(void *, void *) = (int (*)(void *, void *))so_sym(&g_so, "JNI_OnLoad");
  if (jni_onload) fprintf(stderr, "[main] JNI_OnLoad -> 0x%x\n", jni_onload(vm, NULL));

  void (*init_jni)(void *, void *, void *) =
      (void (*)(void *, void *, void *))so_sym(&g_so, "Java_com_dotemu_wonderboy_dragonstrap_WonderboyActivity_initJNIGame");
  if (init_jni) {
    fprintf(stderr, "[main] chamando initJNIGame\n");
    init_jni(env, act_obj, ndk_asset_manager());
  }

  void (*set_res)(void *, void *, void *) =
      (void (*)(void *, void *, void *))so_sym(&g_so, "Java_com_dotemu_wonderboy_dragonstrap_WonderboyActivity_setGameResourcePath");
  if (set_res) {
    fprintf(stderr, "[main] chamando setGameResourcePath(%s)\n", resdir);
    set_res(env, act_obj, jni_new_string(resdir));
  }

  void (*set_loc)(void *, void *, void *) =
      (void (*)(void *, void *, void *))so_sym(&g_so, "Java_com_dotemu_wonderboy_dragonstrap_WonderboyActivity_setLocale");
  if (set_loc) {
    const char *loc = getenv("WB_LOCALE");
    if (!loc || !*loc) loc = "en";
    fprintf(stderr, "[main] chamando setLocale(%s)\n", loc);
    set_loc(env, act_obj, jni_new_string(loc));
  }

  int (*sdl_main)(int, char **) = (int (*)(int, char **))so_sym(&g_so, "SDL_main");
  if (!sdl_main) {
    fprintf(stderr, "[main] erro: SDL_main não encontrado em %s\n", so);
    return 1;
  }

  fprintf(stderr, "[main] entrando em SDL_main...\n");
  int rc = sdl_main(argc, argv);
  fprintf(stderr, "[main] SDL_main retornou %d\n", rc);
  return rc;
}

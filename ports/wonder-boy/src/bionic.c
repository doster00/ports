/*
 * bionic.c -- diferenças de ABI bionic (Android arm64) x glibc (aarch64).
 *
 * Só traduz o que difere de verdade; o resto vai direto para a glibc via dlsym.
 *  - pthread_mutex_t (40 x 48 bytes), pthread_attr_t (56 x 64), sem_t (16 x 32):
 *    o objeto bionic guarda um ponteiro para o objeto glibc real.
 *  - __sF/stdin/stdout/stderr, sigaction (layout LP64 diferente), sysconf (constantes),
 *    strerror_r (XSI), dl_iterate_phdr (inclui a .so carregada à mão, p/ exceções C++),
 *    dlopen/dlsym, rede (offline: getaddrinfo falha), termios.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <link.h>
#include <locale.h>
#include <netdb.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <unistd.h>
#include <wchar.h>

#include "elf_loader.h"
#include "ndk.h"

#define LOG(...) fprintf(stderr, "[bionic] " __VA_ARGS__)

static void *(*egl_resolve)(const char *) = NULL; /* não usado (SDL2 direto) */
static void *(*sles_resolve)(const char *) = NULL;

typedef struct {
  void *cookie;
  int (*readfn)(void *, char *, int);
  int (*writefn)(void *, const char *, int);
  off_t (*seekfn)(void *, off_t, int);
  int (*closefn)(void *);
} funopen_ctx;

static ssize_t funopen_read(void *c, char *buf, size_t sz) {
  funopen_ctx *f = c;
  return f->readfn ? f->readfn(f->cookie, buf, (int)sz) : -1;
}
static ssize_t funopen_write(void *c, const char *buf, size_t sz) {
  funopen_ctx *f = c;
  return f->writefn ? f->writefn(f->cookie, buf, (int)sz) : -1;
}
static int funopen_seek(void *c, off64_t *off, int whence) {
  funopen_ctx *f = c;
  if (!f->seekfn) return -1;
  off_t r = f->seekfn(f->cookie, (off_t)*off, whence);
  if (r < 0) return -1;
  *off = r;
  return 0;
}
static int funopen_close(void *c) {
  funopen_ctx *f = c;
  int r = f->closefn ? f->closefn(f->cookie) : 0;
  free(f);
  return r;
}
static FILE *w_funopen(const void *cookie,
                       int (*readfn)(void *, char *, int),
                       int (*writefn)(void *, const char *, int),
                       off_t (*seekfn)(void *, off_t, int),
                       int (*closefn)(void *)) {
  funopen_ctx *f = calloc(1, sizeof *f);
  f->cookie = (void *)cookie;
  f->readfn = readfn;
  f->writefn = writefn;
  f->seekfn = seekfn;
  f->closefn = closefn;
  cookie_io_functions_t io = {
    .read = readfn ? funopen_read : NULL,
    .write = writefn ? funopen_write : NULL,
    .seek = seekfn ? funopen_seek : NULL,
    .close = funopen_close,
  };
  const char *mode = (readfn && writefn) ? "r+" : (writefn ? "w" : "r");
  FILE *fp = fopencookie(f, mode, io);
  if (!fp) free(f);
  return fp;
}

void *jni_resolve(const char *name);

/* ------------------------------------------------------------ stdio */
#define BIONIC_FILE_SZ 152
static char fake_sF[3 * BIONIC_FILE_SZ];
static FILE *b_stdin, *b_stdout, *b_stderr;

static FILE *fx(FILE *f) {
  uintptr_t p = (uintptr_t)f, b = (uintptr_t)fake_sF;
  if (p >= b && p < b + sizeof fake_sF) {
    int i = (p - b) / BIONIC_FILE_SZ;
    return i == 0 ? stdin : i == 1 ? stdout : stderr;
  }
  return f;
}
static int w_fprintf(FILE *f, const char *fmt, ...) {
  va_list ap; va_start(ap, fmt);
  int r = vfprintf(fx(f), fmt, ap);
  va_end(ap);
  return r;
}
static int w_vfprintf(FILE *f, const char *fmt, va_list ap) { return vfprintf(fx(f), fmt, ap); }
static int w_fputs(const char *s, FILE *f) { return fputs(s, fx(f)); }
static int w_fputc(int c, FILE *f) { return fputc(c, fx(f)); }
static wint_t w_fputwc(wchar_t c, FILE *f) { return fputwc(c, fx(f)); }
static size_t w_fwrite(const void *p, size_t s, size_t n, FILE *f) { return fwrite(p, s, n, fx(f)); }
static size_t w_fread(void *p, size_t s, size_t n, FILE *f) { return fread(p, s, n, fx(f)); }
static int w_fflush(FILE *f) { return fflush(f ? fx(f) : NULL); }
static int w_fileno(FILE *f) { return fileno(fx(f)); }
static int w_setvbuf(FILE *f, char *b, int m, size_t s) { return setvbuf(fx(f), b, m, s); }
static void w_setbuf(FILE *f, char *b) { setbuf(fx(f), b); }
static int w_getc(FILE *f) { return getc(fx(f)); }
static int w_ungetc(int c, FILE *f) { return ungetc(c, fx(f)); }
static wint_t w_getwc(FILE *f) { return getwc(fx(f)); }
static wint_t w_ungetwc(wint_t c, FILE *f) { return ungetwc(c, fx(f)); }
static char *w_fgets(char *s, int n, FILE *f) { return fgets(s, n, fx(f)); }
static int w_feof(FILE *f) { return feof(fx(f)); }
static int w_ferror(FILE *f) { return ferror(fx(f)); }
static int w_fclose(FILE *f) { FILE *r = fx(f); return r == f ? fclose(f) : 0; }

/* ----------------------------------------------------------- pthread */
/*
 * Os objetos bionic (mutex/cond/rwlock/sem) são arrays de int32: alinhamento de 4 bytes.
 * Não dá para guardar ponteiro de 8 bytes com atômico neles nem usar o objeto glibc
 * no lugar (cond/mutex da glibc usam atômicos de 64 bits). O 1º int32 guarda
 * 0x10000 + índice numa tabela de objetos glibc reais; valores < 0x10000 são os
 * inicializadores estáticos do bionic (mutex: 0, RECURSIVE 0x4000, ERRORCHECK 0x8000).
 */
static pthread_mutex_t init_lock = PTHREAD_MUTEX_INITIALIZER;
#define HCH 1024
static void **g_hchunks[8192];
static uint32_t g_hnext = 1;
#define HBASE 0x10000u

static uint32_t h_put(void *p) {
  uint32_t i = g_hnext++;
  uint32_t c = i / HCH;
  if (c >= 8192) { LOG("tabela de objetos pthread cheia\n"); abort(); }
  if (!g_hchunks[c]) g_hchunks[c] = calloc(HCH, sizeof(void *));
  g_hchunks[c][i % HCH] = p;
  return i;
}
static void *h_get(uint32_t i) { return g_hchunks[i / HCH][i % HCH]; }

enum { HK_MUTEX, HK_COND, HK_RWLOCK, HK_SEM };
static void *h_create(int kind, uint32_t st, const void *attr, unsigned semval) {
  switch (kind) {
  case HK_MUTEX: {
    pthread_mutex_t *m = malloc(sizeof *m);
    if (attr) { pthread_mutex_init(m, attr); return m; }
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    if ((st & 0xc000) == 0x4000) pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    else if ((st & 0xc000) == 0x8000) pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutex_init(m, &a);
    pthread_mutexattr_destroy(&a);
    return m;
  }
  case HK_COND: { pthread_cond_t *c = malloc(sizeof *c); pthread_cond_init(c, attr); return c; }
  case HK_RWLOCK: { pthread_rwlock_t *r = malloc(sizeof *r); pthread_rwlock_init(r, attr); return r; }
  default: { sem_t *s = malloc(sizeof *s); sem_init(s, 0, semval); return s; }
  }
}
static void *real_obj(void *bobj, int kind) {
  uint32_t *slot = bobj;
  uint32_t v = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
  if (v >= HBASE) return h_get(v - HBASE);
  pthread_mutex_lock(&init_lock);
  v = *slot;
  if (v < HBASE) {
    uint32_t i = h_put(h_create(kind, v, NULL, 0));
    __atomic_store_n(slot, HBASE + i, __ATOMIC_RELEASE);
    v = HBASE + i;
  }
  pthread_mutex_unlock(&init_lock);
  return h_get(v - HBASE);
}
static int obj_init(void *bobj, int kind, const void *attr, unsigned semval) {
  pthread_mutex_lock(&init_lock);
  uint32_t i = h_put(h_create(kind, 0, attr, semval));
  __atomic_store_n((uint32_t *)bobj, HBASE + i, __ATOMIC_RELEASE);
  pthread_mutex_unlock(&init_lock);
  return 0;
}
static void obj_destroy(void *bobj) {
  /* o objeto glibc fica vazado de propósito: outra thread pode ainda tê-lo em mãos */
  __atomic_store_n((uint32_t *)bobj, 0, __ATOMIC_RELEASE);
}
#define RM(x) ((pthread_mutex_t *)real_obj(x, HK_MUTEX))
#define RC(x) ((pthread_cond_t *)real_obj(x, HK_COND))
#define RW(x) ((pthread_rwlock_t *)real_obj(x, HK_RWLOCK))
#define RS(x) ((sem_t *)real_obj(x, HK_SEM))

static int w_mutex_init(void *m, const pthread_mutexattr_t *a) { return obj_init(m, HK_MUTEX, a, 0); }
static int w_mutex_destroy(void *m) { obj_destroy(m); return 0; }
static int w_mutex_lock(void *m) { return pthread_mutex_lock(RM(m)); }
static int w_mutex_unlock(void *m) { return pthread_mutex_unlock(RM(m)); }
static int w_mutex_trylock(void *m) { return pthread_mutex_trylock(RM(m)); }
static int w_cond_init(void *c, const pthread_condattr_t *a) { return obj_init(c, HK_COND, a, 0); }
static int w_cond_destroy(void *c) { obj_destroy(c); return 0; }
static int w_cond_signal(void *c) { return pthread_cond_signal(RC(c)); }
static int w_cond_broadcast(void *c) { return pthread_cond_broadcast(RC(c)); }
static int w_cond_wait(void *c, void *m) { return pthread_cond_wait(RC(c), RM(m)); }
static int w_cond_timedwait(void *c, void *m, const struct timespec *t) {
  return pthread_cond_timedwait(RC(c), RM(m), t);
}
static int w_rwlock_init(void *r, const pthread_rwlockattr_t *a) { return obj_init(r, HK_RWLOCK, a, 0); }
static int w_rwlock_destroy(void *r) { obj_destroy(r); return 0; }
static int w_rwlock_rdlock(void *r) { return pthread_rwlock_rdlock(RW(r)); }
static int w_rwlock_wrlock(void *r) { return pthread_rwlock_wrlock(RW(r)); }
static int w_rwlock_unlock(void *r) { return pthread_rwlock_unlock(RW(r)); }

/* pthread_attr_t bionic: guardamos estado próprio nos 56 bytes */
typedef struct { uint32_t magic; int detached; size_t stack; } battr;
#define BATTR_MAGIC 0x41545452u
static int w_attr_init(void *a) { battr *b = a; memset(b, 0, 56); b->magic = BATTR_MAGIC; return 0; }
static int w_attr_destroy(void *a) { return 0; }
static int w_attr_setdetachstate(void *a, int d) { ((battr *)a)->detached = d; return 0; }
static int w_attr_setstacksize(void *a, size_t s) { ((battr *)a)->stack = s; return 0; }
static int w_pthread_create(pthread_t *t, void *ba, void *(*fn)(void *), void *arg) {
  pthread_attr_t a;
  pthread_attr_init(&a);
  if (ba && ((battr *)ba)->magic == BATTR_MAGIC) {
    battr *b = ba;
    if (b->detached) pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    size_t s = b->stack;
    if (s < 256 * 1024) s = 256 * 1024; /* bionic usa 1 MB; garante folga */
    pthread_attr_setstacksize(&a, s);
  } else {
    pthread_attr_setstacksize(&a, 1024 * 1024);
  }
  int r = pthread_create(t, &a, fn, arg);
  pthread_attr_destroy(&a);
  return r;
}

/* sem_t bionic = 16 bytes, alinhamento 4 */
static int w_sem_init(void *s, int pshared, unsigned v) { return obj_init(s, HK_SEM, NULL, v); }
static int w_sem_destroy(void *s) { obj_destroy(s); return 0; }
static int w_sem_post(void *s) { return sem_post(RS(s)); }
static int w_sem_wait(void *s) { return sem_wait(RS(s)); }

/* ------------------------------------------------------------ sinais */
typedef struct { int sa_flags; void *handler; unsigned long mask; void *restorer; } bsigaction;
static int w_sigaction(int sig, const bsigaction *act, bsigaction *old) {
  if (sig == SIGSEGV || sig == SIGBUS || sig == SIGILL || sig == SIGFPE || sig == SIGABRT) {
    /* mantém o nosso manipulador de falhas (diagnóstico) */
    if (old) memset(old, 0, sizeof *old);
    return 0;
  }
  struct sigaction ga, go;
  memset(&ga, 0, sizeof ga);
  if (act) {
    ga.sa_handler = act->handler;
    ga.sa_flags = act->sa_flags & ~0x04000000; /* sem SA_RESTORER */
    memcpy(&ga.sa_mask, &act->mask, sizeof act->mask);
  }
  int r = sigaction(sig, act ? &ga : NULL, &go);
  if (old) {
    memset(old, 0, sizeof *old);
    old->handler = go.sa_handler;
    old->sa_flags = go.sa_flags;
    memcpy(&old->mask, &go.sa_mask, sizeof old->mask);
  }
  return r;
}

/* ------------------------------------------------------------ sysconf */
static long w_sysconf(int n) {
  switch (n) {
  case 0x06: return sysconf(_SC_CLK_TCK);
  case 0x0b: return sysconf(_SC_OPEN_MAX);
  case 0x27: case 0x28: return sysconf(_SC_PAGESIZE);
  case 0x60: return sysconf(_SC_NPROCESSORS_CONF);
  case 0x61: return sysconf(_SC_NPROCESSORS_ONLN);
  case 0x62: return sysconf(_SC_PHYS_PAGES);
  case 0x63: return sysconf(_SC_AVPHYS_PAGES);
  }
  LOG("sysconf(0x%x) desconhecido\n", n);
  errno = EINVAL;
  return -1;
}

/* ----------------------------------------------------- funções bionic */
static int *w_errno(void) { return __errno_location(); }
static void w_assert2(const char *f, int l, const char *fn, const char *m) {
  fprintf(stderr, "[bionic] assert: %s:%d %s: %s\n", f, l, fn, m);
  abort();
}
static int w_register_atfork(void *a, void *b, void *c, void *d) { return 0; }
static int w_sched_cpucount(size_t sz, const void *set) {
  int n = 0;
  const unsigned long *p = set;
  for (size_t i = 0; i < sz / sizeof(long); i++) n += __builtin_popcountl(p[i]);
  return n;
}
static void w_fd_set_chk(int fd, fd_set *s, size_t sz) { FD_SET(fd, s); }
static int w_fd_isset_chk(int fd, const fd_set *s, size_t sz) { return FD_ISSET(fd, s); }
static void w_set_abort_message(const char *m) { LOG("abort message: %s\n", m); }
static int w_system_property_get(const char *name, char *value) {
  const char *v = "";
  /* RR_MODEL: o jogo escolhe o preset gráfico pelo modelo (boot.cpu/graphicssetup.xml); modelo desconhecido
   * = teste de desempenho de ~70 s a cada abertura */
  if (!strcmp(name, "ro.product.model")) v = getenv("RR_MODEL") ? getenv("RR_MODEL") : "Handheld";
  else if (!strcmp(name, "ro.product.manufacturer")) v = "Anbernic";
  else if (!strcmp(name, "ro.build.version.sdk")) v = "30";
  else if (!strcmp(name, "ro.build.version.release")) v = "11";
  LOG("__system_property_get(%s) -> \"%s\"\n", name, v);
  strcpy(value, v);
  return (int)strlen(v);
}
static int w_strerror_r(int e, char *buf, size_t n) {
  extern int __xpg_strerror_r(int, char *, size_t);
  return __xpg_strerror_r(e, buf, n);
}
static locale_t w_newlocale(int mask, const char *name, locale_t base) {
  locale_t l = newlocale(mask, name, base);
  if (!l) {
    LOG("newlocale(%x, \"%s\") falhou; usando C.UTF-8\n", mask, name ? name : "");
    l = newlocale(mask, "C.UTF-8", base);
    if (!l) l = newlocale(mask, "C", base);
  }
  return l;
}
static int w_tcgetattr(int fd, void *t) { errno = ENOTTY; return -1; }
static int w_tcsetattr(int fd, int a, const void *t) { errno = ENOTTY; return -1; }

/* rede: sem acesso (o port é offline); códigos de erro do bionic */
static int w_getaddrinfo(const char *n, const char *s, const void *h, void **res) {
  LOG("getaddrinfo(%s) -> offline\n", n ? n : "");
  if (res) *res = NULL;
  return 8; /* EAI_NONAME (bionic) */
}
static void w_freeaddrinfo(void *a) {}
static void *w_gethostbyname(const char *n) { return NULL; }
static void *w_getservbyname(const char *n, const char *p) { return NULL; }

/* --------------------------------------------- dl_iterate_phdr / dlopen */
static int w_dl_iterate_phdr(int (*cb)(struct dl_phdr_info *, size_t, void *), void *data) {
  struct dl_phdr_info info;
  memset(&info, 0, sizeof info);
  info.dlpi_addr = (ElfW(Addr))g_so.base;
  info.dlpi_name = "libRushRallyRemastered.so";
  info.dlpi_phdr = g_so.phdr;
  info.dlpi_phnum = g_so.phnum;
  int r = cb(&info, sizeof info, data);
  if (r) return r;
  return dl_iterate_phdr(cb, data);
}

static int fake_handle;
static const char *g_dlerr;
static void *w_dlopen(const char *name, int flags) {
  LOG("dlopen(%s)\n", name ? name : "(null)");
  g_dlerr = NULL;
  return &fake_handle;
}
void *bionic_resolve(const char *name);
static void *w_dlsym(void *h, const char *name) {
  void *p = bionic_resolve(name);
  LOG("dlsym(%s) -> %p\n", name, p);
  if (!p) g_dlerr = "símbolo não encontrado";
  return p;
}
static int w_dlclose(void *h) { return 0; }
static char *w_dlerror(void) { const char *e = g_dlerr; g_dlerr = NULL; return (char *)e; }

static void *w_nv_android_init = NULL;

/* -------------------------------------------------------------- tabela */
uintptr_t __stack_chk_guard_b = 0x5ad1c0de5ad1c0deull;
static void w_stack_chk_fail(void) {
  fprintf(stderr, "[bionic] ERRO: __stack_chk_fail chamado! lr=%p\n", __builtin_return_address(0));
  abort();
}

void *gldbg_getproc(const char *name);
#define E(n, f) {n, (void *)(f)}
static const struct { const char *n; void *a; } tab[] = {
  E("__sF", fake_sF), E("stdin", &b_stdin), E("stdout", &b_stdout), E("stderr", &b_stderr),
  E("fprintf", w_fprintf), E("vfprintf", w_vfprintf), E("fputs", w_fputs), E("fputc", w_fputc),
  E("fputwc", w_fputwc), E("fwrite", w_fwrite), E("fread", w_fread), E("fflush", w_fflush),
  E("fileno", w_fileno), E("setvbuf", w_setvbuf), E("setbuf", w_setbuf), E("getc", w_getc),
  E("ungetc", w_ungetc), E("getwc", w_getwc), E("ungetwc", w_ungetwc), E("fgets", w_fgets),
  E("feof", w_feof), E("ferror", w_ferror), E("fclose", w_fclose),
  E("pthread_mutex_init", w_mutex_init), E("pthread_mutex_destroy", w_mutex_destroy),
  E("pthread_mutex_lock", w_mutex_lock), E("pthread_mutex_unlock", w_mutex_unlock),
  E("pthread_mutex_trylock", w_mutex_trylock), E("pthread_cond_wait", w_cond_wait),
  E("pthread_cond_timedwait", w_cond_timedwait), E("pthread_cond_init", w_cond_init),
  E("pthread_cond_destroy", w_cond_destroy), E("pthread_cond_signal", w_cond_signal),
  E("pthread_cond_broadcast", w_cond_broadcast), E("pthread_rwlock_init", w_rwlock_init),
  E("pthread_rwlock_destroy", w_rwlock_destroy), E("pthread_rwlock_rdlock", w_rwlock_rdlock),
  E("pthread_rwlock_wrlock", w_rwlock_wrlock), E("pthread_rwlock_unlock", w_rwlock_unlock),
  E("pthread_attr_init", w_attr_init),
  E("pthread_attr_destroy", w_attr_destroy), E("pthread_attr_setdetachstate", w_attr_setdetachstate),
  E("pthread_attr_setstacksize", w_attr_setstacksize), E("pthread_create", w_pthread_create),
  E("sem_init", w_sem_init), E("sem_destroy", w_sem_destroy), E("sem_post", w_sem_post),
  E("sem_wait", w_sem_wait),
  E("sigaction", w_sigaction), E("sysconf", w_sysconf), E("__errno", w_errno),
  E("__assert2", w_assert2), E("__register_atfork", w_register_atfork),
  E("__sched_cpucount", w_sched_cpucount), E("__FD_SET_chk", w_fd_set_chk),
  E("__FD_ISSET_chk", w_fd_isset_chk), E("android_set_abort_message", w_set_abort_message),
  E("__system_property_get", w_system_property_get), E("strerror_r", w_strerror_r),
  E("newlocale", w_newlocale), E("tcgetattr", w_tcgetattr), E("tcsetattr", w_tcsetattr),
  E("getaddrinfo", w_getaddrinfo), E("freeaddrinfo", w_freeaddrinfo),
  E("gethostbyname", w_gethostbyname), E("getservbyname", w_getservbyname),
  E("dl_iterate_phdr", w_dl_iterate_phdr), E("dlopen", w_dlopen), E("dlsym", w_dlsym),
  E("dlclose", w_dlclose), E("dlerror", w_dlerror), E("__stack_chk_guard", &__stack_chk_guard_b),
  E("__stack_chk_fail", w_stack_chk_fail), E("SDL_GL_GetProcAddress", gldbg_getproc),
  E("funopen", w_funopen),
};

void bionic_init(void) {
  b_stdin = stdin;
  b_stdout = stdout;
  b_stderr = stderr;
  (void)w_nv_android_init;
}

void *bionic_resolve(const char *name) {
  for (size_t i = 0; i < sizeof tab / sizeof tab[0]; i++)
    if (!strcmp(tab[i].n, name)) return tab[i].a;
  void *p;
  if ((p = ndk_resolve(name))) return p;
  if (egl_resolve && (p = egl_resolve(name))) return p;
  if (sles_resolve && (p = sles_resolve(name))) return p;
  if (!strcmp(name, "nv_android_init")) return NULL;
  /* nada de pegar funções do próprio executável por engano */
  if (!strncmp(name, "Java_", 5) || !strncmp(name, "ANativeActivity_", 16) ||
      !strncmp(name, "android_", 8))
    return NULL;
  return dlsym(RTLD_DEFAULT, name);
}

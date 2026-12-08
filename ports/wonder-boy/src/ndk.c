/*
 * ndk.c -- libandroid/liblog falsos para a .so do Rush Rally Origins.
 *
 * ALooper real (poll em fds + fila de entrada), AInputQueue alimentada pelo
 * SDL GameController, AAssetManager sobre a pasta de assets extraída do APK,
 * AConfiguration/ANativeWindow com o tamanho da tela real.
 */
#define _GNU_SOURCE
#include "ndk.h"
#include "jni.h"

#include <SDL2/SDL.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* opensles não usado (SoLoud usa SDL2) */

volatile int g_quit_requested = 0;
static int g_screen_w = 1024, g_screen_h = 768;

#define LOG(...) fprintf(stderr, "[ndk] " __VA_ARGS__)

/* ------------------------------------------------------------------ SDL */
static pthread_once_t sdl_once = PTHREAD_ONCE_INIT;
static SDL_GameController *g_pad;

static void sdl_init_once(void) {
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) {
    LOG("SDL_Init falhou: %s\n", SDL_GetError());
    return;
  }
  SDL_DisplayMode dm;
  if (SDL_GetCurrentDisplayMode(0, &dm) == 0 && dm.w > 0) {
    g_screen_w = dm.w;
    g_screen_h = dm.h;
  }
  const char *fw = getenv("RR_WIDTH"), *fh = getenv("RR_HEIGHT");
  if (fw && fh) { g_screen_w = atoi(fw); g_screen_h = atoi(fh); }
  SDL_ShowCursor(SDL_DISABLE);
  LOG("SDL pronto, tela %dx%d (thread %ld)\n", g_screen_w, g_screen_h, (long)gettid());
}
void ndk_sdl_init(void) { pthread_once(&sdl_once, sdl_init_once); }
int ndk_screen_w(void) { ndk_sdl_init(); return g_screen_w; }
int ndk_screen_h(void) { ndk_sdl_init(); return g_screen_h; }

/* ------------------------------------------------------------ eventos */
#define AINPUT_EVENT_TYPE_KEY 1
#define AINPUT_EVENT_TYPE_MOTION 2
#define AKEY_EVENT_ACTION_DOWN 0
#define AKEY_EVENT_ACTION_UP 1
#define AMOTION_EVENT_ACTION_MOVE 2
#define AINPUT_SOURCE_KEYBOARD 0x101
#define AINPUT_SOURCE_DPAD 0x201
#define AINPUT_SOURCE_GAMEPAD 0x401
#define AINPUT_SOURCE_JOYSTICK 0x1000010
#define NAXES 48

enum {
  AK_BACK = 4, AK_DPAD_UP = 19, AK_DPAD_DOWN = 20, AK_DPAD_LEFT = 21, AK_DPAD_RIGHT = 22,
  AK_BUTTON_A = 96, AK_BUTTON_B = 97, AK_BUTTON_X = 99, AK_BUTTON_Y = 100, AK_BUTTON_L1 = 102,
  AK_BUTTON_R1 = 103, AK_BUTTON_L2 = 104, AK_BUTTON_R2 = 105, AK_BUTTON_THUMBL = 106,
  AK_BUTTON_THUMBR = 107, AK_BUTTON_START = 108, AK_BUTTON_SELECT = 109,
};
enum { AX_X = 0, AX_Y = 1, AX_Z = 11, AX_RZ = 14, AX_HAT_X = 15, AX_HAT_Y = 16,
       AX_LTRIGGER = 17, AX_RTRIGGER = 18, AX_GAS = 22, AX_BRAKE = 23 };

typedef struct {
  int type, source, action, keycode, flags;
  int64_t time_ns;
  float axes[NAXES];
  int synth_dpad; /* motion com HAT: se não tratado, gera DPAD (como o Android) */
  float old_hat_x, old_hat_y;
} FakeEvent;

#define QN 256
static FakeEvent g_q[QN];
static int g_qh, g_qt; /* head = escrita, tail = leitura */
static pthread_mutex_t g_qlock = PTHREAD_MUTEX_INITIALIZER;

static int64_t now_ns(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}
static void q_push(const FakeEvent *e) {
  pthread_mutex_lock(&g_qlock);
  int n = (g_qh + 1) % QN;
  if (n != g_qt) { g_q[g_qh] = *e; g_q[g_qh].time_ns = now_ns(); g_qh = n; }
  pthread_mutex_unlock(&g_qlock);
}
static int q_count(void) { return (g_qh - g_qt + QN) % QN; }

static void push_key(int action, int kc, int source) {
  FakeEvent e = {0};
  e.type = AINPUT_EVENT_TYPE_KEY;
  e.source = source;
  e.action = action;
  e.keycode = kc;
  q_push(&e);
}

static float g_ax[NAXES];
static int g_swap_ab = 0;
static int g_btn_select = 0, g_btn_start = 0;
static int g_hat_x, g_hat_y;
static int g_l2_down, g_r2_down;

static int map_button(int b) {
  switch (b) {
  case SDL_CONTROLLER_BUTTON_A: return g_swap_ab ? AK_BUTTON_B : AK_BUTTON_A;
  case SDL_CONTROLLER_BUTTON_B: return g_swap_ab ? AK_BUTTON_A : AK_BUTTON_B;
  case SDL_CONTROLLER_BUTTON_X: return AK_BUTTON_X;
  case SDL_CONTROLLER_BUTTON_Y: return AK_BUTTON_Y;
  case SDL_CONTROLLER_BUTTON_BACK: return AK_BUTTON_SELECT;
  case SDL_CONTROLLER_BUTTON_START: return AK_BUTTON_START;
  case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return AK_BUTTON_L1;
  case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return AK_BUTTON_R1;
  case SDL_CONTROLLER_BUTTON_LEFTSTICK: return AK_BUTTON_THUMBL;
  case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return AK_BUTTON_THUMBR;
  default: return -1;
  }
}

static void push_motion(void) {
  FakeEvent e = {0};
  e.type = AINPUT_EVENT_TYPE_MOTION;
  e.source = AINPUT_SOURCE_JOYSTICK;
  e.action = AMOTION_EVENT_ACTION_MOVE;
  memcpy(e.axes, g_ax, sizeof(g_ax));
  q_push(&e);
}

static void push_hat(int hx, int hy) {
  FakeEvent e = {0};
  e.type = AINPUT_EVENT_TYPE_MOTION;
  e.source = AINPUT_SOURCE_JOYSTICK;
  e.action = AMOTION_EVENT_ACTION_MOVE;
  e.old_hat_x = g_ax[AX_HAT_X];
  e.old_hat_y = g_ax[AX_HAT_Y];
  g_ax[AX_HAT_X] = (float)hx;
  g_ax[AX_HAT_Y] = (float)hy;
  memcpy(e.axes, g_ax, sizeof(g_ax));
  e.synth_dpad = 1;
  q_push(&e);
}

static void open_pad(void) {
  if (g_pad) return;
  for (int i = 0; i < SDL_NumJoysticks(); i++) {
    if (SDL_IsGameController(i) && (g_pad = SDL_GameControllerOpen(i))) {
      LOG("controle: %s\n", SDL_GameControllerName(g_pad));
      return;
    }
  }
}

static float norm_axis(int v, int dz) {
  if (v > -dz && v < dz) return 0.f;
  float f = v / 32767.f;
  return f > 1.f ? 1.f : (f < -1.f ? -1.f : f);
}

/* depuração: RR_AUTOKEYS="segundos:keycode[:duração],..." aperta e solta teclas Android sozinho */
static struct { double t, dur; int kc, st; } g_auto[48];
static int g_nauto;
static int64_t g_t0;
static void auto_keys(void) {
  if (!g_t0) {
    g_t0 = now_ns();
    const char *s = getenv("RR_AUTOKEYS");
    while (s && *s && g_nauto < 48) {
      double t, dur = 0.15; int kc, n;
      if (sscanf(s, "%lf:%d%n", &t, &kc, &n) != 2) break;
      s += n;
      if (*s == ':') { int m; if (sscanf(s + 1, "%lf%n", &dur, &m) == 1) s += 1 + m; }
      g_auto[g_nauto].t = t; g_auto[g_nauto].dur = dur; g_auto[g_nauto].kc = kc; g_auto[g_nauto].st = 0; g_nauto++;
      if (*s == ',') s++;
    }
  }
  double el = (now_ns() - g_t0) / 1e9;
  for (int i = 0; i < g_nauto; i++) {
    if (g_auto[i].st == 0 && el >= g_auto[i].t) {
      push_key(AKEY_EVENT_ACTION_DOWN, g_auto[i].kc, AINPUT_SOURCE_GAMEPAD | AINPUT_SOURCE_KEYBOARD);
      g_auto[i].st = 1;
      LOG("autokey %d desce (%.1f s)\n", g_auto[i].kc, el);
    } else if (g_auto[i].st == 1 && el >= g_auto[i].t + g_auto[i].dur) {
      push_key(AKEY_EVENT_ACTION_UP, g_auto[i].kc, AINPUT_SOURCE_GAMEPAD | AINPUT_SOURCE_KEYBOARD);
      g_auto[i].st = 2;
    }
  }
}

static void pump_sdl(void) {
  static int inited;
  auto_keys();
  if (!inited) {
    inited = 1;
    ndk_sdl_init();
    const char *s = getenv("RR_SWAPAB");
    g_swap_ab = s && *s == '1';
  }
  open_pad();
  SDL_Event ev;
  int motion = 0;
  while (SDL_PollEvent(&ev)) {
    switch (ev.type) {
    case SDL_QUIT: g_quit_requested = 1; break;
    case SDL_CONTROLLERDEVICEADDED: open_pad(); break;
    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_CONTROLLERBUTTONUP: {
      int down = ev.type == SDL_CONTROLLERBUTTONDOWN;
      int b = ev.cbutton.button;
      if (b == SDL_CONTROLLER_BUTTON_BACK) g_btn_select = down;
      if (b == SDL_CONTROLLER_BUTTON_START) g_btn_start = down;
      if (g_btn_select && g_btn_start) { LOG("SELECT+START: saindo\n"); g_quit_requested = 1; }
      if (b >= SDL_CONTROLLER_BUTTON_DPAD_UP && b <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
        int hx = g_hat_x, hy = g_hat_y;
        if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT) hx = down ? -1 : (hx == -1 ? 0 : hx);
        if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) hx = down ? 1 : (hx == 1 ? 0 : hx);
        if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) hy = down ? -1 : (hy == -1 ? 0 : hy);
        if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) hy = down ? 1 : (hy == 1 ? 0 : hy);
        g_hat_x = hx; g_hat_y = hy;
        push_hat(hx, hy);
        break;
      }
      int kc = map_button(b);
      if (kc >= 0) push_key(down ? AKEY_EVENT_ACTION_DOWN : AKEY_EVENT_ACTION_UP, kc,
                            AINPUT_SOURCE_GAMEPAD | AINPUT_SOURCE_KEYBOARD);
      break;
    }
    case SDL_CONTROLLERAXISMOTION: {
      int a = ev.caxis.axis, v = ev.caxis.value;
      switch (a) {
      case SDL_CONTROLLER_AXIS_LEFTX: g_ax[AX_X] = norm_axis(v, 6000); break;
      case SDL_CONTROLLER_AXIS_LEFTY: g_ax[AX_Y] = norm_axis(v, 6000); break;
      case SDL_CONTROLLER_AXIS_RIGHTX: g_ax[AX_Z] = norm_axis(v, 6000); break;
      case SDL_CONTROLLER_AXIS_RIGHTY: g_ax[AX_RZ] = norm_axis(v, 6000); break;
      case SDL_CONTROLLER_AXIS_TRIGGERLEFT: {
        float f = v <= 0 ? 0.f : v / 32767.f;
        g_ax[AX_LTRIGGER] = g_ax[AX_BRAKE] = f;
        int d = f > 0.5f;
        if (d != g_l2_down) { g_l2_down = d; push_key(d ? 0 : 1, AK_BUTTON_L2, AINPUT_SOURCE_GAMEPAD | AINPUT_SOURCE_KEYBOARD); }
        break;
      }
      case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: {
        float f = v <= 0 ? 0.f : v / 32767.f;
        g_ax[AX_RTRIGGER] = g_ax[AX_GAS] = f;
        int d = f > 0.5f;
        if (d != g_r2_down) { g_r2_down = d; push_key(d ? 0 : 1, AK_BUTTON_R2, AINPUT_SOURCE_GAMEPAD | AINPUT_SOURCE_KEYBOARD); }
        break;
      }
      }
      motion = 1;
      break;
    }
    }
  }
  if (motion) push_motion();
}

/* ------------------------------------------------------------ ALooper */
#define ALOOPER_POLL_WAKE -1
#define ALOOPER_POLL_CALLBACK -2
#define ALOOPER_POLL_TIMEOUT -3
#define ALOOPER_POLL_ERROR -4
#define ALOOPER_EVENT_INPUT 1

typedef int (*ALooper_callbackFunc)(int fd, int events, void *data);
typedef struct {
  int fd, ident, events;
  ALooper_callbackFunc cb;
  void *data;
} LooperFd;
typedef struct {
  LooperFd fds[16];
  int nfds;
  int input_attached, input_ident;
  void *input_data;
} ALooper;

static __thread ALooper *t_looper;

static ALooper *ALooper_prepare(int opts) {
  if (!t_looper) t_looper = calloc(1, sizeof(ALooper));
  return t_looper;
}
static ALooper *ALooper_forThread(void) { return t_looper; }

static int ALooper_addFd(ALooper *l, int fd, int ident, int events, ALooper_callbackFunc cb, void *data) {
  if (!l) return -1;
  for (int i = 0; i < l->nfds; i++)
    if (l->fds[i].fd == fd) { l->fds[i] = (LooperFd){fd, cb ? ALOOPER_POLL_CALLBACK : ident, events, cb, data}; return 1; }
  if (l->nfds >= 16) return -1;
  l->fds[l->nfds++] = (LooperFd){fd, cb ? ALOOPER_POLL_CALLBACK : ident, events, cb, data};
  return 1;
}

static int ALooper_pollOnce(int timeoutMillis, int *outFd, int *outEvents, void **outData) {
  ALooper *l = t_looper;
  int64_t deadline = timeoutMillis < 0 ? -1 : now_ns() + (int64_t)timeoutMillis * 1000000LL;
  for (;;) {
    if (l && l->input_attached) pump_sdl();
    jni_pump();
    if (l && l->input_attached && q_count() > 0) {
      if (outFd) *outFd = -1;
      if (outEvents) *outEvents = ALOOPER_EVENT_INPUT;
      if (outData) *outData = l->input_data;
      return l->input_ident;
    }
    int slice = 4;
    if (deadline >= 0) {
      int64_t left = (deadline - now_ns()) / 1000000LL;
      if (left < slice) slice = left < 0 ? 0 : (int)left;
    }
    struct pollfd pf[16];
    int n = l ? l->nfds : 0;
    for (int i = 0; i < n; i++) { pf[i].fd = l->fds[i].fd; pf[i].events = POLLIN; pf[i].revents = 0; }
    if (n < 0 || n > 16) n = 0;
    int r = n ? poll(pf, (nfds_t)n, slice) : (slice ? (usleep(slice * 1000), 0) : 0);
    if (r > 0) {
      for (int i = 0; i < n; i++) {
        if (!pf[i].revents) continue;
        LooperFd *f = &l->fds[i];
        if (f->cb) {
          f->cb(f->fd, ALOOPER_EVENT_INPUT, f->data);
          return ALOOPER_POLL_CALLBACK;
        }
        if (outFd) *outFd = f->fd;
        if (outEvents) *outEvents = ALOOPER_EVENT_INPUT;
        if (outData) *outData = f->data;
        return f->ident;
      }
    }
    if (deadline >= 0 && now_ns() >= deadline) return ALOOPER_POLL_TIMEOUT;
  }
}

/* --------------------------------------------------------- AInputQueue */
static int g_queue_obj;
void *ndk_input_queue(void) { return &g_queue_obj; }

static void AInputQueue_attachLooper(void *q, ALooper *l, int ident, ALooper_callbackFunc cb, void *data) {
  if (!l) return;
  l->input_attached = 1;
  l->input_ident = ident;
  l->input_data = data;
  LOG("fila de entrada ligada ao looper (ident %d)\n", ident);
}
static void AInputQueue_detachLooper(void *q) {
  if (t_looper) t_looper->input_attached = 0;
}
static int AInputQueue_getEvent(void *q, FakeEvent **out) {
  pthread_mutex_lock(&g_qlock);
  if (g_qt == g_qh) { pthread_mutex_unlock(&g_qlock); *out = NULL; return -1; }
  *out = &g_q[g_qt];
  g_qt = (g_qt + 1) % QN;
  pthread_mutex_unlock(&g_qlock);
  return 0;
}
static int AInputQueue_preDispatchEvent(void *q, FakeEvent *e) { return 0; }
static void AInputQueue_finishEvent(void *q, FakeEvent *e, int handled) {
  static int nlog;
  if (e && e->type == AINPUT_EVENT_TYPE_KEY && nlog < 200) {
    nlog++;
    LOG("tecla %d %s -> tratada=%d\n", e->keycode, e->action ? "solta" : "desce", handled);
  }
  if (!e || handled || !e->synth_dpad) return;
  /* como o Android: HAT não tratado vira tecla DPAD */
  int hx = (int)e->axes[AX_HAT_X], hy = (int)e->axes[AX_HAT_Y];
  int ox = (int)e->old_hat_x, oy = (int)e->old_hat_y;
  if (ox != hx) {
    if (ox) push_key(AKEY_EVENT_ACTION_UP, ox < 0 ? AK_DPAD_LEFT : AK_DPAD_RIGHT, AINPUT_SOURCE_DPAD);
    if (hx) push_key(AKEY_EVENT_ACTION_DOWN, hx < 0 ? AK_DPAD_LEFT : AK_DPAD_RIGHT, AINPUT_SOURCE_DPAD);
  }
  if (oy != hy) {
    if (oy) push_key(AKEY_EVENT_ACTION_UP, oy < 0 ? AK_DPAD_UP : AK_DPAD_DOWN, AINPUT_SOURCE_DPAD);
    if (hy) push_key(AKEY_EVENT_ACTION_DOWN, hy < 0 ? AK_DPAD_UP : AK_DPAD_DOWN, AINPUT_SOURCE_DPAD);
  }
}

static int AInputEvent_getType(FakeEvent *e) { return e ? e->type : 0; }
static int AInputEvent_getSource(FakeEvent *e) { return e ? e->source : 0; }
static int AInputEvent_getDeviceId(FakeEvent *e) { return 1; }
static int AKeyEvent_getAction(FakeEvent *e) { return e ? e->action : 0; }
static int AKeyEvent_getKeyCode(FakeEvent *e) { return e ? e->keycode : 0; }
static int AKeyEvent_getFlags(FakeEvent *e) { return 0; }
static int AMotionEvent_getAction(FakeEvent *e) { return e ? e->action : 0; }
static size_t AMotionEvent_getPointerCount(FakeEvent *e) { return 1; }
static int AMotionEvent_getPointerId(FakeEvent *e, size_t i) { return 0; }
static float AMotionEvent_getX(FakeEvent *e, size_t i) { return 0.f; }
static float AMotionEvent_getY(FakeEvent *e, size_t i) { return 0.f; }
static float AMotionEvent_getRawX(FakeEvent *e, size_t i) { return 0.f; }
static float AMotionEvent_getRawY(FakeEvent *e, size_t i) { return 0.f; }
static float AMotionEvent_getPressure(FakeEvent *e, size_t i) { return 1.f; }
static int AMotionEvent_getButtonState(FakeEvent *e) { return 0; }
static float AMotionEvent_getAxisValue(FakeEvent *e, int axis, size_t i) {
  return (e && axis >= 0 && axis < NAXES) ? e->axes[axis] : 0.f;
}

/* --------------------------------------------------------- ANativeWindow */
static int g_window_obj;
void *ndk_window(void) { return &g_window_obj; }
static int ANativeWindow_getWidth(void *w) { return ndk_screen_w(); }
static int ANativeWindow_getHeight(void *w) { return ndk_screen_h(); }
static int ANativeWindow_setBuffersGeometry(void *w, int width, int height, int fmt) {
  LOG("ANativeWindow_setBuffersGeometry(%d, %d, fmt %d)\n", width, height, fmt);
  return 0;
}
static void ANativeActivity_finish(void *a) { LOG("ANativeActivity_finish\n"); g_quit_requested = 1; }
static void ANativeActivity_setWindowFlags(void *a, uint32_t add, uint32_t rem) {}

/* ------------------------------------------------------- AAssetManager */
typedef struct { int fd; off_t size, pos; } AAsset;
typedef struct { char **names; int n, i; } AAssetDir;
static int g_am_obj;
void *ndk_asset_manager(void) { return &g_am_obj; }

static const char *asset_root(void) {
  static const char *r;
  if (!r) { r = getenv("WB_ASSETS"); if (!r) r = getenv("RR_ASSETS"); if (!r) r = "assets"; }
  return r;
}
static void *AAssetManager_fromJava(void *env, void *mgr) { return ndk_asset_manager(); }
static AAsset *AAssetManager_open(void *mgr, const char *name, int mode) {
  char p[1024];
  snprintf(p, sizeof p, "%s/%s", asset_root(), name);
  int fd = open(p, O_RDONLY | O_CLOEXEC);
  if (fd < 0) { LOG("asset ausente: %s\n", name); return NULL; }
  AAsset *a = calloc(1, sizeof *a);
  a->fd = fd;
  a->size = lseek(fd, 0, SEEK_END);
  lseek(fd, 0, SEEK_SET);
  return a;
}
static int AAsset_read(AAsset *a, void *buf, size_t n) {
  if (!a) return -1;
  ssize_t r = pread(a->fd, buf, n, a->pos);
  if (r > 0) a->pos += r;
  return (int)r;
}
static off_t AAsset_seek(AAsset *a, off_t off, int whence) {
  off_t np = whence == SEEK_SET ? off : whence == SEEK_CUR ? a->pos + off : a->size + off;
  if (np < 0 || np > a->size) return (off_t)-1;
  return a->pos = np;
}
static off_t AAsset_getLength(AAsset *a) { return a ? a->size : 0; }
static off_t AAsset_getRemainingLength(AAsset *a) { return a ? a->size - a->pos : 0; }
static void AAsset_close(AAsset *a) { if (a) { close(a->fd); free(a); } }

static AAssetDir *AAssetManager_openDir(void *mgr, const char *dir) {
  char p[1024];
  snprintf(p, sizeof p, "%s/%s", asset_root(), dir);
  AAssetDir *d = calloc(1, sizeof *d);
  DIR *dd = opendir(p);
  if (!dd) return d;
  struct dirent *de;
  int cap = 0;
  while ((de = readdir(dd))) {
    if (de->d_name[0] == '.') continue;
    char fp[1300];
    struct stat st;
    snprintf(fp, sizeof fp, "%s/%s", p, de->d_name);
    if (stat(fp, &st) != 0 || !S_ISREG(st.st_mode)) continue; /* Android só lista arquivos */
    if (d->n == cap) { cap = cap ? cap * 2 : 32; d->names = realloc(d->names, cap * sizeof(char *)); }
    d->names[d->n++] = strdup(de->d_name);
  }
  closedir(dd);
  return d;
}
static const char *AAssetDir_getNextFileName(AAssetDir *d) {
  return (d && d->i < d->n) ? d->names[d->i++] : NULL;
}
static void AAssetDir_close(AAssetDir *d) {
  if (!d) return;
  for (int i = 0; i < d->n; i++) free(d->names[i]);
  free(d->names);
  free(d);
}

/* ------------------------------------------------------- AConfiguration */
static int g_cfg_obj;
static void *AConfiguration_new(void) { return &g_cfg_obj; }
static void AConfiguration_delete(void *c) {}
static void AConfiguration_fromAssetManager(void *c, void *am) {}
static void AConfiguration_getLanguage(void *c, char *o) { o[0] = 'e'; o[1] = 'n'; }
static void AConfiguration_getCountry(void *c, char *o) { o[0] = 'U'; o[1] = 'S'; }
static int AConfiguration_getDensity(void *c) { return 240; }
static int AConfiguration_getKeyboard(void *c) { return 1; }      /* NOKEYS */
static int AConfiguration_getKeysHidden(void *c) { return 1; }    /* NO */
static int AConfiguration_getNavHidden(void *c) { return 1; }
static int AConfiguration_getNavigation(void *c) { return 2; }    /* DPAD */
static int AConfiguration_getOrientation(void *c) { return 2; }   /* LAND */
static int AConfiguration_getScreenLong(void *c) { return 1; }
static int AConfiguration_getScreenSize(void *c) { return 2; }    /* NORMAL */
static int AConfiguration_getSdkVersion(void *c) { return 30; }
static int AConfiguration_getTouchscreen(void *c) { return 1; }   /* NOTOUCH */
static int AConfiguration_getUiModeNight(void *c) { return 1; }
static int AConfiguration_getUiModeType(void *c) {
  const char *s = getenv("RR_UIMODE");
  return s ? atoi(s) : 1; /* NORMAL; 4 = TELEVISION */
}
static int AConfiguration_getMcc(void *c) { return 0; }
static int AConfiguration_getMnc(void *c) { return 0; }

/* ------------------------------------------------------------ sensores */
static int g_sm_obj, g_seq_obj;
static void *ASensorManager_getInstance(void) { return &g_sm_obj; }
static void *ASensorManager_getDefaultSensor(void *m, int t) { return NULL; }
static int ASensorManager_getSensorList(void *m, void **list) { if (list) *list = NULL; return 0; }
static void *ASensorManager_createEventQueue(void *m, void *l, int id, void *cb, void *d) { return &g_seq_obj; }
static int ASensorManager_destroyEventQueue(void *m, void *q) { return 0; }
static int ASensorEventQueue_enableSensor(void *q, void *s) { return -1; }
static int ASensorEventQueue_disableSensor(void *q, void *s) { return 0; }
static int ASensorEventQueue_setEventRate(void *q, void *s, int us) { return 0; }
static ssize_t ASensorEventQueue_getEvents(void *q, void *ev, size_t n) { return 0; }
static const char *ASensor_getName(void *s) { return ""; }
static int ASensor_getType(void *s) { return 0; }
static int ASensor_getMinDelay(void *s) { return 0; }

/* -------------------------------------------------------------- liblog */
static int __android_log_vprint(int prio, const char *tag, const char *fmt, va_list ap) {
  static const char lv[] = "??VDIWEF";
  fprintf(stderr, "[%c/%s] ", lv[prio & 7], tag ? tag : "");
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
  return 0;
}
static int __android_log_print(int prio, const char *tag, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = __android_log_vprint(prio, tag, fmt, ap);
  va_end(ap);
  return r;
}

#define E(n) {#n, (void *)n}
static const struct { const char *n; void *a; } tab[] = {
  E(ALooper_prepare), E(ALooper_forThread), E(ALooper_addFd), E(ALooper_pollOnce),
  E(AInputQueue_attachLooper), E(AInputQueue_detachLooper), E(AInputQueue_getEvent),
  E(AInputQueue_preDispatchEvent), E(AInputQueue_finishEvent),
  E(AInputEvent_getType), E(AInputEvent_getSource), E(AInputEvent_getDeviceId),
  E(AKeyEvent_getAction), E(AKeyEvent_getKeyCode), E(AKeyEvent_getFlags),
  E(AMotionEvent_getAction), E(AMotionEvent_getPointerCount), E(AMotionEvent_getPointerId),
  E(AMotionEvent_getX), E(AMotionEvent_getY), E(AMotionEvent_getRawX), E(AMotionEvent_getRawY),
  E(AMotionEvent_getPressure), E(AMotionEvent_getButtonState), E(AMotionEvent_getAxisValue),
  E(ANativeWindow_getWidth), E(ANativeWindow_getHeight), E(ANativeWindow_setBuffersGeometry),
  E(ANativeActivity_finish), E(ANativeActivity_setWindowFlags),
  E(AAssetManager_fromJava), E(AAssetManager_open), E(AAsset_read), E(AAsset_seek), E(AAsset_getLength),
  E(AAsset_getRemainingLength), E(AAsset_close), E(AAssetManager_openDir),
  E(AAssetDir_getNextFileName), E(AAssetDir_close),
  E(AConfiguration_new), E(AConfiguration_delete), E(AConfiguration_fromAssetManager),
  E(AConfiguration_getLanguage), E(AConfiguration_getCountry), E(AConfiguration_getDensity),
  E(AConfiguration_getKeyboard), E(AConfiguration_getKeysHidden), E(AConfiguration_getNavHidden),
  E(AConfiguration_getNavigation), E(AConfiguration_getOrientation), E(AConfiguration_getScreenLong),
  E(AConfiguration_getScreenSize), E(AConfiguration_getSdkVersion), E(AConfiguration_getTouchscreen),
  E(AConfiguration_getUiModeNight), E(AConfiguration_getUiModeType), E(AConfiguration_getMcc),
  E(AConfiguration_getMnc),
  E(ASensorManager_getInstance), E(ASensorManager_getDefaultSensor), E(ASensorManager_getSensorList),
  E(ASensorManager_createEventQueue), E(ASensorManager_destroyEventQueue),
  E(ASensorEventQueue_enableSensor), E(ASensorEventQueue_disableSensor),
  E(ASensorEventQueue_setEventRate), E(ASensorEventQueue_getEvents),
  E(ASensor_getName), E(ASensor_getType), E(ASensor_getMinDelay),
  E(__android_log_print), E(__android_log_vprint),
};

void *ndk_resolve(const char *name) {
  for (size_t i = 0; i < sizeof tab / sizeof tab[0]; i++)
    if (!strcmp(tab[i].n, name)) return tab[i].a;
  return NULL;
}

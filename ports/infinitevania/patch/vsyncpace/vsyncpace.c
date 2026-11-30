// vsyncpace.c — LD_PRELOAD para o ua_host (armhf) no caminho SDL KMSDRM: cada quadro fica N refreshes
// na tela (padrão 2: 30 fps exatos num painel de 60 Hz).
//
// Por quê: no dArkOS (SDL KMSDRM, Mali G52) o SDL ignora intervalo de swap > 1 e a Unity Android, sem
// Choreographer/Swappy, cadencia targetFrameRate por relógio, com compensação: no Infinitevania a 30 fps
// os swaps saíam a cada 20–36 ms (perfil 30/11), e a tela os mostrava por 1, 2 ou 3 refreshes
// misturados (stutter) mesmo com CPU e GPU sobrando.
//
// Como: antes de cada SDL_GL_SwapWindow (o ua_host o importa do libSDL2), lê o contador de vblank do
// DRM (DRM_IOCTL_WAIT_VBLANK, relativo 0) e, se ainda não passaram N vblanks desde o vblank em que o
// quadro anterior foi entregue, espera (absoluto) até lá. O page flip do SDL sai no vblank seguinte,
// então os flips ficam N refreshes apart. Um quadro atrasado sai na hora (não espera mais um).
//
//   VSYNCPACE=0         desligado (o swap do SDL direto)
//   VSYNCPACE_N=<n>     refreshes por quadro (padrão 2)
//   VSYNCPACE_CRTC=<i>  CRTC do vblank (padrão: o primeiro que responde, 0..3)
//   VSYNCPACE_DEV=<p>   dispositivo DRM (padrão /dev/dri/card0)
//   VSYNCPACE_LOG=1     a cada 10 s: quadros, esperas, atrasos
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

struct drm_wait_vblank_request { unsigned int type; unsigned int sequence; unsigned long signal; };
struct drm_wait_vblank_reply { unsigned int type; unsigned int sequence; long tval_sec; long tval_usec; };
union drm_wait_vblank { struct drm_wait_vblank_request request; struct drm_wait_vblank_reply reply; };
#define DRM_IOCTL_WAIT_VBLANK _IOWR('d', 0x3a, union drm_wait_vblank)
#define VB_ABSOLUTE 0x0
#define VB_RELATIVE 0x1
#define VB_HIGH_CRTC_SHIFT 1
#define VB_HIGH_CRTC_MASK 0x0000003e

static void (*real_swap)(void *);
static int g_fd = -2, g_n = 2, g_crtc_bits, g_log, g_off;
static unsigned int g_last;          // vblank em que o último quadro foi entregue
static int g_have_last;
static unsigned long g_frames, g_waits, g_late;
static double g_next_log;

static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static unsigned int crtc_bits(int crtc) { return crtc <= 0 ? 0 : ((unsigned)crtc << VB_HIGH_CRTC_SHIFT) & VB_HIGH_CRTC_MASK; }

static int vblank(unsigned int type, unsigned int seq, unsigned int *out) {
    union drm_wait_vblank v;
    memset(&v, 0, sizeof v);
    v.request.type = type | g_crtc_bits;
    v.request.sequence = seq;
    int r;
    do r = ioctl(g_fd, DRM_IOCTL_WAIT_VBLANK, &v); while (r < 0 && errno == EINTR);
    if (r < 0) return -1;
    *out = v.reply.sequence;
    return 0;
}

static void init(void) {
    const char *e = getenv("VSYNCPACE");
    g_off = e && !strcmp(e, "0");
    if ((e = getenv("VSYNCPACE_N")) && atoi(e) >= 1) g_n = atoi(e);
    g_log = (e = getenv("VSYNCPACE_LOG")) && *e && strcmp(e, "0");
    if (g_off || g_n < 2) { g_fd = -1; fprintf(stderr, "[vsyncpace] off\n"); return; }
    const char *dev = getenv("VSYNCPACE_DEV");
    g_fd = open(dev && *dev ? dev : "/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (g_fd < 0) { fprintf(stderr, "[vsyncpace] %s: %s: off\n", dev ? dev : "/dev/dri/card0", strerror(errno)); return; }
    int first = 0, last = 3;
    if ((e = getenv("VSYNCPACE_CRTC")) && *e) first = last = atoi(e);
    for (int c = first; c <= last; c++) {
        g_crtc_bits = crtc_bits(c);
        unsigned int a, b;
        // um CRTC ativo: o contador avança depois de esperar 1 vblank
        if (vblank(VB_RELATIVE, 0, &a) == 0 && vblank(VB_RELATIVE, 1, &b) == 0 && b != a) {
            fprintf(stderr, "[vsyncpace] %d refreshes a frame, crtc %d (vblank %u)\n", g_n, c, b);
            return;
        }
    }
    fprintf(stderr, "[vsyncpace] no CRTC answers vblank waits: off\n");
    close(g_fd);
    g_fd = -1;
}

void SDL_GL_SwapWindow(void *window) {
    if (!real_swap) real_swap = (void (*)(void *))dlsym(RTLD_NEXT, "SDL_GL_SwapWindow");
    if (g_fd == -2) init();
    if (g_fd >= 0) {
        unsigned int cur;
        if (vblank(VB_RELATIVE, 0, &cur) == 0) {
            if (g_have_last && (int)(cur - g_last) < g_n) {
                unsigned int target = g_last + g_n;
                if (vblank(VB_ABSOLUTE, target, &cur) == 0) g_waits++;
            } else if (g_have_last && (int)(cur - g_last) > g_n) {
                g_late++;
            }
            g_last = cur;
            g_have_last = 1;
        }
        g_frames++;
        if (g_log) {
            double t = now_s();
            if (t >= g_next_log) {
                if (g_next_log > 0)
                    fprintf(stderr, "[vsyncpace] %lu frames, %lu waited, %lu late\n", g_frames, g_waits, g_late);
                g_next_log = t + 10;
            }
        }
    }
    real_swap(window);
}

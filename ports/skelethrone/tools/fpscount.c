// LD_PRELOAD de diagnóstico para o gmloader-next:
// - conta SDL_GL_SwapWindow e imprime "[fps] N" em stderr a cada 2 s;
// - se /tmp/shot.req existir, lê o quadro (glReadPixels) antes da troca e grava /tmp/shot.ppm.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static void shot(void *w) {
    static void (*getsize)(void *, int *, int *);
    static void (*readpx)(int, int, int, int, unsigned, unsigned, void *);
    if (!getsize) getsize = dlsym(RTLD_DEFAULT, "SDL_GL_GetDrawableSize");
    if (!readpx) {
        void *(*gpa)(const char *) = dlsym(RTLD_DEFAULT, "SDL_GL_GetProcAddress");
        if (gpa) readpx = gpa("glReadPixels");
    }
    if (!getsize || !readpx) { fprintf(stderr, "[shot] sem simbolos\n"); return; }
    int W = 0, H = 0;
    getsize(w, &W, &H);
    unsigned char *p = malloc((size_t)W * H * 4);
    if (!p) return;
    readpx(0, 0, W, H, 0x1908 /*GL_RGBA*/, 0x1401 /*GL_UNSIGNED_BYTE*/, p);
    FILE *f = fopen("/tmp/shot.ppm", "wb");
    if (f) {
        fprintf(f, "P6\n%d %d\n255\n", W, H);
        for (int y = H - 1; y >= 0; y--)
            for (int x = 0; x < W; x++) fwrite(p + ((size_t)y * W + x) * 4, 1, 3, f);
        fclose(f);
    }
    free(p);
    fprintf(stderr, "[shot] %dx%d\n", W, H);
}

void SDL_GL_SwapWindow(void *w) {
    static void (*real)(void *) = 0;
    static double t0 = 0;
    static int n = 0;
    if (!real) real = (void (*)(void *))dlsym(RTLD_NEXT, "SDL_GL_SwapWindow");
    if (access("/tmp/shot.req", F_OK) == 0) { unlink("/tmp/shot.req"); shot(w); }
    real(w);
    n++;
    double t = now();
    if (t0 == 0) t0 = t;
    if (t - t0 >= 2.0) { fprintf(stderr, "[fps] %.1f\n", n / (t - t0)); n = 0; t0 = t; }
}

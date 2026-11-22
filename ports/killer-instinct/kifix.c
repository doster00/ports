/* kifix: LD_PRELOAD para o ki_play (Killer Instinct recompilado, ki-recomp) em telas 16:9 (ex.: RG52 Mini).
 *
 * O jogo pede ao SDL um tamanho logico 4:3 (SDL_RenderSetLogicalSize 320x240); o SDL centraliza essa area
 * na tela 1280x720 (viewport em x=53 em unidades logicas, 160 pixels). Mas a cada quadro o jogo chama
 * SDL_RenderSetViewport(0, 0, 320, 240), que apaga essa centralizacao: a imagem fica colada a esquerda.
 * Aqui, quando o jogo pede exatamente a area logica a partir de 0,0, ela e trocada pela area centralizada
 * que o SDL tinha calculado. A janela tambem e criada em tela cheia (no KMSDRM uma janela menor que a tela
 * fica no canto).
 * KIFIX=0 desliga. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#define SDL_WINDOW_FULLSCREEN_DESKTOP 0x00001001u
__asm__(".symver dlsym,dlsym@GLIBC_2.17");

typedef struct { int x, y, w, h; } Rect;
static Rect centered;          /* area logica centralizada pelo SDL */

static int on(void)
{
    static int v = -1;
    if (v < 0) { const char *e = getenv("KIFIX"); v = !(e && *e == '0'); }
    return v;
}

void *SDL_CreateWindow(const char *title, int x, int y, int w, int h, uint32_t flags)
{
    static void *(*real)(const char *, int, int, int, int, uint32_t);
    if (!real) real = dlsym(RTLD_NEXT, "SDL_CreateWindow");
    if (on()) {
        fprintf(stderr, "[kifix] janela %dx%d -> tela cheia\n", w, h);
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }
    return real(title, x, y, w, h, flags);
}

void SDL_SetWindowSize(void *win, int w, int h)
{
    static void (*real)(void *, int, int);
    if (!real) real = dlsym(RTLD_NEXT, "SDL_SetWindowSize");
    if (on()) return;                      /* em tela cheia o tamanho e o da tela */
    real(win, w, h);
}

int SDL_RenderSetLogicalSize(void *r, int w, int h)
{
    static int (*real)(void *, int, int);
    static void (*getvp)(void *, Rect *);
    if (!real) real = dlsym(RTLD_NEXT, "SDL_RenderSetLogicalSize");
    if (!getvp) getvp = dlsym(RTLD_DEFAULT, "SDL_RenderGetViewport");
    int ret = real(r, w, h);
    centered.w = 0;
    if (on() && getvp && w > 0 && h > 0) {
        getvp(r, &centered);
        fprintf(stderr, "[kifix] area logica %dx%d centralizada em %d,%d\n", w, h, centered.x, centered.y);
    }
    return ret;
}

int SDL_RenderSetViewport(void *r, const Rect *rc)
{
    static int (*real)(void *, const Rect *);
    if (!real) real = dlsym(RTLD_NEXT, "SDL_RenderSetViewport");
    /* com a area logica ativa, tanto "a area a partir de 0,0" quanto "a tela toda" (NULL) viram a area
       centralizada: o jogo desenha o quadro em 0,0 logo depois de qualquer uma das duas */
    if (on() && centered.w && (centered.x || centered.y) &&
        (!rc || (rc->x == 0 && rc->y == 0 && centered.w == rc->w && centered.h == rc->h)))
        return real(r, &centered);
    return real(r, rc);
}

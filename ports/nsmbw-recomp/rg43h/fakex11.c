// libX11.so.6 falsa: só o que o Dawn chama para validar uma SurfaceSourceXlibWindow.
// No console não há X; a "janela" é simbólica e a vkbridge cria a superfície no display.
#include <string.h>

typedef int (*XErrorHandler)(void*, void*);

__attribute__((visibility("default"))) XErrorHandler XSetErrorHandler(XErrorHandler h) {
    (void)h;
    return 0;
}

// XWindowAttributes tem ~136 bytes em LP64; zera um bloco folgado e diz "janela válida".
__attribute__((visibility("default"))) int XGetWindowAttributes(void* d, unsigned long w, void* attr) {
    (void)d; (void)w;
    if (attr) memset(attr, 0, 136);
    return 1;
}

__attribute__((visibility("default"))) void* XSynchronize(void* d, int on) {
    (void)d; (void)on;
    return 0;
}

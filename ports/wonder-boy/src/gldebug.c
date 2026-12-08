/* gldebug.c -- WB_GLDEBUG=1: registra as funções GL pedidas por SDL_GL_GetProcAddress e erros de
 * shader/programa/framebuffer/textura. Sem a variável, devolve o ponteiro real sem custo. */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <GLES3/gl3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int dbg = -1;
#define R(n) static __typeof__(&n) r_##n
R(glCompileShader); R(glLinkProgram); R(glCheckFramebufferStatus); R(glTexImage2D); R(glCompressedTexImage2D);
R(glGetError); R(glGetShaderiv); R(glGetShaderInfoLog); R(glGetProgramiv); R(glGetProgramInfoLog);
R(glTexStorage2D); R(glRenderbufferStorage); R(glFramebufferTexture2D);
static int nerr;
static void chk(const char *w, unsigned a, unsigned b) {
  GLenum e;
  while ((e = r_glGetError()) != GL_NO_ERROR)
    if (nerr++ < 200) fprintf(stderr, "[gl] erro 0x%x após %s(0x%x, 0x%x)\n", e, w, a, b);
}
static void w_glCompileShader(GLuint s) {
  r_glCompileShader(s); GLint ok = 0; r_glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) { char l[2048] = ""; r_glGetShaderInfoLog(s, sizeof l, NULL, l); fprintf(stderr, "[gl] shader %u FALHOU: %s\n", s, l); }
}
static void w_glLinkProgram(GLuint p) {
  r_glLinkProgram(p); GLint ok = 0; r_glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) { char l[2048] = ""; r_glGetProgramInfoLog(p, sizeof l, NULL, l); fprintf(stderr, "[gl] programa %u FALHOU: %s\n", p, l); }
}
static GLenum w_glCheckFramebufferStatus(GLenum t) {
  GLenum s = r_glCheckFramebufferStatus(t);
  if (s != GL_FRAMEBUFFER_COMPLETE) fprintf(stderr, "[gl] framebuffer incompleto 0x%x\n", s);
  return s;
}
static void w_glTexImage2D(GLenum t, GLint l, GLint i, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void *p) {
  r_glTexImage2D(t, l, i, w, h, b, f, ty, p); chk("glTexImage2D", i, f);
}
static void w_glCompressedTexImage2D(GLenum t, GLint l, GLenum i, GLsizei w, GLsizei h, GLint b, GLsizei sz, const void *p) {
  static unsigned seen[16]; int k;
  for (k = 0; k < 16 && seen[k] && seen[k] != i; k++);
  if (k < 16 && !seen[k]) { seen[k] = i; fprintf(stderr, "[gl] formato comprimido 0x%x (%dx%d)\n", i, w, h); }
  r_glCompressedTexImage2D(t, l, i, w, h, b, sz, p); chk("glCompressedTexImage2D", i, w);
}
static void w_glTexStorage2D(GLenum t, GLsizei n, GLenum i, GLsizei w, GLsizei h) { r_glTexStorage2D(t, n, i, w, h); chk("glTexStorage2D", i, w); }
static void w_glRenderbufferStorage(GLenum t, GLenum i, GLsizei w, GLsizei h) { r_glRenderbufferStorage(t, i, w, h); chk("glRenderbufferStorage", i, w); }
static void w_glFramebufferTexture2D(GLenum t, GLenum a, GLenum tt, GLuint x, GLint l) { r_glFramebufferTexture2D(t, a, tt, x, l); chk("glFramebufferTexture2D", a, x); }

#define W(n) if (!strcmp(name, #n)) { r_##n = real; return (void *)w_##n; }
void *gldbg_getproc(const char *name) {
  void *real = SDL_GL_GetProcAddress(name);
  if (dbg < 0) {
    dbg = getenv("WB_GLDEBUG") && atoi(getenv("WB_GLDEBUG"));
    r_glGetError = SDL_GL_GetProcAddress("glGetError"); r_glGetShaderiv = SDL_GL_GetProcAddress("glGetShaderiv");
    r_glGetShaderInfoLog = SDL_GL_GetProcAddress("glGetShaderInfoLog"); r_glGetProgramiv = SDL_GL_GetProcAddress("glGetProgramiv");
    r_glGetProgramInfoLog = SDL_GL_GetProcAddress("glGetProgramInfoLog");
  }
  if (!dbg || !real) { if (dbg && !real) fprintf(stderr, "[gl] %s AUSENTE\n", name); return real; }
  fprintf(stderr, "[gl] pede %s\n", name);
  W(glCompileShader) W(glLinkProgram) W(glCheckFramebufferStatus) W(glTexImage2D) W(glCompressedTexImage2D)
  W(glTexStorage2D) W(glRenderbufferStorage) W(glFramebufferTexture2D)
  return real;
}

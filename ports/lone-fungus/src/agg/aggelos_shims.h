/* Lone Fungus (copiado do Aggelos): entradas do opengl.nss que o 20XX não usava. Incluído no xx_gles.h antes do xx_entries.h. */
#ifndef AGGELOS_SHIMS_H
#define AGGELOS_SHIMS_H

#include "aggelos_glmem.h"

/* O contexto é do host (SDL/EGL do xx_gles.h); liberar a thread do guest não deve derrubá-lo. */
static EGLBoolean shim_eglReleaseThread(void) { return EGL_TRUE; }
/* Estado puro: o xx_gles.h não renomeia texturas nem inverte o FBO no eixo Y ao desenhar. */
static void shim_glCullFace(GLenum mode) { glCullFace(mode); }
/* Os textos (NanoVG) ligam GL_CULL_FACE. A emulação do clip control nega o Y, o que troca a face da frente; o glClipControl real compensa. */
static void shim_glFrontFace(GLenum mode) { glFrontFace(agg_clip_emulated() ? (mode == GL_CCW ? GL_CW : GL_CCW) : mode); }
static GLboolean shim_glIsTexture(GLuint texture) { return glIsTexture(texture); }

/* O runtime Clickteam do Switch carrega o GL com GLEW e chama funções do GL 4.x sem conferir a versão
 * (ex.: glProgramParameteri logo depois de compilar). Com a versão real do Mali ("OpenGL ES 3.2") o GLEW nem pede
 * essas funções e o ponteiro fica nulo. O guest passa a ver GL 4.5; o host continua usando a string real. */
/* O GLEW carrega as funções de cada extensão ARB só se ela for anunciada. Estas têm no GLES 3.2 as mesmas funções
 * com o mesmo nome (sem sufixo ARB), então anunciá-las faz o GLEW pedir ao GPA o que o host realmente tem. */
static const char *const agg_extra_ext[] = {
    "GL_ARB_get_program_binary", "GL_ARB_vertex_array_object", "GL_ARB_framebuffer_object", "GL_ARB_map_buffer_range",
    "GL_ARB_uniform_buffer_object", "GL_ARB_sampler_objects", "GL_ARB_texture_storage", "GL_ARB_invalidate_subdata",
    "GL_ARB_separate_shader_objects", "GL_ARB_ES2_compatibility", "GL_ARB_ES3_compatibility", "GL_ARB_copy_buffer",
    "GL_ARB_sync", "GL_ARB_vertex_attrib_binding", "GL_ARB_explicit_attrib_location", "GL_ARB_texture_non_power_of_two",
    "GL_ARB_texture_rg", "GL_ARB_half_float_vertex", "GL_ARB_depth_texture",
};
#define AGG_EXTRA_EXT (sizeof(agg_extra_ext) / sizeof(agg_extra_ext[0]))

static const GLubyte *agg_glGetString(GLenum name) {
    if (name == GL_VERSION) return (const GLubyte *)"4.5.0 NVIDIA (GLES)";
    if (name == GL_SHADING_LANGUAGE_VERSION) return (const GLubyte *)"4.50 NVIDIA";
    if (name == GL_EXTENSIONS) {
        static char *all;
        if (!all) {
            const char *base = (const char *)shim_glGetString(GL_EXTENSIONS);
            size_t n = (base ? strlen(base) : 0) + 2;
            for (size_t i = 0; i < AGG_EXTRA_EXT; i++) n += strlen(agg_extra_ext[i]) + 1;
            char *b = (char *)malloc(n);
            if (!b) return (const GLubyte *)base;
            strcpy(b, base ? base : "");
            for (size_t i = 0; i < AGG_EXTRA_EXT; i++) { strcat(b, " "); strcat(b, agg_extra_ext[i]); }
            all = b;
        }
        return (const GLubyte *)all;
    }
    return shim_glGetString(name);
}
static const GLubyte *agg_glGetStringi(GLenum name, GLuint index) {
    if (name == GL_EXTENSIONS) {
        GLint n = 0;
        shim_glGetIntegerv(GL_NUM_EXTENSIONS, &n);
        if (index >= (GLuint)n && index - (GLuint)n < AGG_EXTRA_EXT) return (const GLubyte *)agg_extra_ext[index - n];
    }
    return shim_glGetStringi(name, index);
}
/* O runtime reduz viewport/scissor de 1280x720 para XX_RENDER_W/H. O jogo lê o valor atual e o devolve depois: tem de receber o
 * que ele mesmo definiu, senão a redução vale duas vezes (introdução em 1/4 da tela no R36S, 23/12/2026). */
static GLint lf_vp[4] = {0, 0, 1280, 720}, lf_sc[4] = {0, 0, 1280, 720};
/* A redução depende da textura do FBO atual; o runtime decidia no glViewport, com o FBO anterior (camadas nativas de 640x360 saíam em
 * 320x180). Reaplica depois de cada troca de FBO ou de anexo. */
static void lf_vp_refresh(void) {
    if (!xx_rt_is_scaled()) return;
    shim_glViewport(lf_vp[0], lf_vp[1], lf_vp[2], lf_vp[3]);
    shim_glScissor(lf_sc[0], lf_sc[1], lf_sc[2], lf_sc[3]);
}
static void lf_glViewport(GLint x, GLint y, GLsizei w, GLsizei h) { lf_vp[0] = x; lf_vp[1] = y; lf_vp[2] = w; lf_vp[3] = h; shim_glViewport(x, y, w, h); }
static void lf_glScissor(GLint x, GLint y, GLsizei w, GLsizei h) { lf_sc[0] = x; lf_sc[1] = y; lf_sc[2] = w; lf_sc[3] = h; shim_glScissor(x, y, w, h); }
/* Ao entrar na fase o jogo faz ~20.000 trocas de FBO num só quadro (pré-desenho do mapa). O Mali guarda a memória de cada passe
 * até a GPU terminar: 60 -> 509 MB em 2 s no R36S. Espera a GPU a cada LF_FBO_SYNC trocas no mesmo quadro (um quadro comum tem 12). */
static unsigned lf_cnt[8];
static void lf_glBindFramebuffer(GLenum target, GLuint fb) {
    lf_cnt[1]++;
    static int every = -1; static unsigned n; static uint64_t frame;
    if (every < 0) { const char *e = getenv("LF_FBO_SYNC"); every = e ? atoi(e) : 64; printf("LF_FBO_SYNC %d\n", every); }
    if (frame != xx_gl.total_frames) {
        if (n > 1000) printf("LF_FBO_BURST frame=%llu binds=%u\n", (unsigned long long)frame, n);
        frame = xx_gl.total_frames; n = 0;
    }
    if (every > 0 && ++n % (unsigned)every == 0) glFinish();
    shim_glBindFramebuffer(target, fb);
    lf_vp_refresh();
}
/* Escrita em textura grande ainda usada por draws pendentes: o Mali copia a textura inteira (24 x 16 MB no R36S ao entrar na fase).
 * Mesma cura do AGG_TEXSUB_SYNC, para os outros caminhos de escrita. */
static unsigned lf_up_n[4], lf_up_sync;
static void lf_tex_write(GLuint id, unsigned kind) {
    lf_up_n[kind]++;
    if (!id || id >= AGG_GM_MAX || agg_gm_tex_l0[id] < (4096U << 10) || agg_gm_draws == agg_gm_draws_synced) return;
    agg_gm_draws_synced = agg_gm_draws; glFinish();
    if (!(lf_up_sync++ & 63)) printf("LF_TEX_SYNC id=%u kind=%u sync=%u n=%u/%u/%u/%u f=%llu\n", id, kind, lf_up_sync, lf_up_n[0], lf_up_n[1], lf_up_n[2], lf_up_n[3], (unsigned long long)xx_gl.total_frames);
}
static void lf_glCompressedTexSubImage2D(GLenum t, GLint l, GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLsizei n, const void *d) {
    lf_tex_write(agg_gm_bound(GL_TEXTURE_BINDING_2D), 1); shim_glCompressedTexSubImage2D(t, l, x, y, w, h, f, n, d);
}
static void lf_glCopyTexSubImage2D(GLenum t, GLint l, GLint xo, GLint yo, GLint x, GLint y, GLsizei w, GLsizei h) {
    lf_tex_write(agg_gm_bound(GL_TEXTURE_BINDING_2D), 2);
    if (lf_up_n[2] < 20) printf("LF_COPYTEX dst=%u %d,%d <- %d,%d %dx%d fbo=%u\n", agg_gm_bound(GL_TEXTURE_BINDING_2D), xo, yo, x, y, w, h, xx_gl.bound_draw_fbo);
    static void (*fn)(GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei);
    if (!fn) fn = (__typeof__(fn))eglGetProcAddress("glCopyTexSubImage2D");
    if (fn) fn(t, l, xo, yo, x, y, w, h);
}
static void lf_glCopyImageSubData(GLuint s, GLenum st, GLint sl, GLint sx, GLint sy, GLint sz, GLuint d, GLenum dt, GLint dl, GLint dx, GLint dy, GLint dz, GLsizei w, GLsizei h, GLsizei dep) {
    static void (*fn)(GLuint, GLenum, GLint, GLint, GLint, GLint, GLuint, GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei);
    if (!fn) fn = (__typeof__(fn))eglGetProcAddress("glCopyImageSubData");
    lf_tex_write(dt == GL_TEXTURE_2D ? d : 0, 3);
    if (lf_up_n[3] < 20) printf("LF_COPYIMG %u %d,%d -> %u %d,%d %dx%d\n", s, sx, sy, d, dx, dy, w, h);
    if (fn) fn(s, st, sl, sx, sy, sz, d, dt, dl, dx, dy, dz, w, h, dep);
}
static void lf_glFramebufferTexture2D(GLenum t, GLenum a, GLenum tt, GLuint tex, GLint lvl) { shim_glFramebufferTexture2D(t, a, tt, tex, lvl); lf_vp_refresh(); }
static void agg_glGetIntegerv(GLenum pname, GLint *data) {
    if (data && pname == GL_VIEWPORT) { memcpy(data, lf_vp, sizeof(lf_vp)); return; }
    if (data && pname == GL_SCISSOR_BOX) { memcpy(data, lf_sc, sizeof(lf_sc)); return; }
    if (data && pname == GL_MAJOR_VERSION) { *data = 4; return; }
    if (data && pname == GL_MINOR_VERSION) { *data = 5; return; }
    shim_glGetIntegerv(pname, data);
    if (data && pname == GL_NUM_EXTENSIONS) *data += (GLint)AGG_EXTRA_EXT;
}

/* O Clickteam reaplica MIN/MAG_FILTER (e wrap) da textura em cada sprite (~450 por quadro); no Mali cada chamada
 * revalida a textura e o draw seguinte percorre uma lista que cresce no quadro (perf: ~45% da thread principal).
 * Cache por nome de textura: valor igual ao já aplicado não vai ao driver. AGG_TEXPARAM_CACHE=0 desliga. */
#define AGG_TP_MAX 65536U
static int32_t agg_tp_val[AGG_TP_MAX][4];
static uint8_t agg_tp_ok[AGG_TP_MAX];
static int agg_tp_slot(GLenum pname) {
    switch (pname) {
    case GL_TEXTURE_MIN_FILTER: return 0;
    case GL_TEXTURE_MAG_FILTER: return 1;
    case GL_TEXTURE_WRAP_S: return 2;
    case GL_TEXTURE_WRAP_T: return 3;
    }
    return -1;
}
static int agg_tp_enabled(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("AGG_TEXPARAM_CACHE"); v = !(e && !strcmp(e, "0")); }
    return v;
}
static uint64_t agg_tp_skipped, agg_tp_passed;
static void agg_glTexParameteri(GLenum target, GLenum pname, GLint param) {
    int slot = agg_tp_slot(pname);
    unsigned unit = xx_cur_act_tex >= 0x84C0U ? (unsigned)(xx_cur_act_tex - 0x84C0U) : 0;
    GLuint tex = (target == GL_TEXTURE_2D && unit < 16U) ? xx_unit_tex2d[unit] : 0;
    {   static unsigned dbg;
        if (dbg < 12) { dbg++; printf("AGG_TEXPARAM_CALL target=0x%x pname=0x%x param=0x%x act=0x%x tex=%u\n", target, pname, param, xx_cur_act_tex, tex); }
    }
    if (agg_tp_enabled() && slot >= 0 && tex && tex < AGG_TP_MAX) {
        uint8_t bit = (uint8_t)(1U << slot);
        if ((agg_tp_ok[tex] & bit) && agg_tp_val[tex][slot] == param) {
            if ((++agg_tp_skipped & 0xffffU) == 0)
                printf("AGG_TEXPARAM skipped=%llu passed=%llu\n", (unsigned long long)agg_tp_skipped, (unsigned long long)agg_tp_passed);
            return;
        }
        agg_tp_val[tex][slot] = param;
        agg_tp_ok[tex] |= bit;
    }
    agg_tp_passed++;
    shim_glTexParameteri(target, pname, param);
}
static void agg_glDeleteTextures(GLsizei n, const GLuint *textures) {
    for (GLsizei i = 0; textures && i < n; i++)
        if (textures[i] < AGG_TP_MAX) agg_tp_ok[textures[i]] = 0;
    agg_gm_tex_deleted(n, textures);
    shim_glDeleteTextures(n, textures);
}
static void agg_glGenTextures(GLsizei n, GLuint *textures) {
    shim_glGenTextures(n, textures);
    for (GLsizei i = 0; textures && i < n; i++)
        if (textures[i] < AGG_TP_MAX) agg_tp_ok[textures[i]] = 0;
}

/* Experimento de desempenho: glFlush a cada AGG_FLUSH_EVERY draws (0 = desligado). */
static unsigned agg_flush_every(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("AGG_FLUSH_EVERY"); v = e ? atoi(e) : 0; if (v < 0) v = 0; }
    return (unsigned)v;
}
/* LF_RTLOG=1: alvo de cada desenho (FBO, textura, tamanho real x viewport do jogo), uma linha por combinação nova; e contadores
 * de chamadas a cada 0,25 s dentro de um mesmo quadro longo. */
static unsigned lf_cnt[8]; /* 0 draws 1 fbo 2 clear 3 teximage/sub 4 bufdata 5 prog */
static int lf_rtlog(void) { static int v = -1; if (v < 0) { const char *e = getenv("LF_RTLOG"); v = e && *e == '1'; } return v; }
static void lf_rt_note(void) {
    static uint64_t seen[512]; static unsigned ns; static uint64_t t; static uint64_t fr;
    GLuint fb = xx_gl.bound_draw_fbo, ct = fb < 128 ? xx_fbo_color_tex[fb] : 0;
    const struct xx_tex_meta *m = ct < XX_TEX_META_MAX ? &xx_tex_meta[ct] : NULL;
    int mw = m ? m->w : 0, mh = m ? m->h : 0, sc = m ? m->rt_scaled : 0;
    uint64_t k = ((uint64_t)fb << 48) ^ ((uint64_t)ct << 36) ^ ((uint64_t)mw << 24) ^ ((uint64_t)mh << 13) ^ ((uint64_t)lf_vp[2] << 5) ^ (uint64_t)lf_vp[3] ^ ((uint64_t)xx_cur_vp[2] << 40) ^ (uint64_t)sc;
    unsigned i = 0; while (i < ns && seen[i] != k) i++;
    if (i == ns && ns < 512) { seen[ns++] = k;
        printf("LF_RT f=%llu fbo=%u tex=%u %dx%d scaled=%d orig=%dx%d vp-jogo=%d,%d,%d,%d vp-real=%d,%d,%d,%d src=%u prog=%u\n", (unsigned long long)xx_gl.total_frames, fb, ct, mw, mh, sc,
               m ? m->orig_w : 0, m ? m->orig_h : 0, lf_vp[0], lf_vp[1], lf_vp[2], lf_vp[3], xx_cur_vp[0], xx_cur_vp[1], xx_cur_vp[2], xx_cur_vp[3], xx_unit_tex2d[0], xx_cur_prog); }
    uint64_t now = xx_now_ns();
    if (fr != xx_gl.total_frames) { fr = xx_gl.total_frames; t = now; memset(lf_cnt, 0, sizeof(lf_cnt)); }
    if (now - t > 250000000ULL) { t = now;
        printf("LF_LONGO f=%llu draws=%u fbo=%u tex=%u comp=%u fb-atual=%u tex-alvo=%u %dx%d vp=%dx%d src=%u prog=%u t=%.2f\n", (unsigned long long)fr, lf_cnt[0], lf_cnt[1], lf_cnt[3], lf_up_n[1], fb, ct, mw, mh,
               lf_vp[2], lf_vp[3], xx_unit_tex2d[0], xx_cur_prog, (double)now / 1e9); fflush(stdout); }
}
static void agg_glDrawArrays(GLenum mode, GLint first, GLsizei count) {
    if (lf_rtlog()) { lf_rt_note(); lf_cnt[0]++; }
    static unsigned n;
    shim_glDrawArrays(mode, first, count);
    agg_gm_draws++;
    unsigned every = agg_flush_every();
    if (every && ++n >= every) { n = 0; glFlush(); }
}

/* O jogo pede eglSwapInterval pelo GPA; o intervalo do host fica com o port (AGG_SWAP_INTERVAL, padrão 1). */
static EGLBoolean agg_eglSwapInterval(EGLDisplay dpy, EGLint interval) {
    (void)dpy;
    static EGLint last = -12345;
    if (interval != last) { last = interval; printf("AGG_SWAP_INTERVAL guest=%d\n", interval); }
    return EGL_TRUE;
}

/* Funções que o host não tem viram stubs que devolvem 0 e registram o nome na primeira chamada. */
#include "aggelos_nullfns.h"   /* gerado pelo build.py: AGG_NULLFN_COUNT, agg_nullfns[] */
static const char *agg_null_names[AGG_NULLFN_COUNT];
static unsigned agg_null_used;
static pthread_mutex_t agg_null_lock = PTHREAD_MUTEX_INITIALIZER;
static void agg_null_hit(unsigned i) {
    static unsigned char seen[AGG_NULLFN_COUNT];
    if (i < AGG_NULLFN_COUNT && !seen[i]) {
        seen[i] = 1;
        printf("AGG_GL_NULL_CALL %s\n", agg_null_names[i] ? agg_null_names[i] : "?");
    }
}

/* GL 4.5 glClipControl -> GL_EXT_clip_control do Mali (mesmos enums). */
static void (*agg_clip_fn)(GLenum, GLenum);
static GLenum agg_clip_o, agg_clip_d;
static void agg_clip_blit(int begin) { /* 1 = estado padrão do GL para a cópia final; 0 = devolve o do jogo */
    if (!agg_clip_fn || !agg_clip_o) return;
    if (begin) agg_clip_fn(0x8CA1 /* LOWER_LEFT */, 0x935E /* NEGATIVE_ONE_TO_ONE */);
    else agg_clip_fn(agg_clip_o, agg_clip_d);
}
static void agg_glClipControl(GLenum origin, GLenum depth) {
    static void (*fn)(GLenum, GLenum);
    static int tried;
    if (!tried) {
        tried = 1;
        fn = (void (*)(GLenum, GLenum))eglGetProcAddress("glClipControlEXT");
        if (agg_clip_emulated()) fn = NULL; /* sem a extensão: emulado no vertex shader (aggelos_shader.h) */
        printf("AGG_CLIP_CONTROL host=%s\n", fn ? "glClipControlEXT" : "ausente");
    }
    static GLenum last_o, last_d;
    if (origin != last_o || depth != last_d) {
        last_o = origin; last_d = depth;
        printf("AGG_CLIP_CONTROL origin=0x%x depth=0x%x\n", origin, depth);
        if (!fn && origin != 0x8CA2) printf("AGG_CLIP_EMULATION_WARNING origem LOWER_LEFT não é emulada\n");
    }
    agg_clip_fn = fn; agg_clip_o = origin; agg_clip_d = depth;
    if (fn) fn(origin, depth);
}

/* Lone Fungus: o main (gll do NintendoSDK 18.3.2) pede as 2.956 funções GL ao eglGetProcAddress em sequência e sem
 * condição; não há GLEW nem trampolins. O que o host não tem recebe um stub numerado (agg_nullfns), nunca NULL. */
#include "lf_dat.h"
#include "lf_ev.h"
#include "lf_audio.h"
static void agg_after_hooks(void) { printf("AGG_READY lonefungus\n"); lf_dat_install(); lf_ev_install(); lf_aud_install(); }

static void (*agg_gpa_inner(const char *procname))(void) {
    if (!procname) return NULL;
    if (!strcmp(procname, "glClipControl")) return (void (*)(void))agg_glClipControl;
    if (!strcmp(procname, "glGetString")) return (void (*)(void))agg_glGetString;
    if (!strcmp(procname, "glGetIntegerv")) return (void (*)(void))agg_glGetIntegerv;
    if (!strcmp(procname, "glFrontFace")) return (void (*)(void))shim_glFrontFace;
    if (!strcmp(procname, "glViewport")) return (void (*)(void))lf_glViewport;
    if (!strcmp(procname, "glCompressedTexSubImage2D")) return (void (*)(void))lf_glCompressedTexSubImage2D;
    if (!strcmp(procname, "glCopyTexSubImage2D")) return (void (*)(void))lf_glCopyTexSubImage2D;
    if (!strcmp(procname, "glCopyImageSubData")) return (void (*)(void))lf_glCopyImageSubData;
    if (!strcmp(procname, "glFramebufferTexture2D")) return (void (*)(void))lf_glFramebufferTexture2D;
    if (!strcmp(procname, "glScissor")) return (void (*)(void))lf_glScissor;
    if (!strcmp(procname, "glBindFramebuffer")) return (void (*)(void))lf_glBindFramebuffer;
    if (!strcmp(procname, "glGetStringi")) return (void (*)(void))agg_glGetStringi;
    if (!strcmp(procname, "glTexParameteri")) return (void (*)(void))agg_glTexParameteri;
    if (!strcmp(procname, "glDrawArrays")) return (void (*)(void))agg_glDrawArrays;
    if (!strcmp(procname, "eglSwapInterval")) return (void (*)(void))agg_eglSwapInterval;
    if (!strcmp(procname, "glDeleteTextures")) return (void (*)(void))agg_glDeleteTextures;
    if (!strcmp(procname, "glGenTextures")) return (void (*)(void))agg_glGenTextures;
    void (*fn)(void) = agg_gm_gpa(procname);
    if (fn) return fn;
    fn = shim_eglGetProcAddress(procname);
    if (fn) return fn;
    pthread_mutex_lock(&agg_null_lock);
    for (unsigned i = 0; i < agg_null_used; i++)
        if (!strcmp(agg_null_names[i], procname)) { pthread_mutex_unlock(&agg_null_lock); return agg_nullfns[i]; }
    if (agg_null_used >= AGG_NULLFN_COUNT) { pthread_mutex_unlock(&agg_null_lock); return NULL; }
    unsigned i = agg_null_used++;
    agg_null_names[i] = strdup(procname);
    pthread_mutex_unlock(&agg_null_lock);
    return agg_nullfns[i];
}

#include "lf_gltrace.h"
#include "lf_batch.h"
#include "lf_glthread.h"
static void (*agg_gpa_gl(const char *procname))(void) {
    void (*f)(void) = agg_gpa_inner(procname);
    return procname && !strncmp(procname, "gl", 2) ? lf_batch_wrap(procname, f) : f;
}
static void (*agg_eglGetProcAddress(const char *procname))(void) {
    void (*f)(void); lfg_inicia();
    if (lfg.on == 1 && LFG_MEU) { struct lfg_sync s = {.f = (void *)agg_gpa_gl, .x = {(uint64_t)(uintptr_t)procname}}; f = (void (*)(void))(uintptr_t)lfg_sync_call(&s); }
    else f = agg_gpa_gl(procname);
    if (!procname) return f;
    if (!strncmp(procname, "gl", 2)) f = lf_glt_wrap(procname, f);
    return lfg_wrap(procname, f);
}

#endif

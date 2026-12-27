/* Aggelos: apresentação numa thread própria (padrão; AGG_PRESENT_THREAD=0 volta ao swap na principal).
 *
 * Motivo (medido 02/12/2026): o eglSwapBuffers do libmali (SDL kmsdrm + gbm) bloqueia num futex até a GPU acabar
 * todo o trabalho enviado; CPU (~19 ms) e GPU (~13,6 ms, 51% ocupada) andavam em série → 37 fps.
 * Aqui o contexto do jogo fica sem superfície (EGL_KHR_surfaceless_context) e desenha em duas texturas alternadas;
 * um contexto compartilhado, noutra thread, espera a fence do quadro na GPU (glWaitSync), faz o blit no painel e o swap.
 * A principal só espera se a thread ainda estiver presa no quadro anterior.
 * Incluído pelo build.py antes de shim_eglMakeCurrent (usa xx_gl e o cache de estado do xx_gles.h). */
#include <pthread.h>

static struct {
    int state;               /* -1 não decidido, 0 desligado, 1 ligado */
    pthread_t th;
    pthread_mutex_t mu;
    pthread_cond_t cv;
    EGLContext ctx;
    GLuint tex[2];
    int cur;                 /* textura em que o jogo desenha agora */
    int busy;                /* thread com um quadro em mãos */
    GLuint job_tex;
    void *job_fence;
    int job_pagina;
    uint64_t wait_ns, waits;
} aggp = { -1, 0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER };

static int agg_present_active(void) { return aggp.state == 1; }
/* Página de menu aberta no modo 4:3 (lf_ev.h): 1 + linhas (de 480) que a imagem desce. O menu tem 640x360 no alto da janela de 640x480;
 * aqui ele aparece inteiro no meio da tela, com faixas pretas, como o menu inicial. 0 = imagem normal. */
static volatile int lf_pagina;
static void agg_pagina_draw(int pag, int x, int y, int w, int h) {
    const int d = (pag - 1) * h / 480;
    glDisable(GL_SCISSOR_TEST); glClearColor(0.0f, 0.0f, 0.0f, 1.0f); glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST); glScissor(x, y + h / 8, w, h - 2 * (h / 8)); glViewport(x, y - d, w, h);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); glDisable(GL_SCISSOR_TEST);
}

static void *agg_present_main(void *arg) {
    (void)arg;
    /* Pelo SDL: SDL_GL_SwapWindow recusa a janela se ela não estiver atual nesta thread. */
    if (SDL_GL_MakeCurrent(xx_gl.sdl_win, (SDL_GLContext)aggp.ctx) != 0) {
        printf("AGG_PRESENT thread makecurrent falhou: %s err=0x%x\n", SDL_GetError(), eglGetError());
        fflush(stdout);
        abort();
    }
    const char *vs = getenv("XX_VSYNC");
    SDL_GL_SetSwapInterval((vs && !strcmp(vs, "0")) ? 0 : 1);
    nxcompat_video_decision dec = {0};
    if (nxcompat_video_content_rect(xx_gl.aspect_policy, xx_gl.game_w, xx_gl.game_h,
                                    xx_gl.panel_w, xx_gl.panel_h, &dec) != 0)
        dec.content = (nxcompat_video_rect){0, 0, xx_gl.panel_w, xx_gl.panel_h};
    const int bars = dec.content.x || dec.content.y || dec.content.w != xx_gl.panel_w || dec.content.h != xx_gl.panel_h;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST); glDisable(GL_CULL_FACE);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glUseProgram(xx_gl.blit_prog);
    glUniform1f(xx_gl.blit_u_force_opaque, 1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindBuffer(GL_ARRAY_BUFFER, xx_gl.blit_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (const void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (const void *)8);
    printf("AGG_PRESENT thread ok content=%d,%d %dx%d bars=%d\n", dec.content.x, dec.content.y,
           dec.content.w, dec.content.h, bars);
    for (;;) {
        pthread_mutex_lock(&aggp.mu);
        while (!aggp.job_tex) pthread_cond_wait(&aggp.cv, &aggp.mu);
        GLuint tex = aggp.job_tex;
        void *fence = aggp.job_fence;
        const int pag = aggp.job_pagina;
        aggp.job_tex = 0;
        aggp.job_fence = NULL;
        pthread_mutex_unlock(&aggp.mu);

        if (fence) xx_gl.fn_glWaitSync(fence, 0, 0xFFFFFFFFFFFFFFFFull /* GL_TIMEOUT_IGNORED */);
        if (bars) {
            glViewport(0, 0, xx_gl.panel_w, xx_gl.panel_h);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        glViewport(dec.content.x, dec.content.y, dec.content.w, dec.content.h);
        glBindTexture(GL_TEXTURE_2D, tex);
        if (pag) agg_pagina_draw(pag, dec.content.x, dec.content.y, dec.content.w, dec.content.h);
        else glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        SDL_GL_SwapWindow(xx_gl.sdl_win);
        if (fence) xx_gl.fn_glDeleteSync(fence);

        pthread_mutex_lock(&aggp.mu);
        aggp.busy = 0;
        pthread_cond_broadcast(&aggp.cv);
        pthread_mutex_unlock(&aggp.mu);
    }
    return NULL;
}

/* Na principal, na primeira apresentação (contexto do jogo atual com a superfície da janela). */
static void agg_present_init(void) {
    const char *e = getenv("AGG_PRESENT_THREAD");
    aggp.state = 0;
    if (e && atoi(e) <= 0) { printf("AGG_PRESENT off (AGG_PRESENT_THREAD=0)\n"); return; }
    const char *ext = eglQueryString(xx_gl.egl_dpy, EGL_EXTENSIONS);
    if (!xx_gl.use_sdl || !xx_gl.sdl_win || xx_gl.no_present_fbo || !xx_gl.game_fbo || xx_gl.es_major < 3 ||
        !xx_gl.fn_glFenceSync || !xx_gl.fn_glWaitSync || !xx_gl.fn_glDeleteSync ||
        !ext || !strstr(ext, "EGL_KHR_surfaceless_context")) {
        printf("AGG_PRESENT off: requisito ausente (sdl=%d es=%d surfaceless=%d)\n", xx_gl.use_sdl, xx_gl.es_major,
               ext && strstr(ext, "EGL_KHR_surfaceless_context") ? 1 : 0);
        return;
    }
    EGLint cfgid = 0, ver = 2, n = 0;
    EGLConfig cfg = NULL;
    eglQueryContext(xx_gl.egl_dpy, xx_gl.egl_ctx, EGL_CONFIG_ID, &cfgid);
    eglQueryContext(xx_gl.egl_dpy, xx_gl.egl_ctx, EGL_CONTEXT_CLIENT_VERSION, &ver);
    const EGLint ca[] = {EGL_CONFIG_ID, cfgid, EGL_NONE};
    if (!eglChooseConfig(xx_gl.egl_dpy, ca, &cfg, 1, &n) || n < 1) {
        printf("AGG_PRESENT off: config %d não achada\n", cfgid);
        return;
    }
    const EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, ver, EGL_NONE};
    aggp.ctx = eglCreateContext(xx_gl.egl_dpy, cfg, xx_gl.egl_ctx, xa);
    if (aggp.ctx == EGL_NO_CONTEXT) {
        printf("AGG_PRESENT off: eglCreateContext err=0x%x\n", eglGetError());
        return;
    }
    /* Segunda textura de cor, igual à primeira. */
    GLint prev_tex = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_tex);
    aggp.tex[0] = xx_gl.game_color_tex;
    glGenTextures(1, &aggp.tex[1]);
    glBindTexture(GL_TEXTURE_2D, aggp.tex[1]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (xx_gl.fbo_rgb565)
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, xx_gl.game_w, xx_gl.game_h, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, NULL);
    else
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, xx_gl.game_w, xx_gl.game_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prev_tex);
    aggp.cur = 0;
    /* O contexto do jogo larga a superfície da janela (só desenha em FBOs). */
    if (!eglMakeCurrent(xx_gl.egl_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, xx_gl.egl_ctx)) {
        printf("AGG_PRESENT off: surfaceless makecurrent err=0x%x\n", eglGetError());
        eglMakeCurrent(xx_gl.egl_dpy, xx_gl.egl_surf, xx_gl.egl_surf, xx_gl.egl_ctx);
        eglDestroyContext(xx_gl.egl_dpy, aggp.ctx);
        return;
    }
    glFinish();
    if (pthread_create(&aggp.th, NULL, agg_present_main, NULL) != 0) {
        printf("AGG_PRESENT off: pthread_create\n");
        eglMakeCurrent(xx_gl.egl_dpy, xx_gl.egl_surf, xx_gl.egl_surf, xx_gl.egl_ctx);
        return;
    }
    aggp.state = 1;
    printf("AGG_PRESENT on cfg=%d es=%d tex=%u/%u\n", cfgid, ver, aggp.tex[0], aggp.tex[1]);
}

/* Na principal, no lugar do blit + swap: entrega o quadro pronto e troca a textura de cor do FBO do jogo. */
static void agg_present_post(void) {
    void *fence = xx_gl.fn_glFenceSync(0x9117 /* GL_SYNC_GPU_COMMANDS_COMPLETE */, 0);
    glFlush();
    uint64_t t0 = xx_now_ns();
    pthread_mutex_lock(&aggp.mu);
    int waited = aggp.busy;
    while (aggp.busy) pthread_cond_wait(&aggp.cv, &aggp.mu);
    aggp.job_tex = aggp.tex[aggp.cur];
    aggp.job_fence = fence;
    aggp.job_pagina = lf_pagina;
    aggp.busy = 1;
    pthread_cond_broadcast(&aggp.cv);
    pthread_mutex_unlock(&aggp.mu);
    if (waited) { aggp.wait_ns += xx_now_ns() - t0; aggp.waits++; }
    if (xx_gl.prof) xx_prof.swap_ns += xx_now_ns() - t0;

    aggp.cur ^= 1;
    xx_gl.game_color_tex = aggp.tex[aggp.cur];
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, xx_gl.game_fbo);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, aggp.tex[aggp.cur], 0);
    if (xx_hw_dfbo == 0xffffffffU) xx_hw_dfbo = xx_gl.game_fbo;
    else if (xx_hw_dfbo != xx_gl.game_fbo) glBindFramebuffer(GL_DRAW_FRAMEBUFFER, xx_hw_dfbo);
    if ((xx_gl.total_frames % 120) == 0) {
        printf("AGG_PRESENT_STATS frames=%llu waits=%llu wait_ms=%.1f\n", (unsigned long long)xx_gl.total_frames,
               (unsigned long long)aggp.waits, aggp.wait_ns / 1e6);
        aggp.waits = 0; aggp.wait_ns = 0;
    }
}

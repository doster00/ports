/* Lone Fungus: sprites em lote. O motor desenha cada sprite com um glDrawArrays(4 vértices) e três uniformes (~490 por quadro, sempre o mesmo
 * programa e, em geral, a mesma textura); no Mali-G31 + A35 são ~30 us por desenho (~15 ms). Aqui os desenhos seguidos do programa de sprite viram
 * instâncias de um só desenho. Toda outra função GL do jogo passa por um trampolim que descarrega o lote antes, então a ordem não muda.
 * LF_BATCH=0 desliga; LF_BATCHSTAT=1 imprime a contagem. */
#ifndef LF_BATCH_H
#define LF_BATCH_H
#define LFB_MAX 512
/* O runtime compila com os cabeçalhos do GLES2; o que é do GLES3 vem do eglGetProcAddress. */
#ifndef GL_COPY_READ_BUFFER
#define GL_COPY_READ_BUFFER 0x8F36
#endif
#define LFB_MAP_ESCRITA (2 | 4 | 0x20) /* WRITE | INVALIDATE_RANGE | UNSYNCHRONIZED */
static void *(*lfb_Map)(GLenum, GLintptr, GLsizeiptr, GLbitfield);
static GLboolean (*lfb_Unmap)(GLenum);
static void (*lfb_DrawInst)(GLenum, GLint, GLsizei, GLsizei);
static void (*lfb_Divisor)(GLuint, GLuint);
static void (*lfb_GetAttachedShaders)(GLuint, GLsizei, GLsizei *, GLuint *);
static void (*lfb_GetShaderSource)(GLuint, GLsizei, GLsizei *, char *);
static void (*lfb_GetUniformfv)(GLuint, GLint, GLfloat *);
static void (*lfb_GetVertexAttribiv)(GLuint, GLenum, GLint *);
static void (*lfb_GetVertexAttribPointerv)(GLuint, GLenum, void **);
static int lfb_procs(void) {
    lfb_Map = (__typeof__(lfb_Map))eglGetProcAddress("glMapBufferRange"); lfb_Unmap = (__typeof__(lfb_Unmap))eglGetProcAddress("glUnmapBuffer");
    lfb_DrawInst = (__typeof__(lfb_DrawInst))eglGetProcAddress("glDrawArraysInstanced"); lfb_Divisor = (__typeof__(lfb_Divisor))eglGetProcAddress("glVertexAttribDivisor");
    lfb_GetAttachedShaders = (__typeof__(lfb_GetAttachedShaders))eglGetProcAddress("glGetAttachedShaders");
    lfb_GetShaderSource = (__typeof__(lfb_GetShaderSource))eglGetProcAddress("glGetShaderSource");
    lfb_GetUniformfv = (__typeof__(lfb_GetUniformfv))eglGetProcAddress("glGetUniformfv");
    lfb_GetVertexAttribiv = (__typeof__(lfb_GetVertexAttribiv))eglGetProcAddress("glGetVertexAttribiv");
    lfb_GetVertexAttribPointerv = (__typeof__(lfb_GetVertexAttribPointerv))eglGetProcAddress("glGetVertexAttribPointerv");
    return lfb_GetAttachedShaders && lfb_GetShaderSource && lfb_GetUniformfv && lfb_GetVertexAttribiv && lfb_GetVertexAttribPointerv && lfb_Map && lfb_Unmap && lfb_DrawInst && lfb_Divisor;
}
#define LFB_RING (1u << 20)
struct lfb_inst { float m[4], t[4], slice[4], color[4]; };
static struct {
    int on, off, quad_ok; /* off: mono/invert ligados -> desenho original */
    GLuint cur, sprite, prog, vao, quad, ring; GLint u_proj, l_tr, l_pr, l_sl, l_co, l_mo, l_in; uint32_t pos;
    float tr[16], pr[16], sl[4], co[4], mono, inv; int pr_sent; pthread_t dona;
    uint64_t draws, lotes, fora;
    struct lfb_inst q[LFB_MAX];
} lfb;
static volatile uint32_t lfb_n; /* pendentes; lido pelos trampolins */

__attribute__((used)) static void lf_batch_flush(void) {
    uint32_t n = lfb_n; if (!n || !pthread_equal(pthread_self(), lfb.dona)) return;
    lfb_n = 0; lfb.lotes++; lfb.draws += n; agg_gm_draws++; /* o AGG_TEXSUB_SYNC e o lf_tex_write dependem desta conta */
    size_t sz = n * sizeof(struct lfb_inst);
    glBindBuffer(GL_ARRAY_BUFFER, lfb.ring);
    if (lfb.pos + sz > LFB_RING) { glBufferData(GL_ARRAY_BUFFER, LFB_RING, NULL, GL_STREAM_DRAW); lfb.pos = 0; }
    void *p = lfb_Map(GL_ARRAY_BUFFER, lfb.pos, sz, LFB_MAP_ESCRITA);
    if (p) { memcpy(p, lfb.q, sz); lfb_Unmap(GL_ARRAY_BUFFER); } else glBufferSubData(GL_ARRAY_BUFFER, lfb.pos, sz, lfb.q);
    glUseProgram(lfb.prog);
    if (!lfb.pr_sent) { glUniformMatrix4fv(lfb.u_proj, 1, GL_FALSE, lfb.pr); lfb.pr_sent = 1; }
    xx_gl.fn_glBindVertexArray(lfb.vao);
    for (GLuint i = 0; i < 4; i++) glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(struct lfb_inst), (const void *)(uintptr_t)(lfb.pos + i * 16));
    lfb.pos += (uint32_t)sz;
    lfb_DrawInst(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)n);
    xx_gl.fn_glBindVertexArray(xx_hw_vao);
    glBindBuffer(GL_ARRAY_BUFFER, xx_cur_abuf);
    glUseProgram(xx_hw_prog);
}
static GLuint lfb_compile(GLenum t, const char *s) {
    GLuint h = glCreateShader(t); GLint ok = 0; glShaderSource(h, 1, &s, NULL); glCompileShader(h); glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok) { char l[512] = ""; glGetShaderInfoLog(h, sizeof l, NULL, l); printf("LF_BATCH compile: %s\n", l); }
    return ok ? h : 0;
}
static int lfb_create(void) {
    char vs[1024];
    snprintf(vs, sizeof vs, "#version 300 es\nprecision highp float;\nlayout(location=0) in vec2 p;layout(location=1) in vec4 m;layout(location=2) in vec4 t;layout(location=3) in vec4 s;layout(location=4) in vec4 c;\n"
        "uniform mat4 projection;out vec2 uv;flat out vec4 cor;void main(){uv=p*s.zw+s.xy;cor=c;gl_Position=projection*vec4(m.xy*p.x+m.zw*p.y+t.xy,t.z,1.0);%s}\n", agg_clip_emulated() ? "gl_Position.y=-gl_Position.y;" : "");
    GLuint v = lfb_compile(GL_VERTEX_SHADER, vs), f = lfb_compile(GL_FRAGMENT_SHADER, "#version 300 es\nprecision highp float;\nuniform sampler2D image;in vec2 uv;flat in vec4 cor;out vec4 o;void main(){o=texture(image,uv)*cor;}\n");
    if (!v || !f) return 0;
    lfb.prog = glCreateProgram(); glAttachShader(lfb.prog, v); glAttachShader(lfb.prog, f); glLinkProgram(lfb.prog); GLint ok = 0; glGetProgramiv(lfb.prog, GL_LINK_STATUS, &ok);
    glDeleteShader(v); glDeleteShader(f); if (!ok) return 0;
    lfb.u_proj = glGetUniformLocation(lfb.prog, "projection"); glUseProgram(lfb.prog); glUniform1i(glGetUniformLocation(lfb.prog, "image"), 0);
    static const float q[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    float g[8]; memcpy(g, q, sizeof q); /* a ordem real vem do VAO do jogo (lfb_quad) */
    glGenBuffers(1, &lfb.quad); glGenBuffers(1, &lfb.ring);
    xx_gl.fn_glGenVertexArrays(1, &lfb.vao); xx_gl.fn_glBindVertexArray(lfb.vao);
    glBindBuffer(GL_ARRAY_BUFFER, lfb.quad); glBufferData(GL_ARRAY_BUFFER, sizeof g, g, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, NULL); glEnableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, lfb.ring); glBufferData(GL_ARRAY_BUFFER, LFB_RING, NULL, GL_STREAM_DRAW);
    for (GLuint i = 1; i < 5; i++) { glEnableVertexAttribArray(i); lfb_Divisor(i, 1); glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(struct lfb_inst), NULL); }
    xx_gl.fn_glBindVertexArray(xx_hw_vao); glBindBuffer(GL_ARRAY_BUFFER, xx_cur_abuf); glUseProgram(xx_hw_prog);
    return 1;
}
/* Lê os 4 vértices que o jogo usa (VAO atual): posição z=0 e coordenada de textura igual à posição, em ordem qualquer. */
static int lfb_read_attr(const char *nome, int comp, float *out) {
    GLint loc = glGetAttribLocation(lfb.sprite, nome), b = 0, st = 0, sz = 0, ty = 0; void *off = NULL;
    if (loc < 0) return 0;
    lfb_GetVertexAttribiv((GLuint)loc, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &b); lfb_GetVertexAttribiv((GLuint)loc, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &st);
    lfb_GetVertexAttribiv((GLuint)loc, GL_VERTEX_ATTRIB_ARRAY_SIZE, &sz); lfb_GetVertexAttribiv((GLuint)loc, GL_VERTEX_ATTRIB_ARRAY_TYPE, &ty); lfb_GetVertexAttribPointerv((GLuint)loc, GL_VERTEX_ATTRIB_ARRAY_POINTER, &off);
    printf("LF_BATCH attr %s loc=%d buf=%d stride=%d size=%d type=0x%x\n", nome, loc, b, st, sz, ty);
    if (!b || sz < comp || ty != GL_FLOAT) return 0;
    if (!st) st = sz * 4;
    glBindBuffer(GL_COPY_READ_BUFFER, (GLuint)b); const uint8_t *p = lfb_Map(GL_COPY_READ_BUFFER, (GLintptr)off, 3 * st + comp * 4, 1 /* READ */);
    if (p) { for (int i = 0; i < 4; i++) memcpy(out + i * comp, p + i * st, (size_t)comp * 4); lfb_Unmap(GL_COPY_READ_BUFFER); }
    glBindBuffer(GL_COPY_READ_BUFFER, 0); return p != NULL;
}
static int lfb_quad(void) {
    float a[12], t[8]; GLint sz = 0; GLint l = glGetAttribLocation(lfb.sprite, "position"); if (l < 0) return 0;
    lfb_GetVertexAttribiv((GLuint)l, GL_VERTEX_ATTRIB_ARRAY_SIZE, &sz); int pc = sz >= 3 ? 3 : 2; memset(a, 0, sizeof a);
    if (!lfb_read_attr("position", pc, a) || !lfb_read_attr("texCoord", 2, t)) return 0;
    float g[8]; for (int i = 0; i < 4; i++) { g[2 * i] = a[pc * i]; g[2 * i + 1] = a[pc * i + 1]; printf("LF_BATCH v%d pos=%g,%g uv=%g,%g\n", i, g[2 * i], g[2 * i + 1], t[2 * i], t[2 * i + 1]);
        if (g[2 * i] != t[2 * i] || g[2 * i + 1] != t[2 * i + 1] || (pc == 3 && a[3 * i + 2] != 0)) return 0; }
    glBindBuffer(GL_ARRAY_BUFFER, lfb.quad); glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof g, g); glBindBuffer(GL_ARRAY_BUFFER, xx_cur_abuf);
    return 1;
}
static int lfb_is_sprite(GLuint p) {
    GLint n = 0; glGetProgramiv(p, GL_ACTIVE_UNIFORMS, &n); if (n != 7) return 0;
    GLuint s[4]; GLsizei k = 0; char b[2048]; lfb_GetAttachedShaders(p, 4, &k, s); int ok = 0;
    for (GLsizei i = 0; i < k; i++) { GLint ty = 0; glGetShaderiv(s[i], GL_SHADER_TYPE, &ty); GLsizei ln = 0; b[0] = 0; lfb_GetShaderSource(s[i], sizeof b, &ln, b);
        if (ty == GL_FRAGMENT_SHADER) ok += strstr(b, "{\tfragmentColor = texture(image, textureCoordinate);\tfragmentColor *= blendColor;\tif(invert > 0") != NULL && strstr(b, "* fragmentColor.a;\t}}") != NULL;
        else ok += strstr(b, "textureCoordinate = texCoord*slice.zw + slice.xy;\tvec4 pos = projection * transform * vec4(position,1);\tgl_Position = pos;}") != NULL; }
    printf("LF_BATCH prog=%u uniformes=%d shaders=%d confere=%d\n", p, n, (int)k, ok);
    return k == 2 && ok == 2;
}
static void lfb_UseProgram(GLuint p) {
    if (p != lfb.sprite) lf_batch_flush();
    lfb.cur = p; shim_glUseProgram(p);
    static uint8_t visto[256];
    if (!lfb.on || lfb.sprite || !p || p >= 256 || visto[p]) return;
    visto[p] = 1;
    if (!lfb_is_sprite(p)) return;
    lfb.l_tr = glGetUniformLocation(p, "transform"); lfb.l_pr = glGetUniformLocation(p, "projection"); lfb.l_sl = glGetUniformLocation(p, "slice"); lfb.l_co = glGetUniformLocation(p, "blendColor");
    lfb.l_mo = glGetUniformLocation(p, "mono"); lfb.l_in = glGetUniformLocation(p, "invert");
    lfb_GetUniformfv(p, lfb.l_tr, lfb.tr); lfb_GetUniformfv(p, lfb.l_pr, lfb.pr); lfb_GetUniformfv(p, lfb.l_sl, lfb.sl); lfb_GetUniformfv(p, lfb.l_co, lfb.co); lfb_GetUniformfv(p, lfb.l_mo, &lfb.mono); lfb_GetUniformfv(p, lfb.l_in, &lfb.inv);
    lfb.off = lfb.mono != 0 || lfb.inv != 0; lfb.dona = pthread_self();
    if (lfb_create()) lfb.sprite = p; else lfb.on = 0;
    printf("LF_BATCH on=%d prog=%u->%u\n", lfb.on, p, lfb.prog);
}
#define LFB_S (lfb.sprite && lfb.cur == lfb.sprite)
static void lfb_UniformMatrix4fv(GLint loc, GLsizei n, GLboolean tr, const GLfloat *v) {
    if (LFB_S && n == 1 && !tr) {
        if (loc == lfb.l_tr) { memcpy(lfb.tr, v, 64); return; }
        if (loc == lfb.l_pr) { if (memcmp(lfb.pr, v, 64)) { lf_batch_flush(); memcpy(lfb.pr, v, 64); lfb.pr_sent = 0; } return; }
    }
    lf_batch_flush(); shim_glUniformMatrix4fv(loc, n, tr, v);
}
static void lfb_Uniform4f(GLint loc, GLfloat a, GLfloat b, GLfloat c, GLfloat d) {
    if (LFB_S) { float *q = loc == lfb.l_sl ? lfb.sl : loc == lfb.l_co ? lfb.co : NULL; if (q) { q[0] = a; q[1] = b; q[2] = c; q[3] = d; return; } }
    lf_batch_flush(); shim_glUniform4f(loc, a, b, c, d);
}
static void lfb_Uniform1f(GLint loc, GLfloat a) {
    lf_batch_flush();
    if (LFB_S) { if (loc == lfb.l_mo) lfb.mono = a; if (loc == lfb.l_in) lfb.inv = a; lfb.off = lfb.mono != 0 || lfb.inv != 0; }
    shim_glUniform1f(loc, a);
}
static void lfb_BindVertexArray(GLuint v) { if (v != xx_cur_vao || v != xx_hw_vao) lf_batch_flush(); shim_glBindVertexArray(v); }
static void lfb_BindTexture(GLenum t, GLuint x) {
    unsigned u = xx_cur_act_tex - 0x84C0U;
    if (t != GL_TEXTURE_2D || u >= 16 || xx_unit_tex2d[u] != x) lf_batch_flush();
    shim_glBindTexture(t, x);
}
static void lfb_TexParameteri(GLenum t, GLenum pn, GLint v) {
    int s = agg_tp_slot(pn); unsigned u = xx_cur_act_tex - 0x84C0U; GLuint x = t == GL_TEXTURE_2D && u < 16 ? xx_unit_tex2d[u] : 0;
    if (!(agg_tp_enabled() && s >= 0 && x && x < AGG_TP_MAX && (agg_tp_ok[x] >> s & 1) && agg_tp_val[x][s] == v)) lf_batch_flush();
    agg_glTexParameteri(t, pn, v);
}
#include "lf_nvgdiag.h"
static void lfb_DrawArrays(GLenum mode, GLint first, GLsizei n) {
    if (!LFB_S) { lf_batch_flush(); lf_nvg_draw(mode, first, n); return; }
    const float *m = lfb.tr;
    if (!lfb.quad_ok) { lfb.quad_ok = lfb_quad() ? 1 : -1; printf("LF_BATCH quad=%d\n", lfb.quad_ok); }
    if (lfb.quad_ok < 0 || lfb.off || mode != GL_TRIANGLE_STRIP || first || n != 4 || m[3] != 0 || m[7] != 0 || m[15] != 1 || m[2] != 0 || m[6] != 0 || lf_ff()) {
        lf_batch_flush(); lfb.fora++;
        shim_glUniformMatrix4fv(lfb.l_tr, 1, GL_FALSE, lfb.tr); shim_glUniformMatrix4fv(lfb.l_pr, 1, GL_FALSE, lfb.pr);
        shim_glUniform4f(lfb.l_sl, lfb.sl[0], lfb.sl[1], lfb.sl[2], lfb.sl[3]); shim_glUniform4f(lfb.l_co, lfb.co[0], lfb.co[1], lfb.co[2], lfb.co[3]);
        agg_glDrawArrays(mode, first, n); return;
    }
    if (!lfb_n) { GLuint fb = xx_gl.bound_draw_fbo; if (fb < 128) { xx_fbo_has_draw[fb] = 1; xx_invalidate_distort_alias_for_fbo(fb); } }
    struct lfb_inst *q = &lfb.q[lfb_n];
    q->m[0] = m[0]; q->m[1] = m[1]; q->m[2] = m[4]; q->m[3] = m[5]; q->t[0] = m[12]; q->t[1] = m[13]; q->t[2] = m[14]; q->t[3] = 0;
    memcpy(q->slice, lfb.sl, 16); memcpy(q->color, lfb.co, 16);
    if (++lfb_n >= LFB_MAX) lf_batch_flush();
}
static void lf_batch_frame(void) {
    static int st = -1; static uint64_t f; lf_batch_flush();
    if (st < 0) { const char *e = getenv("LF_BATCHSTAT"); st = e && *e == '1'; }
    if (st && ++f % 120 == 0) { printf("LF_BATCH sprites/q=%.0f lotes/q=%.1f fora/q=%.1f\n", lfb.draws / 120.0, lfb.lotes / 120.0, lfb.fora / 120.0); lfb.draws = lfb.lotes = lfb.fora = 0; }
}
/* Trampolim das demais funções: se há lote pendente, descarrega (preservando os argumentos) e segue para a função. */
__asm__(".text\n.align 4\nlf_batch_slow:\n stp x29,x30,[sp,#-224]!\n stp x0,x1,[sp,#16]\n stp x2,x3,[sp,#32]\n stp x4,x5,[sp,#48]\n stp x6,x7,[sp,#64]\n stp x8,x17,[sp,#80]\n"
        " stp q0,q1,[sp,#96]\n stp q2,q3,[sp,#128]\n stp q4,q5,[sp,#160]\n stp q6,q7,[sp,#192]\n bl lf_batch_flush\n"
        " ldp q0,q1,[sp,#96]\n ldp q2,q3,[sp,#128]\n ldp q4,q5,[sp,#160]\n ldp q6,q7,[sp,#192]\n ldp x0,x1,[sp,#16]\n ldp x2,x3,[sp,#32]\n ldp x4,x5,[sp,#48]\n ldp x6,x7,[sp,#64]\n ldp x8,x17,[sp,#80]\n ldp x29,x30,[sp],#224\n br x17\n");
extern char lf_batch_slow[];
static void (*lf_batch_wrap(const char *nome, void (*fn)(void)))(void) {
    static int v = -1; static uint32_t *p; static unsigned n;
    if (v < 0) { const char *e = getenv("LF_BATCH"); v = !(e && *e == '0') && xx_gl.fn_glBindVertexArray && xx_gl.fn_glGenVertexArrays && !xx_gl.disable_vao && xx_gl.es_major >= 3 && lfb_procs();
        if (v) { p = (uint32_t *)mmap(NULL, 3200 * 48, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (p == MAP_FAILED) v = 0; }
        lfb.on = v; printf("LF_BATCH trampolins=%d\n", v); }
    if (!v || !fn) return fn;
    static const struct { const char *n; void *f; } sp[] = {{"glUseProgram", lfb_UseProgram}, {"glUniformMatrix4fv", lfb_UniformMatrix4fv}, {"glUniform4f", lfb_Uniform4f}, {"glUniform1f", lfb_Uniform1f},
        {"glBindVertexArray", lfb_BindVertexArray}, {"glBindTexture", lfb_BindTexture}, {"glTexParameteri", lfb_TexParameteri}, {"glDrawArrays", lfb_DrawArrays}};
    for (unsigned i = 0; i < sizeof sp / sizeof *sp; i++) if (!strcmp(nome, sp[i].n)) return (void (*)(void))sp[i].f;
    if (n >= 3180) { printf("LF_BATCH sem trampolim %s\n", nome); return fn; }
    uint32_t *t = p + 12 * n++; uint64_t f = (uint64_t)(uintptr_t)fn, c = (uint64_t)(uintptr_t)&lfb_n, s = (uint64_t)(uintptr_t)lf_batch_slow;
    t[0] = 0x58000000U | 8 << 5 | 16;  /* ldr x16,[t+8]=&lfb_n (deslocamento 8 instruções) */
    t[1] = 0xb9400210U;                /* ldr w16,[x16] */
    t[2] = 0x58000000U | 4 << 5 | 17;  /* ldr x17,[t+6]=fn */
    t[3] = 0x35000050U;                /* cbnz w16,+2 */
    t[4] = 0xd61f0220U;                /* br x17 */
    memcpy(t + 6, &f, 8); memcpy(t + 8, &c, 8); memcpy(t + 10, &s, 8);
    /* t[5]: b para o bloco comum (ldr x16; br x16 -> lf_batch_slow) */
    {   static uint32_t *com; if (!com) { com = p + 12 * 3190; com[0] = 0x58000050U; com[1] = 0xd61f0200U; memcpy(com + 2, &s, 8); __builtin___clear_cache((char *)com, (char *)(com + 4)); }
        t[5] = 0x14000000U | ((uint32_t)(com - (t + 5)) & 0x3ffffffU); }
    __builtin___clear_cache((char *)t, (char *)(t + 12));
    return (void (*)(void))t;
}
#endif

/* UnMetal: emulação mínima de GL 1.x de função fixa sobre GLES 3 (o jogo desenha com prog=0).
 * Incluído no xx_gles.h antes do shim_glUseProgram (build.py). Cobre o que o jogo pede ao GPA
 * (glMatrixMode/LoadIdentity/Rotatef, glVertex/Color/TexCoordPointer, glEnable/DisableClientState, glTexEnvf/i,
 * glEnable(GL_TEXTURE_2D)) e alguns vizinhos baratos (Ortho, Translate, Scale, Push/Pop, LoadMatrix, Color4*, AlphaFunc).
 * Arrays do cliente vão para um VBO próprio a cada draw; VAO próprio para não sujar o cache de atributos do runtime.
 * UM_FF=0 desliga (volta ao comportamento antigo: draws com prog=0). UM_FF_LOG=1 registra estado dos primeiros draws. */
#ifndef UM_FF_H
#define UM_FF_H
#include <math.h>

#define UM_GL_MODELVIEW 0x1700
#define UM_GL_PROJECTION 0x1701
#define UM_GL_TEXTURE 0x1702
#define UM_GL_VERTEX_ARRAY 0x8074
#define UM_GL_COLOR_ARRAY 0x8076
#define UM_GL_TEXTURE_COORD_ARRAY 0x8078
#define UM_GL_TEXTURE_ENV_MODE 0x2200
#define UM_GL_ALPHA_TEST 0x0BC0
#define UM_GL_GREATER 0x0204

struct um_arr { int en, size; GLenum type; GLsizei stride; const void *ptr; };
static struct {
    int on, log, ready;
    float m[3][16][16]; int sp[3]; int mode;
    struct um_arr v, c, t;
    float col[4];
    int tex2d; GLenum env; float aref; int atest;
    GLuint prog, vbo, vao, ebo; GLint u_mvp, u_tm, u_mode, u_aref, u_tex;
    unsigned long long draws;
} um;

static void um_ident(float *m) { memset(m, 0, 64); m[0] = m[5] = m[10] = m[15] = 1.f; }
static float *um_top(void) { return um.m[um.mode][um.sp[um.mode]]; }
static void um_mul(float *a, const float *b) { /* a = a*b (coluna principal) */
    float r[16];
    for (int c = 0; c < 4; c++) for (int l = 0; l < 4; l++) {
        float s = 0; for (int k = 0; k < 4; k++) s += a[k * 4 + l] * b[c * 4 + k]; r[c * 4 + l] = s; }
    memcpy(a, r, 64);
}
static int um_init(void) {
    if (um.ready) return um.on;
    um.ready = 1;
    const char *e = getenv("UM_FF"); um.on = !e || atoi(e) != 0;
    e = getenv("UM_FF_LOG"); um.log = e ? atoi(e) : 0;
    for (int i = 0; i < 3; i++) um_ident(um.m[i][0]);
    um.col[0] = um.col[1] = um.col[2] = um.col[3] = 1.f;
    um.env = 0x2100; um.aref = -1.f;
    printf("UM_FF on=%d\n", um.on);
    return um.on;
}

/* ---- entradas do GPA ---- */
static void um_glMatrixMode(GLenum m) { um_init(); um.mode = m == UM_GL_PROJECTION ? 1 : m == UM_GL_TEXTURE ? 2 : 0; }
static void um_glLoadIdentity(void) { um_init(); um_ident(um_top()); }
static void um_glLoadMatrixf(const float *m) { um_init(); memcpy(um_top(), m, 64); }
static void um_glMultMatrixf(const float *m) { um_init(); um_mul(um_top(), m); }
static void um_glPushMatrix(void) { um_init(); int *p = &um.sp[um.mode]; if (*p < 15) { memcpy(um.m[um.mode][*p + 1], um.m[um.mode][*p], 64); (*p)++; } }
static void um_glPopMatrix(void) { um_init(); if (um.sp[um.mode] > 0) um.sp[um.mode]--; }
static void um_glRotatef(float a, float x, float y, float z) {
    um_init();
    float l = sqrtf(x * x + y * y + z * z); if (l == 0) return; x /= l; y /= l; z /= l;
    float r = a * 3.14159265358979f / 180.f, c = cosf(r), s = sinf(r), ic = 1 - c;
    float m[16] = { x*x*ic + c, y*x*ic + z*s, x*z*ic - y*s, 0,
                    x*y*ic - z*s, y*y*ic + c, y*z*ic + x*s, 0,
                    x*z*ic + y*s, y*z*ic - x*s, z*z*ic + c, 0, 0, 0, 0, 1 };
    um_mul(um_top(), m);
}
static void um_glTranslatef(float x, float y, float z) { um_init(); float m[16]; um_ident(m); m[12] = x; m[13] = y; m[14] = z; um_mul(um_top(), m); }
static void um_glScalef(float x, float y, float z) { um_init(); float m[16]; um_ident(m); m[0] = x; m[5] = y; m[10] = z; um_mul(um_top(), m); }
static void um_glOrthof(float l, float r, float b, float t, float n, float f) {
    um_init(); float m[16]; um_ident(m);
    m[0] = 2 / (r - l); m[5] = 2 / (t - b); m[10] = -2 / (f - n);
    m[12] = -(r + l) / (r - l); m[13] = -(t + b) / (t - b); m[14] = -(f + n) / (f - n);
    um_mul(um_top(), m);
}
static void um_glOrtho(double l, double r, double b, double t, double n, double f) { um_glOrthof(l, r, b, t, n, f); }
static void um_glColor4f(float r, float g, float b, float a) { um.col[0] = r; um.col[1] = g; um.col[2] = b; um.col[3] = a; }
static void um_glColor4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a) { um_glColor4f(r / 255.f, g / 255.f, b / 255.f, a / 255.f); }
static void um_set_arr(struct um_arr *a, GLint size, GLenum type, GLsizei stride, const void *p) { um_init(); a->size = size; a->type = type; a->stride = stride; a->ptr = p; }
static void um_glVertexPointer(GLint s, GLenum t, GLsizei st, const void *p) { um_set_arr(&um.v, s, t, st, p); }
static void um_glColorPointer(GLint s, GLenum t, GLsizei st, const void *p) { um_set_arr(&um.c, s, t, st, p); }
static void um_glTexCoordPointer(GLint s, GLenum t, GLsizei st, const void *p) { um_set_arr(&um.t, s, t, st, p); }
static struct um_arr *um_arr_of(GLenum cap) {
    return cap == UM_GL_VERTEX_ARRAY ? &um.v : cap == UM_GL_COLOR_ARRAY ? &um.c : cap == UM_GL_TEXTURE_COORD_ARRAY ? &um.t : NULL;
}
static void um_glEnableClientState(GLenum cap) { um_init(); struct um_arr *a = um_arr_of(cap); if (a) a->en = 1; }
static void um_glDisableClientState(GLenum cap) { um_init(); struct um_arr *a = um_arr_of(cap); if (a) a->en = 0; }
static void um_texenv(GLenum target, GLenum pname, GLenum v) {
    um_init();
    static int n;
    if (n < 24) { n++; printf("UM_FF_TEXENV target=0x%x pname=0x%x v=0x%x\n", target, pname, v); }
    if (pname == UM_GL_TEXTURE_ENV_MODE) um.env = v;
}
static void um_glTexEnvi(GLenum t, GLenum p, GLint v) { um_texenv(t, p, (GLenum)v); }
static void um_glTexEnvf(GLenum t, GLenum p, GLfloat v) { um_texenv(t, p, (GLenum)v); }
static void um_glAlphaFunc(GLenum f, GLfloat ref) {
    static int n; if (n < 8) { n++; printf("UM_FF_ALPHAFUNC f=0x%x ref=%.3f\n", f, ref); }
    um.aref = ref;
}

/* glEnable/glDisable: estados que não existem no GLES. Devolve 1 se consumiu. */
static int um_ff_cap(GLenum cap, int on) {
    if (!um_init()) return 0;
    if (cap == GL_TEXTURE_2D) { um.tex2d = on; return 1; }
    if (cap == UM_GL_ALPHA_TEST) { um.atest = on; return 1; }
    if (cap == 0x0B50 /* LIGHTING */ || cap == 0x0B60 /* FOG */ || cap == 0x0BA1 /* NORMALIZE */ ||
        cap == 0x803A /* RESCALE_NORMAL */ || cap == 0x0B10 /* POINT_SMOOTH */ || cap == 0x0B20 /* LINE_SMOOTH */) return 1;
    return 0;
}

static void *um_ff_gpa(const char *n) {
    static const struct { const char *n; void *f; } t[] = {
        {"glMatrixMode", (void *)um_glMatrixMode}, {"glLoadIdentity", (void *)um_glLoadIdentity},
        {"glLoadMatrixf", (void *)um_glLoadMatrixf}, {"glMultMatrixf", (void *)um_glMultMatrixf},
        {"glPushMatrix", (void *)um_glPushMatrix}, {"glPopMatrix", (void *)um_glPopMatrix},
        {"glRotatef", (void *)um_glRotatef}, {"glTranslatef", (void *)um_glTranslatef}, {"glScalef", (void *)um_glScalef},
        {"glOrtho", (void *)um_glOrtho}, {"glOrthof", (void *)um_glOrthof},
        {"glColor4f", (void *)um_glColor4f}, {"glColor4ub", (void *)um_glColor4ub},
        {"glVertexPointer", (void *)um_glVertexPointer}, {"glColorPointer", (void *)um_glColorPointer},
        {"glTexCoordPointer", (void *)um_glTexCoordPointer},
        {"glEnableClientState", (void *)um_glEnableClientState}, {"glDisableClientState", (void *)um_glDisableClientState},
        {"glTexEnvi", (void *)um_glTexEnvi}, {"glTexEnvf", (void *)um_glTexEnvf}, {"glAlphaFunc", (void *)um_glAlphaFunc},
    };
    if (!um_init()) return NULL;
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcmp(n, t[i].n)) return t[i].f;
    return NULL;
}

static const char um_vs[] =
    "attribute vec4 a_pos; attribute vec4 a_col; attribute vec4 a_tc;\n"
    "uniform mat4 u_mvp; uniform mat4 u_tm; varying vec4 v_col; varying vec2 v_tc;\n"
    "void main() { gl_Position = u_mvp * a_pos; v_col = a_col; v_tc = (u_tm * a_tc).xy; }\n";
static const char um_fs[] =
    "precision mediump float; uniform sampler2D u_tex; uniform int u_mode; uniform float u_aref;\n"
    "varying vec4 v_col; varying vec2 v_tc;\n"
    "void main() { vec4 c = v_col;\n"
    "  if (u_mode != 0) { vec4 t = texture2D(u_tex, v_tc);\n"
    "    if (u_mode == 1) c = c * t; else if (u_mode == 2) c = t;\n"
    "    else if (u_mode == 3) c = vec4(mix(c.rgb, t.rgb, t.a), c.a);\n"
    "    else c = vec4(min(c.rgb + t.rgb, 1.0), c.a * t.a); }\n"
    "  if (u_aref >= 0.0 && c.a <= u_aref) discard;\n"
    "  gl_FragColor = c; }\n";

static GLuint um_sh(GLenum ty, const char *src) {
    GLuint s = glCreateShader(ty); glShaderSource(s, 1, &src, NULL); glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[512]; glGetShaderInfoLog(s, sizeof log, NULL, log); printf("UM_FF_SHADER_ERR %s\n", log); }
    return s;
}
static int um_setup(void) {
    if (um.prog) return 1;
    if (!xx_gl.fn_glBindVertexArray || !xx_gl.fn_glGenVertexArrays) { printf("UM_FF sem VAO\n"); um.on = 0; return 0; }
    GLuint p = glCreateProgram();
    glAttachShader(p, um_sh(GL_VERTEX_SHADER, um_vs)); glAttachShader(p, um_sh(GL_FRAGMENT_SHADER, um_fs));
    glBindAttribLocation(p, 0, "a_pos"); glBindAttribLocation(p, 1, "a_col"); glBindAttribLocation(p, 2, "a_tc");
    glLinkProgram(p);
    GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[512]; glGetProgramInfoLog(p, sizeof log, NULL, log); printf("UM_FF_LINK_ERR %s\n", log); um.on = 0; return 0; }
    um.u_mvp = glGetUniformLocation(p, "u_mvp"); um.u_tm = glGetUniformLocation(p, "u_tm");
    um.u_mode = glGetUniformLocation(p, "u_mode"); um.u_aref = glGetUniformLocation(p, "u_aref");
    um.u_tex = glGetUniformLocation(p, "u_tex");
    glUseProgram(p); glUniform1i(um.u_tex, 0); glUseProgram(xx_hw_prog);
    glGenBuffers(1, &um.vbo); xx_gl.fn_glGenVertexArrays(1, &um.vao);
    /* GL_QUADS/GL_POLYGON não existem no GLES: EBO fixo (preso ao VAO próprio) com 2 triângulos por quad. */
    xx_gl.fn_glBindVertexArray(um.vao);
    glGenBuffers(1, &um.ebo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, um.ebo);
    { enum { NQ = 16384 }; static GLushort ix[NQ * 6];
      for (int q = 0; q < NQ; q++) { GLushort b = (GLushort)(q * 4); GLushort *o = ix + q * 6;
          o[0] = b; o[1] = b + 1; o[2] = b + 2; o[3] = b; o[4] = b + 2; o[5] = b + 3; }
      glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof ix, ix, GL_STATIC_DRAW); }
    xx_gl.fn_glBindVertexArray(0);
    um.prog = p;
    printf("UM_FF prog=%u vbo=%u vao=%u\n", p, um.vbo, um.vao);
    return 1;
}
static int um_tsize(GLenum t) {
    switch (t) { case GL_BYTE: case GL_UNSIGNED_BYTE: return 1; case GL_SHORT: case GL_UNSIGNED_SHORT: return 2;
                 case GL_FLOAT: case GL_INT: case GL_UNSIGNED_INT: case GL_FIXED: return 4; default: return 0; }
}

/* Chamado no shim_glDrawArrays quando nenhum programa do jogo está ativo. Devolve 1 se desenhou. */
static int um_ff_draw_arrays(GLenum mode, GLint first, GLsizei count) {
    if (xx_cur_prog != 0 || !um_init() || count <= 0) return 0;
    if (!um.v.en || !um.v.ptr) return 0;
    if (!um_setup()) return 0;
    struct um_arr *arrs[3] = { &um.v, &um.c, &um.t };
    size_t off[3] = {0}, total = 0;
    int use[3];
    for (int i = 0; i < 3; i++) {
        struct um_arr *a = arrs[i];
        int ts = um_tsize(a->type);
        use[i] = a->en && a->ptr && ts && a->size >= 1 && a->size <= 4;
        if (a->en && !use[i]) { static int n; if (n < 8) { n++; printf("UM_FF_ARR_SKIP i=%d size=%d type=0x%x\n", i, a->size, a->type); } }
        if (!use[i]) continue;
        size_t es = (size_t)a->size * ts, st = a->stride ? (size_t)a->stride : es;
        off[i] = total;
        total += ((size_t)(first + count - 1) * st + es + 15) & ~(size_t)15;
    }
    if (!use[0]) return 0;
    GLint prev_vao = 0; glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prev_vao);
    xx_gl.fn_glBindVertexArray(um.vao);
    glBindBuffer(GL_ARRAY_BUFFER, um.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)total, NULL, GL_STREAM_DRAW);
    for (int i = 0; i < 3; i++) {
        if (!use[i]) { if (i) glDisableVertexAttribArray(i); continue; }
        struct um_arr *a = arrs[i];
        size_t es = (size_t)a->size * um_tsize(a->type), st = a->stride ? (size_t)a->stride : es;
        size_t len = (size_t)(first + count - 1) * st + es;
        glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)off[i], (GLsizeiptr)len, a->ptr);
        GLboolean norm = (i == 1 && a->type != GL_FLOAT) ? GL_TRUE : GL_FALSE;
        if (a->type == GL_FIXED) norm = GL_FALSE;
        glVertexAttribPointer(i, a->size, a->type, norm, (GLsizei)st, (const void *)(uintptr_t)off[i]);
        glEnableVertexAttribArray(i);
    }
    if (!use[1]) glVertexAttrib4f(1, um.col[0], um.col[1], um.col[2], um.col[3]);
    if (!use[2]) glVertexAttrib4f(2, 0, 0, 0, 1);
    float mvp[16]; memcpy(mvp, um.m[1][um.sp[1]], 64); um_mul(mvp, um.m[0][um.sp[0]]);
    int tm = 0;
    if (um.tex2d) {
        switch (um.env) { case 0x2100: tm = 1; break; case 0x1E01: tm = 2; break; case 0x2101: tm = 3; break;
                          case 0x0104: tm = 4; break; default: tm = 1; }
    }
    glUseProgram(um.prog);
    glUniformMatrix4fv(um.u_mvp, 1, GL_FALSE, mvp);
    glUniformMatrix4fv(um.u_tm, 1, GL_FALSE, um.m[2][um.sp[2]]);
    glUniform1i(um.u_mode, tm);
    glUniform1f(um.u_aref, um.atest ? um.aref : -1.f);
    if (um.log && um.draws < (unsigned long long)um.log) {
        const float *v = um.v.ptr; /* só para leitura do log quando float */
        printf("UM_FF_DRAW n=%llu mode=0x%x first=%d cnt=%d v=%d/0x%x/%d c=%d/%d/0x%x t=%d/%d/0x%x tex2d=%d env=0x%x tex0=%u fbo=%u p0=%.3f,%.3f\n",
               um.draws, mode, first, count, um.v.size, um.v.type, um.v.stride, use[1], um.c.size, um.c.type,
               use[2], um.t.size, um.t.type, um.tex2d, um.env, xx_unit_tex2d[0], xx_gl.bound_draw_fbo,
               um.v.type == GL_FLOAT ? v[0] : 0.f, um.v.type == GL_FLOAT ? v[1] : 0.f);
        printf("UM_FF_MVP %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f\n", mvp[0], mvp[4], mvp[8], mvp[12], mvp[1], mvp[5], mvp[9], mvp[13]);
    }
    um.draws++;
    if (mode == 0x7 /* QUADS */) {
        if (first % 4 == 0 && first + count <= 65536) glDrawElements(GL_TRIANGLES, count / 4 * 6, GL_UNSIGNED_SHORT, (const void *)(uintptr_t)(first / 4 * 12));
        else { static int n; if (n < 4) { n++; printf("UM_FF_QUADS_SKIP first=%d cnt=%d\n", first, count); } }
    } else glDrawArrays(mode == 0x8 /* QUAD_STRIP */ ? GL_TRIANGLE_STRIP : mode == 0x9 /* POLYGON */ ? GL_TRIANGLE_FAN : mode, first, count);
    glUseProgram(xx_hw_prog);
    glBindBuffer(GL_ARRAY_BUFFER, xx_hw_abuf <= XX_VBUF_BASE ? xx_hw_abuf : 0);
    xx_gl.fn_glBindVertexArray((GLuint)prev_vao);
    return 1;
}
#endif

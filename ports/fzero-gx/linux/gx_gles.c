/* Renderizador Linux (SDL2 + OpenGL ES 3.2) no lugar do gx_dk.c do FZeroGX-nx (Thaolia, MIT).
 * Tradução do backend deko3d: mesma interface (gx_dk.h), mesmos ubershaders XF/TEV/cópia do projeto
 * (src/platform/gx/shaders + gx_*_core.inc), adaptados em tempo de execução para GLSL ES 3.20.
 *
 * Orientação: o EFB é um FBO com a linha 0 = topo da imagem GX, como no deko3d (o vertex shader nega y),
 * então viewport/scissor/cópias usam as coordenadas GX direto; só a cópia para a tela inverte.
 * Profundidade: o shader escreve z = 2*(z+w) - w (NDC GL -1..1 equivale ao 0..1 do deko3d).
 * Sem os pacotes de shaders especializados: tudo pelo ubershader (correto, mais lento). */
#define _GNU_SOURCE
#include <GLES3/gl32.h>
#include <SDL2/SDL.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "gx_addr.h"
#include "gx_copy.h"
#include "gx_dk.h"
#include "gx_texture.h"

#define XF_UBO_SIZE 3328u
#define TEV_UBO_SIZE 512u
#define MAX_TEX 1500
#define MAX_COPY 256
#define TEX_BUCKETS 1024

typedef struct tex_entry {
    uint32_t address, tlut_address, lod_key, src_bytes;
    uint16_t width, height;
    uint8_t format, tlut_format, sampler_key, levels;
    uint64_t hash;
    unsigned epoch, frame;
    GLuint tex;
    int next; /* cadeia do balde, -1 fim */
} tex_entry;

typedef struct copy_img {
    GLuint tex, fbo;
} copy_img;

static struct {
    fzgx_dk_config cfg;
    int scale, efb_w, efb_h, wide;
    GLuint prog, zprog, copy_prog;
    GLuint vao, vbo, ibo, ubo;
    GLint ubo_align;
    GLuint efb_fbo, efb_color, efb_depth;
    GLuint white;
    tex_entry tex[MAX_TEX];
    int ntex;
    int bucket[TEX_BUCKETS];
    unsigned tex_epoch, cur_frame, tex_resets;
    copy_img copy[MAX_COPY];
    fzgx_copy_key copy_key[MAX_COPY];
    unsigned ncopy, copy_resets;
    GLuint samplers[1024];
    uint32_t sampler_keys[1024];
    uint8_t *scratch, *snap, *ubuf;
    size_t scratch_cap, snap_cap, ubuf_cap;
    unsigned capture_every, captures;
    char capture_dir[256];
    long pagesz;
} g;

static SDL_Thread *g_thread;
static atomic_uint g_frames;
static atomic_bool g_quit;
static atomic_int g_wide = -1;
static atomic_bool g_capture_req;
static char g_capture_req_path[512];
SDL_Window *fzlinux_window;

bool fzlinux_quit_requested(void) { return atomic_load(&g_quit); }
void fzlinux_request_quit(void) { atomic_store(&g_quit, true); }

#define LOG(...) do { if (g.cfg.log) g.cfg.log(__VA_ARGS__); } while (0)

/* ---------- shaders ---------- */

static char *read_file(const char *dir, const char *name)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { LOG("gles: sem %s", path); return NULL; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *s = malloc((size_t)n + 1);
    if (fread(s, 1, (size_t)n, f) != (size_t)n) n = 0;
    s[n] = 0;
    fclose(f);
    return s;
}

static char *replace_all(char *s, const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b), n = 0;
    for (char *p = strstr(s, a); p; p = strstr(p + la, a)) n++;
    if (!n) return s;
    char *out = malloc(strlen(s) + n * (lb > la ? lb - la : 0) + 1), *o = out, *p = s, *q;
    while ((q = strstr(p, a))) {
        memcpy(o, p, (size_t)(q - p)); o += q - p;
        memcpy(o, b, lb); o += lb;
        p = q + la;
    }
    strcpy(o, p);
    free(s);
    return out;
}

/* tira "layout(location = N) " das linhas de varyings ("out " no vertex, "in " no fragment) */
static char *strip_varying_locations(char *s, const char *kw)
{
    char *out = malloc(strlen(s) + 1), *o = out;
    const char *pfx = "layout(location = ";
    for (char *line = s; *line;) {
        char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line + 1) : strlen(line);
        if (!strncmp(line, pfx, strlen(pfx))) {
            char *close = strstr(line, ") ");
            if (close && close < line + len && !strncmp(close + 2, kw, strlen(kw))) {
                size_t skip = (size_t)(close + 2 - line);
                memcpy(o, line + skip, len - skip); o += len - skip;
                line += len;
                continue;
            }
        }
        memcpy(o, line, len); o += len;
        line += len;
    }
    *o = 0;
    free(s);
    return out;
}

static char *assemble(const char *dir, const char *pre, const char *core, const char *main_, const char *defines)
{
    char *a = read_file(dir, pre), *b = read_file(dir, core), *c = read_file(dir, main_);
    if (!a || !b || !c) { free(a); free(b); free(c); return NULL; }
    size_t n = strlen(a) + strlen(b) + strlen(c) + 16;
    char *s = malloc(n);
    snprintf(s, n, "%s\n%s\n%s\n", a, b, c);
    free(a); free(b); free(c);
    char head[512];
    snprintf(head, sizeof head,
             "#version 320 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n%s", defines);
    return replace_all(s, "#version 460\n", head);
}

static GLuint compile(GLenum type, const char *src, const char *name)
{
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, NULL);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        static char log[8192];
        glGetShaderInfoLog(sh, sizeof log, NULL, log);
        LOG("gles: shader %s não compila:\n%.3000s", name, log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint link_prog(GLuint vs, GLuint fs, const char *name)
{
    if (!vs || !fs) return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        static char log[4096];
        glGetProgramInfoLog(p, sizeof log, NULL, log);
        LOG("gles: programa %s não liga: %.2000s", name, log);
        return 0;
    }
    return p;
}

static void dump(const char *name, const char *s)
{
    if (!getenv("FZ_DUMP_SHADERS")) return;
    FILE *f = fopen(name, "w");
    if (f) { fputs(s, f); fclose(f); }
}

static int build_shaders(void)
{
    const char *dir = getenv("FZ_SHADERS") ? getenv("FZ_SHADERS") : "shaders";
    const char *tev_old = "layout(std140, binding = 0) uniform TevUniforms";
    const char *tev_new = "layout(std140, binding = 1) uniform TevUniforms";
    char *xf = assemble(dir, "xf_pre.glsl", "gx_xf_core.inc", "xf_main.glsl", "");
    char *tev = assemble(dir, "tev_pre.glsl", "gx_tev_core.inc", "tev_main.glsl", "");
    char *ztev = assemble(dir, "tev_pre.glsl", "gx_tev_core.inc", "tev_main.glsl", "#define TEV_ZTEX 1\n");
    char *cpf = assemble(dir, "copy_pre.glsl", "gx_copy_core.inc", "copy_main.glsl", "");
    char *cpv = read_file(dir, "copy.vert");
    if (!xf || !tev || !ztev || !cpf || !cpv) return -1;
    xf = strip_varying_locations(xf, "out ");
    xf = replace_all(xf, "gl_Position = vec4(xo_px * hscale, xo_py, zc, xo_pw);",
                     "gl_Position = vec4(xo_px * hscale, -xo_py, 2.0 * zc - xo_pw, xo_pw);");
    if (getenv("FZ_XFCOLOR")) { /* diagnóstico: cor = posição de clip do XF real; posição = atributo */
        xf = replace_all(xf, "gl_Position = vec4(xo_px * hscale, -xo_py, 2.0 * zc - xo_pw, xo_pw);",
                         "vec4 xp = vec4(xo_px * hscale, xo_py, zc, xo_pw); gl_Position = vec4(a_pos.x / 320.0 - 1.0, -(1.0 - a_pos.y / 240.0), 0.0, 1.0);");
        xf = replace_all(xf, "v_color0 = vec4(xo_c0r, xo_c0g, xo_c0b, xo_c0a);",
                         "v_color0 = vec4(clamp(vec3(xp.xy / (xp.w == 0.0 ? 1e-6 : xp.w) * 0.5 + 0.5, xp.w > 0.0 ? 1.0 : 0.0), 0.0, 1.0), 1.0); if (isnan(xp.x) || isnan(xp.w)) v_color0 = vec4(1.0, 0.0, 1.0, 1.0);");
        tev = replace_all(tev, "if (tev_run() == 0) discard;", "tev_run();");
        tev = replace_all(tev, "o_color = vec4(tev_o0, tev_o1, tev_o2, tev_o3) / 255.0;", "o_color = v_color0;");
    }
    if (getenv("FZ_ZNUDGE")) /* diagnóstico: tira o z de cima dos planos de corte */
        xf = replace_all(xf, "2.0 * zc - xo_pw, xo_pw);", "(2.0 * zc - xo_pw) * 0.999, xo_pw);");
    tev = replace_all(strip_varying_locations(tev, "in "), tev_old, tev_new);
    ztev = replace_all(strip_varying_locations(ztev, "in "), tev_old, tev_new);
    if (getenv("FZ_RED")) { /* diagnóstico: geometria sem TEV */
        tev = replace_all(tev, "if (tev_run() == 0) discard;", "tev_run();");
        tev = replace_all(tev, "o_color = vec4(tev_o0, tev_o1, tev_o2, tev_o3) / 255.0;", "o_color = vec4(1.0, 0.0, 0.0, 1.0);");
    }
    cpv = replace_all(cpv, "#version 460\n", "#version 320 es\nprecision highp float;\n");
    if (getenv("FZ_DBGVERT")) { /* diagnóstico: posição do atributo como pixel do EFB 640x480, sem XF */
        free(xf);
        xf = strdup("#version 320 es\nprecision highp float;\nlayout(location = 0) in vec3 a_pos;\nout vec4 v_color0; out vec4 v_color1; out vec3 v_tex[8];\n"
                    "void main() { gl_Position = vec4(a_pos.x / 320.0 - 1.0, -(1.0 - a_pos.y / 240.0), 0.0, 1.0);"
                    " v_color0 = vec4(1.0); v_color1 = vec4(1.0); for (int i = 0; i < 8; i++) v_tex[i] = vec3(0.0); gl_PointSize = 1.0; }\n");
    }
    dump("xf.vert.es", xf);
    dump("tev.frag.es", tev);
    dump("copy.frag.es", cpf);
    GLuint vs = compile(GL_VERTEX_SHADER, xf, "xf.vert");
    GLuint fs = compile(GL_FRAGMENT_SHADER, tev, "tev.frag");
    GLuint zfs = compile(GL_FRAGMENT_SHADER, ztev, "tev_z.frag");
    GLuint cvs = compile(GL_VERTEX_SHADER, cpv, "copy.vert");
    GLuint cfs = compile(GL_FRAGMENT_SHADER, cpf, "copy.frag");
    free(xf); free(tev); free(ztev); free(cpf); free(cpv);
    g.prog = link_prog(vs, fs, "xf+tev");
    g.zprog = link_prog(vs, zfs, "xf+tev_z");
    g.copy_prog = link_prog(cvs, cfs, "copy");
    if (!g.prog || !g.zprog || !g.copy_prog) return -1;
    LOG("gles: ubershaders XF/TEV/cópia compilados (GLSL ES 3.20)");
    return 0;
}

/* ---------- recursos ---------- */

static void make_efb(void)
{
    glGenTextures(1, &g.efb_color);
    glBindTexture(GL_TEXTURE_2D, g.efb_color);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, g.efb_w, g.efb_h);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenTextures(1, &g.efb_depth);
    glBindTexture(GL_TEXTURE_2D, g.efb_depth);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH24_STENCIL8, g.efb_w, g.efb_h);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenFramebuffers(1, &g.efb_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g.efb_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.efb_color, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, g.efb_depth, 0);
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) LOG("gles: EFB incompleto 0x%x", st);
    glClearColor(0, 0, 0, 1);
    glClearDepthf(1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

static void setup_vertex_layout(void)
{
    glGenVertexArrays(1, &g.vao);
    glBindVertexArray(g.vao);
    glGenBuffers(1, &g.vbo);
    glGenBuffers(1, &g.ibo);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    const GLsizei st = sizeof(fzgx_xf_vertex);
#define OFF(n) ((const void *)(uintptr_t)(n))
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, OFF(offsetof(fzgx_xf_vertex, pos)));
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, st, OFF(offsetof(fzgx_xf_vertex, nrm)));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, st, OFF(offsetof(fzgx_xf_vertex, clr)));
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, st, OFF(offsetof(fzgx_xf_vertex, clr) + 4));
    for (int t = 0; t < 8; t++) {
        glEnableVertexAttribArray(4 + t);
        glVertexAttribPointer(4 + t, 2, GL_FLOAT, GL_FALSE, st, OFF(offsetof(fzgx_xf_vertex, tex) + 8 * t));
    }
    glEnableVertexAttribArray(12); glVertexAttribIPointer(12, 3, GL_UNSIGNED_INT, st, OFF(offsetof(fzgx_xf_vertex, idx)));
    glEnableVertexAttribArray(13); glVertexAttribPointer(13, 3, GL_FLOAT, GL_FALSE, st, OFF(offsetof(fzgx_xf_vertex, bnm)));
    glEnableVertexAttribArray(14); glVertexAttribPointer(14, 3, GL_FLOAT, GL_FALSE, st, OFF(offsetof(fzgx_xf_vertex, tan)));
#undef OFF
    glGenBuffers(1, &g.ubo);
    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &g.ubo_align);
    if (g.ubo_align < 16) g.ubo_align = 256;
}

static void make_white(void)
{
    static const uint8_t px[4] = {255, 255, 255, 255};
    glGenTextures(1, &g.white);
    glBindTexture(GL_TEXTURE_2D, g.white);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

/* ---------- amostradores (chave do gx_dk.c: bits 0-5 wrap/filtro, 6-7 mip) ---------- */

static GLuint sampler_for(uint8_t key, uint32_t lod, unsigned levels)
{
    unsigned mip = levels > 1 ? key >> 6 : 0;
    uint32_t id = (uint32_t)(mip ? key : (key & 0x3Fu)) | (mip ? ((lod & 0x00FFFF00u) | ((levels & 15u) << 24)) : 0);
    unsigned h = (id * 2654435761u) >> 22;
    for (unsigned i = 0; i < 1024; i++) {
        unsigned k = (h + i) & 1023u;
        if (g.samplers[k] && g.sampler_keys[k] == id) return g.samplers[k];
        if (g.samplers[k]) continue;
        static const GLint wraps[4] = {GL_CLAMP_TO_EDGE, GL_REPEAT, GL_MIRRORED_REPEAT, GL_REPEAT};
        GLuint s;
        glGenSamplers(1, &s);
        glSamplerParameteri(s, GL_TEXTURE_WRAP_S, wraps[key & 3]);
        glSamplerParameteri(s, GL_TEXTURE_WRAP_T, wraps[(key >> 2) & 3]);
        glSamplerParameteri(s, GL_TEXTURE_MAG_FILTER, (key >> 4) & 1 ? GL_LINEAR : GL_NEAREST);
        bool minlin = (key >> 5) & 1;
        GLint minf = !mip ? (minlin ? GL_LINEAR : GL_NEAREST)
                     : mip == 1 ? (minlin ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST)
                                : (minlin ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR);
        glSamplerParameteri(s, GL_TEXTURE_MIN_FILTER, minf);
        if (mip) {
            float top = (float)((lod >> 16) & 0xFFu) / 16.0f, last = (float)(levels - 1);
            glSamplerParameterf(s, GL_TEXTURE_MIN_LOD, (float)((lod >> 8) & 0xFFu) / 16.0f);
            glSamplerParameterf(s, GL_TEXTURE_MAX_LOD, top < last ? top : last);
            /* GLES não tem LOD bias no amostrador: ignorado (o deko3d aplicava lod_bias/32) */
        }
        g.samplers[k] = s;
        g.sampler_keys[k] = id;
        return s;
    }
    return 0;
}

static uint8_t sampler_key(const fzgx_fr_texture *t)
{
    unsigned mip = t->levels > 1 ? t->min_filter & 3u : 0;
    return (uint8_t)(t->wrap_s | t->wrap_t << 2 | t->mag_linear << 4 | (t->min_filter >= 4) << 5 | mip << 6);
}

static uint32_t lod_key_of(const fzgx_fr_texture *t)
{
    return (uint32_t)t->levels | (uint32_t)t->min_lod << 8 | (uint32_t)t->max_lod << 16 | (uint32_t)(uint8_t)t->lod_bias << 24;
}

/* ---------- texturas ---------- */

/* só lê memória mapeada: endereço meio escrito pode declarar tamanho que o heap não tem */
static int readable(const uint8_t *p, size_t size)
{
    if (!p || !size) return 0;
    uintptr_t a = (uintptr_t)p & ~(uintptr_t)(g.pagesz - 1), end = (uintptr_t)p + size;
    for (; a < end; a += (uintptr_t)g.pagesz)
        if (msync((void *)a, (size_t)g.pagesz, MS_ASYNC) != 0 && errno == ENOMEM) return 0;
    return 1;
}

static const uint8_t *resolve_readable(uint32_t address, size_t size)
{
    if (!size) return NULL;
    const uint8_t *p = g.cfg.resolve ? g.cfg.resolve(g.cfg.user, address, (uint32_t)size)
                                     : fzgx_gx_addr_resolve(NULL, address, (uint32_t)size);
    return p && readable(p, size) ? p : NULL;
}

static void reset_textures(void)
{
    for (int i = 0; i < g.ntex; i++)
        if (g.tex[i].tex) glDeleteTextures(1, &g.tex[i].tex);
    memset(g.tex, 0, sizeof g.tex);
    g.ntex = 0;
    for (int i = 0; i < TEX_BUCKETS; i++) g.bucket[i] = -1;
    if (g.tex_resets++ < 20) LOG("gles: texturas decodificadas descartadas (reset %u)", g.tex_resets);
}

static unsigned bucket_of(const fzgx_fr_texture *t, uint8_t key)
{
    uint64_t h = ((uint64_t)t->address << 32 | t->tlut_address) * 0x9E3779B97F4A7C15ull;
    h ^= ((uint64_t)t->width << 40 | (uint64_t)t->height << 24 | (uint64_t)t->format << 16 |
          (uint64_t)t->tlut_format << 8 | key) * 0xC2B2AE3D27D4EB4Full;
    return (unsigned)((h ^ h >> 29) * 0xFF51AFD7ED558CCDull >> 40) & (TEX_BUCKETS - 1);
}

static void *grow(uint8_t **buf, size_t *cap, size_t n)
{
    if (n > *cap) {
        uint8_t *p = realloc(*buf, n);
        if (!p) return NULL;
        *buf = p;
        *cap = n;
    }
    return *buf;
}

/* textura e amostrador de um mapa; 0 = branco */
static GLuint texture_for(const fzgx_fr_texture *t, GLuint *sampler)
{
    const uint8_t key = sampler_key(t);
    const uint32_t lod = lod_key_of(t);
    int ci = fzgx_copy_pick(g.copy_key, g.ncopy, t->address, t->width, t->height);
    if (ci >= 0) {
        *sampler = sampler_for(key & 0x3Fu, 0, 1);
        return g.copy[ci].tex;
    }
    const size_t chain = fzgx_tex_chain_size(t->format, t->width, t->height, t->levels);
    const size_t tlut_size = (size_t)t->tlut_entries * 2u;
    const int indexed = t->format == FZGX_TF_C4 || t->format == FZGX_TF_C8 || t->format == FZGX_TF_C14X2;
    const unsigned b = bucket_of(t, key);
    int stale = -1;
    for (int i = g.bucket[b]; i >= 0; i = g.tex[i].next) {
        tex_entry *e = &g.tex[i];
        if (e->address != t->address || e->width != t->width || e->height != t->height || e->format != t->format ||
            e->tlut_address != t->tlut_address || e->tlut_format != t->tlut_format || e->sampler_key != key || e->lod_key != lod)
            continue;
        if (e->epoch != g.tex_epoch) {
            const uint8_t *seen = resolve_readable(t->address, e->src_bytes);
            const uint8_t *seen_tlut = indexed ? resolve_readable(t->tlut_address, tlut_size) : NULL;
            uint64_t now = seen ? fzgx_tex_hash(seen, e->src_bytes, seen_tlut, tlut_size) : 0;
            if (!seen || now != e->hash) {
                if (stale < 0 && e->frame != g.cur_frame) stale = i;
                else e->address = 0;
                continue;
            }
            e->epoch = g.tex_epoch;
        }
        e->frame = g.cur_frame;
        *sampler = sampler_for(key, lod, e->levels);
        return e->tex;
    }
    unsigned levels = t->levels;
    size_t src_bytes = chain;
    const uint8_t *src = chain ? resolve_readable(t->address, chain) : NULL;
    if (!src && levels > 1) {
        levels = 1;
        src_bytes = fzgx_tex_size(t->format, t->width, t->height);
        src = resolve_readable(t->address, src_bytes);
    }
    const uint8_t *tlut = indexed ? resolve_readable(t->tlut_address, tlut_size) : NULL;
    if (!src) return 0;
    size_t pal_at = (src_bytes + 15u) & ~(size_t)15u;
    if (!grow(&g.snap, &g.snap_cap, pal_at + (tlut ? tlut_size : 0))) return 0;
    memcpy(g.snap, src, src_bytes);
    src = g.snap;
    if (tlut) {
        memcpy(g.snap + pal_at, tlut, tlut_size);
        tlut = g.snap + pal_at;
    }
    if (!grow(&g.scratch, &g.scratch_cap, (size_t)t->width * t->height * 4)) return 0;

    int id;
    if (stale >= 0) {
        id = stale;
        glDeleteTextures(1, &g.tex[id].tex);
        g.tex[id].tex = 0;
    } else {
        if (g.ntex == MAX_TEX) reset_textures();
        id = g.ntex;
    }
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    size_t so = 0;
    unsigned nl = 0;
    for (unsigned l = 0; l < levels; l++) {
        unsigned lw = fzgx_tex_dim(t->width, l), lh = fzgx_tex_dim(t->height, l);
        if (fzgx_tex_decode(g.scratch, src + so, t->format, lw, lh, tlut, t->tlut_format) != 0) break;
        glTexImage2D(GL_TEXTURE_2D, (GLint)l, GL_RGBA8, (GLsizei)lw, (GLsizei)lh, 0, GL_RGBA, GL_UNSIGNED_BYTE, g.scratch);
        so += fzgx_tex_size(t->format, lw, lh);
        nl++;
    }
    if (!nl) {
        glDeleteTextures(1, &tex);
        if (stale >= 0) g.tex[stale].address = 0;
        return 0;
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, (GLint)nl - 1);
    tex_entry *e = &g.tex[id];
    e->tex = tex;
    e->hash = fzgx_tex_hash(src, src_bytes, tlut, tlut_size);
    e->src_bytes = (uint32_t)src_bytes;
    e->epoch = g.tex_epoch;
    e->address = t->address;
    e->tlut_address = t->tlut_address;
    e->width = t->width;
    e->height = t->height;
    e->format = t->format;
    e->tlut_format = t->tlut_format;
    e->sampler_key = key;
    e->lod_key = lod;
    e->levels = (uint8_t)nl;
    e->frame = g.cur_frame;
    if (id == g.ntex) {
        e->next = -1;
        if (g.bucket[b] < 0) g.bucket[b] = id;
        else {
            int i = g.bucket[b];
            while (g.tex[i].next >= 0) i = g.tex[i].next;
            g.tex[i].next = id;
        }
        g.ntex++;
    }
    *sampler = sampler_for(key, lod, nl);
    return tex;
}

/* ---------- cópias do EFB ---------- */

static unsigned copy_size(unsigned v, uint32_t control) { return (control >> 9) & 1 ? (v + 1) / 2 : v; }

static int find_copy(uint32_t dest, unsigned w, unsigned h)
{
    for (unsigned i = 0; i < g.ncopy; i++)
        if (g.copy_key[i].address == dest && g.copy_key[i].width == w && g.copy_key[i].height == h) return (int)i;
    return -1;
}

static void copy_target(uint32_t dest, unsigned w, unsigned h)
{
    if (find_copy(dest, w, h) >= 0) return;
    if (g.ncopy == MAX_COPY) {
        for (unsigned k = 0; k < g.ncopy; k++) {
            glDeleteFramebuffers(1, &g.copy[k].fbo);
            glDeleteTextures(1, &g.copy[k].tex);
        }
        g.ncopy = 0;
        LOG("gles: imagens de cópia do EFB descartadas (reset %u)", ++g.copy_resets);
    }
    unsigned i = g.ncopy++;
    copy_img *c = &g.copy[i];
    glGenTextures(1, &c->tex);
    glBindTexture(GL_TEXTURE_2D, c->tex);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, (GLsizei)(w * (unsigned)g.scale), (GLsizei)(h * (unsigned)g.scale));
    glGenFramebuffers(1, &c->fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, c->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, c->tex, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, g.efb_fbo);
    g.copy_key[i] = (fzgx_copy_key){dest, (uint16_t)w, (uint16_t)h, 0};
    if (g.ncopy == 1 || g.ncopy % 32 == 0) LOG("gles: %u imagens de cópia do EFB", g.ncopy);
}

static void texture_copy(const fzgx_fr_copy *k)
{
    unsigned w = copy_size(k->w, k->control), h = copy_size(k->h, k->control);
    int i = find_copy(k->dest, w, h);
    if (i < 0) return;
    g.copy_key[i].copy_frame = g.cur_frame;
    const GLint u[4] = {k->x * g.scale, k->y * g.scale, (GLint)(k->control & 0xFFFFFFu), k->pe_format};
    glBindBuffer(GL_UNIFORM_BUFFER, g.ubo);
    glBufferData(GL_UNIFORM_BUFFER, 256, NULL, GL_STREAM_DRAW);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof u, u);
    glBindBufferRange(GL_UNIFORM_BUFFER, 0, g.ubo, 0, 256);
    glBindFramebuffer(GL_FRAMEBUFFER, g.copy[i].fbo);
    glViewport(0, 0, (GLsizei)(w * (unsigned)g.scale), (GLsizei)(h * (unsigned)g.scale));
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glColorMask(1, 1, 1, 1);
    glUseProgram(g.copy_prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g.efb_color);
    glBindSampler(0, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, g.efb_depth);
    glBindSampler(1, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, g.efb_fbo);
}

static void clear_efb(const fzgx_fr_copy *k)
{
    glEnable(GL_SCISSOR_TEST);
    glScissor(k->x * g.scale, k->y * g.scale, k->w * g.scale, k->h * g.scale);
    glColorMask(1, 1, 1, 1);
    glDepthMask(GL_TRUE);
    glClearColor(k->clear_rgba[0] / 255.0f, k->clear_rgba[1] / 255.0f, k->clear_rgba[2] / 255.0f, k->clear_rgba[3] / 255.0f);
    glClearDepthf((float)k->clear_z / 16777215.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

/* ---------- estado ---------- */

static GLenum blend_factor(unsigned f, bool src)
{
    switch (f) {
    case 0: return GL_ZERO;
    case 1: return GL_ONE;
    case 2: return src ? GL_DST_COLOR : GL_SRC_COLOR;
    case 3: return src ? GL_ONE_MINUS_DST_COLOR : GL_ONE_MINUS_SRC_COLOR;
    case 4: return GL_SRC_ALPHA;
    case 5: return GL_ONE_MINUS_SRC_ALPHA;
    case 6: return GL_DST_ALPHA;
    default: return GL_ONE_MINUS_DST_ALPHA;
    }
}

static GLenum g_front = GL_CW;
static int g_nocull, g_nodepth, g_noscissor, g_noblend;

static void bind_raster(const fzgx_fr_raster *r)
{
    unsigned cull = g_nocull ? 0 : r->cull & 3u;
    if (!cull) glDisable(GL_CULL_FACE);
    else {
        glEnable(GL_CULL_FACE);
        glCullFace(cull == 1 ? GL_BACK : cull == 2 ? GL_FRONT : GL_FRONT_AND_BACK);
    }
    glFrontFace(g_front);
    if (r->z_test && !g_nodepth) {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_NEVER + r->z_func);
    } else {
        glDisable(GL_DEPTH_TEST);
    }
    glDepthMask(r->z_test && r->z_write ? GL_TRUE : GL_FALSE);
    if ((r->blend || r->subtract) && !g_noblend) {
        glEnable(GL_BLEND);
        if (r->subtract) {
            glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
            glBlendFunc(GL_ONE, GL_ONE);
        } else {
            glBlendEquation(GL_FUNC_ADD);
            glBlendFunc(blend_factor(r->src_factor, true), blend_factor(r->dst_factor, false));
        }
    } else {
        glDisable(GL_BLEND); /* operação lógica: o GLES não tem; fica cópia */
    }
    glColorMask(r->color_write, r->color_write, r->color_write, r->alpha_write);
    glViewport((GLint)(r->vp_x * (float)g.scale), (GLint)(r->vp_y * (float)g.scale), (GLsizei)(r->vp_w * (float)g.scale + 0.5f),
               (GLsizei)(r->vp_h * (float)g.scale + 0.5f));
    glDepthRangef(r->vp_near, r->vp_far);
    if (g_noscissor) glDisable(GL_SCISSOR_TEST);
    else glEnable(GL_SCISSOR_TEST);
    glScissor(r->sc_x * g.scale, r->sc_y * g.scale, r->sc_w * g.scale, r->sc_h * g.scale);
}

static float point_pixels(uint8_t sixths)
{
    float p = (float)sixths * (float)(g.scale ? g.scale : 1) / 6.0f;
    return p < 1.0f ? 1.0f : p;
}

/* ---------- quadro ---------- */

/* imagem do EFB (linha 0 = topo) em PPM */
static void write_ppm(const char *path)
{
    uint8_t *px = malloc((size_t)g.efb_w * (size_t)g.efb_h * 4);
    if (!px) return;
    glBindFramebuffer(GL_FRAMEBUFFER, g.efb_fbo);
    glReadPixels(0, 0, g.efb_w, g.efb_h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    FILE *f = fopen(path, "wb");
    if (f) {
        fprintf(f, "P6\n%d %d\n255\n", g.efb_w, g.efb_h);
        for (int i = 0; i < g.efb_w * g.efb_h; i++) fwrite(px + 4 * i, 1, 3, f);
        fclose(f);
    }
    uint64_t sum[3] = {0, 0, 0}, dark = 0, n = (uint64_t)g.efb_w * (uint64_t)g.efb_h;
    for (uint64_t i = 0; i < n; i++) {
        sum[0] += px[4 * i]; sum[1] += px[4 * i + 1]; sum[2] += px[4 * i + 2];
        dark += px[4 * i] < 8 && px[4 * i + 1] < 8 && px[4 * i + 2] < 8;
    }
    LOG("gles: quadro %u capturado em %s (EFB %dx%d): média RGB %u %u %u, %u%% escuro", g.cur_frame, path, g.efb_w, g.efb_h,
        (unsigned)(sum[0] / n), (unsigned)(sum[1] / n), (unsigned)(sum[2] / n), (unsigned)(dark * 100 / n));
    free(px);
}

static void display_copy(const fzgx_fr_copy *k)
{
    int w_px, h_px;
    SDL_GL_GetDrawableSize(fzlinux_window, &w_px, &h_px);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, g.efb_fbo);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(1, 1, 1, 1);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    int dw = w_px, dh = h_px;
    if (g.wide == FZGX_DK_ASPECT_4_3) {
        dw = h_px * 4 / 3;
        if (dw > w_px) { dw = w_px; dh = w_px * 3 / 4; }
    }
    int dx = (w_px - dw) / 2, dy = (h_px - dh) / 2;
    int sx = k->x * g.scale, sy = k->y * g.scale, sw = k->w * g.scale, sh = k->h * g.scale;
    /* linha 0 do EFB = topo; a tela padrão tem a linha 0 embaixo: inverte */
    glBlitFramebuffer(sx, sy, sx + sw, sy + sh, dx, dy + dh, dx + dw, dy, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, g.efb_fbo);
}

static void render(const fzgx_frame *f)
{
    g.cur_frame++;
    if (f->tex_invalidated) g.tex_epoch++;
    int w = atomic_load(&g_wide);
    if (w >= 0) g.wide = w;
    glBindFramebuffer(GL_FRAMEBUFFER, g.efb_fbo);
    if (getenv("FZ_SANITY")) {
        glDisable(GL_SCISSOR_TEST);
        glColorMask(1, 1, 1, 1);
        glClearColor(0, 1, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(f->nv * sizeof(fzgx_xf_vertex)), f->v, GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(f->ni * sizeof(uint32_t)), f->idx, GL_STREAM_DRAW);

    /* uniformes: os blocos XF, depois um bloco TEV por estado, alinhados */
    const size_t al = (size_t)g.ubo_align;
    const size_t ax = (XF_UBO_SIZE + al - 1) / al * al, at = (TEV_UBO_SIZE + al - 1) / al * al;
    const size_t tev_base = f->nxf * ax, total = tev_base + f->ns * at;
    if (!grow(&g.ubuf, &g.ubuf_cap, total ? total : 16)) return;
    const float hscale = g.wide == FZGX_DK_ASPECT_16_9 ? 0.75f : 1.0f;
    for (size_t b = 0; b < f->nxf; b++) {
        uint8_t *dst = g.ubuf + b * ax;
        memcpy(dst, &f->xf[b], sizeof f->xf[b]);
        memcpy(dst + 826 * 4, &hscale, 4);
        float ps = point_pixels((uint8_t)f->xf[b].w[827]);
        memcpy(dst + 827 * 4, &ps, 4);
    }
    for (size_t i = 0; i < f->ns; i++) memcpy(g.ubuf + tev_base + i * at, &f->s[i].tev, sizeof f->s[i].tev);
    for (size_t c = 0; c < f->nc; c++) {
        const fzgx_fr_copy *k = &f->c[c].copy;
        if (f->c[c].type == FZGX_FR_COPY && !k->display) copy_target(k->dest, copy_size(k->w, k->control), copy_size(k->h, k->control));
    }
    bool ubo_dirty = true; /* a cópia de textura usa o mesmo buffer: recarrega depois dela */

    uint32_t bound = UINT32_MAX;
    GLuint prog_bound = 0;
    bool presented = false;
    unsigned draws = 0;
    for (size_t c = 0; c < f->nc; c++) {
        const fzgx_fr_cmd *k = &f->c[c];
        if (k->type == FZGX_FR_DRAW || k->type == FZGX_FR_LINES || k->type == FZGX_FR_POINTS) {
            if (ubo_dirty) {
                glBindBuffer(GL_UNIFORM_BUFFER, g.ubo);
                glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)total, g.ubuf, GL_STREAM_DRAW);
                ubo_dirty = false;
                bound = UINT32_MAX;
            }
            if (k->state != bound) {
                const fzgx_fr_state *ps = bound != UINT32_MAX ? &f->s[bound] : NULL;
                bound = k->state;
                const fzgx_fr_state *st = &f->s[bound];
                if (!ps || memcmp(&ps->raster, &st->raster, sizeof st->raster)) bind_raster(&st->raster);
                GLuint prog = fzgx_tev_ztex(&st->tev) ? g.zprog : g.prog;
                if (prog != prog_bound) { glUseProgram(prog); prog_bound = prog; }
                glBindBufferRange(GL_UNIFORM_BUFFER, 0, g.ubo, (GLintptr)(st->xf * ax), XF_UBO_SIZE);
                glBindBufferRange(GL_UNIFORM_BUFFER, 1, g.ubo, (GLintptr)(tev_base + bound * at), TEV_UBO_SIZE);
                for (unsigned m = 0; m < 8; m++) {
                    GLuint smp = 0, tex = 0;
                    if (st->tex_used & (1u << m)) tex = texture_for(&st->tex[m], &smp);
                    glActiveTexture(GL_TEXTURE0 + m);
                    glBindTexture(GL_TEXTURE_2D, tex ? tex : g.white);
                    glBindSampler(m, tex ? smp : 0);
                }
            }
            GLenum prim = GL_TRIANGLES;
            if (k->type == FZGX_FR_LINES) {
                prim = GL_LINES;
                float lw = f->s[k->state].raster.line_width * (float)g.scale / 6.0f;
                glLineWidth(lw < 1.0f ? 1.0f : lw);
            } else if (k->type == FZGX_FR_POINTS) {
                prim = GL_POINTS;
            }
            glDrawElements(prim, (GLsizei)k->count, GL_UNSIGNED_INT, (const void *)(uintptr_t)(k->first * 4u));
            draws++;
        } else if (k->type == FZGX_FR_COPY) {
            if (k->copy.display) {
                if (atomic_load(&g_capture_req)) {
                    write_ppm(g_capture_req_path);
                    atomic_store(&g_capture_req, false);
                } else if (g.capture_every && g.cur_frame % g.capture_every == 0 && g.captures < 200) {
                    char p[600];
                    snprintf(p, sizeof p, "%s/frame_%05u.ppm", g.capture_dir, g.cur_frame);
                    write_ppm(p);
                    g.captures++;
                }
                display_copy(&k->copy);
                presented = true;
            } else {
                texture_copy(&k->copy);
                ubo_dirty = true;
                prog_bound = 0;
            }
            bound = UINT32_MAX;
            if (k->copy.clear) clear_efb(&k->copy);
        }
    }
    static int diag_done;
    if (!diag_done && f->ns >= 50 && (diag_done = 1)) {
        const fzgx_fr_raster *r = &f->s[0].raster;
        LOG("gles: estado 0: cull %u ztest %u zfunc %u zwrite %u blend %u cw %u aw %u src %u dst %u vp %.1f %.1f %.1f %.1f z %.4f..%.4f sc %d %d %d %d tex 0x%x",
            r->cull, r->z_test, r->z_func, r->z_write, r->blend, r->color_write, r->alpha_write, r->src_factor, r->dst_factor,
            r->vp_x, r->vp_y, r->vp_w, r->vp_h, r->vp_near, r->vp_far, r->sc_x, r->sc_y, r->sc_w, r->sc_h, f->s[0].tex_used);
        const fzgx_xf_vertex *v = &f->v[f->idx[f->c[0].first]];
        {
            const fzgx_xf_vertex *pv = &f->v[f->idx[f->c[0].first]];
            fzgx_gp_vertex gv;
            memset(&gv, 0, sizeof gv);
            memcpy(gv.pos, pv->pos, sizeof gv.pos); memcpy(gv.nrm, pv->nrm, sizeof gv.nrm);
            memcpy(gv.clr, pv->clr, sizeof gv.clr); memcpy(gv.tex, pv->tex, sizeof gv.tex);
            gv.pnmtx = (uint8_t)pv->idx[0];
            for (int t = 0; t < 8; t++) gv.texmtx[t] = (uint8_t)((t < 3 ? pv->idx[0] >> (8 * (t + 1)) : t < 7 ? pv->idx[1] >> (8 * (t - 3)) : pv->idx[2]));
            fzgx_xf_out o;
            fzgx_xf_eval(&f->xf[f->s[0].xf], &gv, &o);
            LOG("gles: referência CPU do vértice 0: clip %.3f %.3f %.3f %.3f cor0 %.2f %.2f %.2f %.2f (pnmtx %u)", o.pos[0], o.pos[1], o.pos[2], o.pos[3],
                o.clr[0][0], o.clr[0][1], o.clr[0][2], o.clr[0][3], gv.pnmtx);
        }
        LOG("gles: vértice 0: pos %.2f %.2f %.2f clr %u %u %u %u tex0 %.3f %.3f", v->pos[0], v->pos[1], v->pos[2], v->clr[0][0],
            v->clr[0][1], v->clr[0][2], v->clr[0][3], v->tex[0][0], v->tex[0][1]);
    }
    for (GLenum e; (e = glGetError()) != GL_NO_ERROR;) {
        static unsigned nerr;
        if (nerr++ < 20) LOG("gles: erro GL 0x%x no quadro %u", e, g.cur_frame);
    }
    if (g.cur_frame < 3 || g.cur_frame % 300 == 0)
        LOG("gles: quadro %u: %zu comandos, %u desenhos, %zu estados, %zu vértices, %d texturas, %u cópias, %s", g.cur_frame, f->nc,
            draws, f->ns, f->nv, g.ntex, g.ncopy, presented ? "apresentado" : "sem cópia de tela");
    if (presented) {
        SDL_GL_SwapWindow(fzlinux_window);
        atomic_fetch_add(&g_frames, 1);
    }
}

static int render_main(void *arg)
{
    (void)arg;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    int ww = getenv("FZ_WIN_W") ? atoi(getenv("FZ_WIN_W")) : 960, wh = getenv("FZ_WIN_H") ? atoi(getenv("FZ_WIN_H")) : 720;
    Uint32 flags = SDL_WINDOW_OPENGL | (getenv("FZ_FULLSCREEN") ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_RESIZABLE);
    fzlinux_window = SDL_CreateWindow("F-Zero GX (Linux)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ww, wh, flags);
    SDL_GLContext ctx = fzlinux_window ? SDL_GL_CreateContext(fzlinux_window) : NULL;
    bool ok = ctx != NULL;
    if (!ok) LOG("gles: sem janela/contexto: %s", SDL_GetError());
    else {
        LOG("gles: contexto %s / %s", (const char *)glGetString(GL_VERSION), (const char *)glGetString(GL_RENDERER));
        SDL_GL_SetSwapInterval(getenv("FZ_NOVSYNC") ? 0 : 1);
        if (getenv("FZ_CCW")) g_front = GL_CCW;
        g_nocull = getenv("FZ_NOCULL") != NULL;
        g_nodepth = getenv("FZ_NODEPTH") != NULL;
        g_noscissor = getenv("FZ_NOSCISSOR") != NULL;
        g_noblend = getenv("FZ_NOBLEND") != NULL;
        make_efb();
        setup_vertex_layout();
        make_white();
        for (int i = 0; i < TEX_BUCKETS; i++) g.bucket[i] = -1;
        if (build_shaders() != 0) {
            LOG("gles: sem shaders; o jogo segue sem imagem");
            ok = false;
        }
    }
    for (;;) {
        fzgx_frame *f = fzgx_fq_next(g.cfg.queue);
        if (!f) break;
        if (ok) render(f);
        else atomic_fetch_add(&g_frames, 1);
        fzgx_fq_release(g.cfg.queue, f);
    }
    if (ctx) SDL_GL_DeleteContext(ctx);
    return 0;
}

int fzgx_dk_start(const fzgx_dk_config *cfg)
{
    g.cfg = *cfg;
    g.scale = cfg->efb_scale == 1 ? 1 : 2;
    g.efb_w = FZGX_EFB_W * g.scale;
    g.efb_h = FZGX_EFB_H * g.scale;
    g.wide = cfg->wide;
    g.pagesz = sysconf(_SC_PAGESIZE);
    LOG("gles: EFB %dx%d (escala %d), aspecto %d", g.efb_w, g.efb_h, g.scale, g.wide);
    if (getenv("FZ_CAPTURE")) { /* FZ_CAPTURE=N [FZ_CAPTURE_DIR=pasta]: um PPM a cada N quadros */
        fzgx_dk_capture_every((unsigned)atoi(getenv("FZ_CAPTURE")), getenv("FZ_CAPTURE_DIR") ? getenv("FZ_CAPTURE_DIR") : ".");
        LOG("gles: captura a cada %u quadros em %s", g.capture_every, g.capture_dir);
    }
    g_thread = SDL_CreateThread(render_main, "fz-render", NULL);
    return g_thread ? 0 : -1;
}

void fzgx_dk_stop(void)
{
    if (!g_thread) return;
    fzgx_fq_close(g.cfg.queue);
    SDL_WaitThread(g_thread, NULL);
    g_thread = NULL;
}

void fzgx_dk_capture_next(const char *path)
{
    snprintf(g_capture_req_path, sizeof g_capture_req_path, "%s", path);
    atomic_store(&g_capture_req, true);
}

void fzgx_dk_capture_every(unsigned every, const char *dir)
{
    snprintf(g.capture_dir, sizeof g.capture_dir, "%s", dir);
    g.capture_every = every;
}

unsigned fzgx_dk_frames(void) { return atomic_load(&g_frames); }
void fzgx_dk_mem_stats(fzgx_dk_mem *m) { memset(m, 0, sizeof *m); m->textures = (unsigned)g.ntex; m->copies = g.ncopy; }
Handle fzgx_dk_thread_handle(void) { return g_thread ? 2 : INVALID_HANDLE; }
float fzgx_dk_point_pixels(const fzgx_fr_raster *r) { return point_pixels(r->point_size); }
void fzgx_dk_set_wide(int wide) { atomic_store(&g_wide, wide); }
void fzgx_dk_capture_ab(int on) { (void)on; }
void fzgx_dk_trace_frames(unsigned frame, unsigned count, unsigned step) { (void)frame; (void)count; (void)step; }
void fzgx_dk_draw_filter(int only, int on, unsigned long long hash) { (void)only; (void)on; (void)hash; }
void fzgx_dk_cull_override(int mode) { (void)mode; }
void fzgx_dk_scissor_experiment(unsigned divisor) { (void)divisor; }
void fzgx_dk_ab_experiment(int mode) { (void)mode; }
void fzgx_dk_cost_experiment(void) {}
void fzgx_dk_set_show_fps(int on) { (void)on; }
void fzgx_dk_set_quit_countdown(int left_ms, int total_ms) { (void)left_ms; (void)total_ms; }
void fzgx_dk_debug(unsigned mode) { (void)mode; }

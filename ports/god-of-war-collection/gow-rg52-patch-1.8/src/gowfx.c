/* gowfx: LD_PRELOAD (ARMHF) para o runtime do God of War Collection (NextOS V7) no RG52 / RG43V.
 *
 * Cada parte e ligada por variavel de ambiente (rg52.env / run-rg52.sh):
 *
 *  GOWFX_GPU=g31           a Mali-G52 e apresentada ao runtime como Mali-G31 (perfil g31-v1; ver abaixo).
 *  GOWFX_SHARPEN=0.0..1.0  O runtime leva o quadro 960x544 do Vita para a tela 1280x720 com um shader que
 *                          so copia a textura (bilinear): texto e linhas finas ficam borrados. O shader de
 *                          apresentacao e trocado por um com nitidez adaptativa (5 amostras, limitada ao
 *                          minimo/maximo da vizinhanca para nao criar halos). 0 desliga.
 *  GOWFX_MSAA=0|2|4        As superficies de desenho do tamanho da tela do jogo viram multiamostradas por
 *                          GL_EXT_multisampled_render_to_texture (nas Mali o MSAA fica no bloco interno da
 *                          GPU e a resolucao e feita ao gravar a memoria). Alisa o serrilhado do 3D.
 *  GOWFX_LOG=1             mensagens em stderr (vao para .runs/rg52/log.txt).
 *
 * Sem dependencia de cabecalhos: compila com clang para armv7 e liga direto em libc.so.6/libdl.so.2. */

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef char GLchar;
typedef unsigned long size_t;

extern char *getenv(const char *);
extern char *strstr(const char *, const char *);
extern size_t strlen(const char *);
extern double atof(const char *);
extern int atoi(const char *);
extern int snprintf(char *, size_t, const char *, ...);
extern int dprintf(int, const char *, ...);
extern void *dlsym(void *, const char *);
__asm__(".symver dlsym,dlsym@GLIBC_2.4");   /* versao base do ARMHF: roda em glibc antiga (ArkOS) */
#define RTLD_NEXT ((void *)-1l)
#define RTLD_DEFAULT ((void *)0)

#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE_BINDING_2D 0x8069
#define GL_RENDERBUFFER 0x8D41
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5

static int inited, logon, msaa, aniso;
static float sharpen;

static void (*r_ShaderSource)(GLuint, GLsizei, const GLchar *const *, const GLint *);
static void (*r_TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
static void (*r_FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
static void (*r_RenderbufferStorage)(GLenum, GLenum, GLsizei, GLsizei);
static GLenum (*r_CheckFramebufferStatus)(GLenum);
static void (*r_GetIntegerv)(GLenum, GLint *);
static void *(*r_eglGetProcAddress)(const char *);
static void (*x_FramebufferTexture2DMS)(GLenum, GLenum, GLenum, GLuint, GLint, GLsizei);
static void (*x_RenderbufferStorageMS)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);

#define LOG(...) do { if (logon) dprintf(2, "[gowfx] " __VA_ARGS__); } while (0)

static void init(void)
{
    if (inited) return;
    inited = 1;
    const char *s;
    logon = (s = getenv("GOWFX_LOG")) && *s == '1';
    sharpen = (s = getenv("GOWFX_SHARPEN")) ? (float)atof(s) : 0.0f;
    if (sharpen < 0) sharpen = 0;
    if (sharpen > 1) sharpen = 1;
    msaa = (s = getenv("GOWFX_MSAA")) ? atoi(s) : 0;
    if (msaa != 2 && msaa != 4) msaa = 0;
    aniso = (s = getenv("GOWFX_ANISO")) ? atoi(s) : 0;
    if (aniso != 2 && aniso != 4 && aniso != 8 && aniso != 16) aniso = 0;
    r_ShaderSource = dlsym(RTLD_NEXT, "glShaderSource");
    r_TexImage2D = dlsym(RTLD_NEXT, "glTexImage2D");
    r_FramebufferTexture2D = dlsym(RTLD_NEXT, "glFramebufferTexture2D");
    r_RenderbufferStorage = dlsym(RTLD_NEXT, "glRenderbufferStorage");
    r_CheckFramebufferStatus = dlsym(RTLD_NEXT, "glCheckFramebufferStatus");
    r_GetIntegerv = dlsym(RTLD_NEXT, "glGetIntegerv");
    r_eglGetProcAddress = dlsym(RTLD_NEXT, "eglGetProcAddress");
    LOG("sharpen=%.2f msaa=%d aniso=%d\n", (double)sharpen, msaa, aniso);
}

/* ---- filtro anisotropico (GOWFX_ANISO=2|4|8|16) ------------------------------------------------------
 * Texturas vistas de lado (chao, paredes) ficam borradas com o filtro comum. Quando o jogo escolhe um filtro
 * de reducao linear para a textura ligada, a biblioteca liga junto GL_EXT_texture_filter_anisotropic nela
 * (limitado ao maximo da GPU). Filtros GL_NEAREST (pixel puro, ex.: fontes) nao sao tocados. */
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_NEAREST 0x2600
#define GL_NEAREST_MIPMAP_NEAREST 0x2700
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF

void glTexParameteri(GLenum target, GLenum pname, GLint param)
{
    static void (*real)(GLenum, GLenum, GLint);
    static int maxa = -1, n;
    init();
    if (!real) real = dlsym(RTLD_NEXT, "glTexParameteri");
    real(target, pname, param);
    if (!aniso || pname != GL_TEXTURE_MIN_FILTER || param == GL_NEAREST || param == GL_NEAREST_MIPMAP_NEAREST)
        return;
    if (maxa < 0) {
        float m = 0;
        void (*getf)(GLenum, float *) = dlsym(RTLD_DEFAULT, "glGetFloatv");
        if (getf) getf(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &m);
        maxa = m >= 1 ? (int)m : 0;
        LOG("anisotropico: pedido %dx, maximo da GPU %dx\n", aniso, maxa);
    }
    if (maxa > 1) {
        real(target, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso < maxa ? aniso : maxa);
        if (n++ < 3) LOG("anisotropico ligado numa textura (filtro 0x%x)\n", param);
    }
}

/* ---- GPU vista como Mali-G31 (GOWFX_GPU=g31) ---------------------------------------------------------
 * O runtime escolhe o perfil lendo /sys/class/misc/mali0/device/gpuinfo: "Mali-G31" -> perfil GLES3 g31-v1,
 * qualquer outra -> mali450-v1, que fecha com GXM_FATAL na Mali-G52 do RG52/RG43V. O --profile da linha de
 * comando se perde quando o menu reinicia o runtime no GoW1/GoW2; esta biblioteca, nao (LD_PRELOAD fica no
 * ambiente). A leitura desse arquivo e desviada para uma copia em /tmp com "Mali-G52" trocado por "Mali-G31".
 * O binario do port nao e alterado, entao vale para qualquer versao. */
typedef __builtin_va_list va_list;
#define va_start(a, b) __builtin_va_start(a, b)
#define va_arg(a, t) __builtin_va_arg(a, t)
#define va_end(a) __builtin_va_end(a)
typedef struct FILE FILE;
extern int strcmp(const char *, const char *);
extern long read(int, void *, size_t);
extern long write(int, const void *, size_t);
extern int close(int);

static const char gpuinfo_path[] = "/sys/class/misc/mali0/device/gpuinfo";
static const char gpuinfo_fake[] = "/tmp/gowfx-gpuinfo";
static int (*r_open)(const char *, int, ...);
static int (*r_open64)(const char *, int, ...);
static int (*r_openat)(int, const char *, int, ...);
static FILE *(*r_fopen)(const char *, const char *);
static FILE *(*r_fopen64)(const char *, const char *);

static const char *gpu_path(const char *p)
{
    static int on = -1, made;
    if (on < 0) { const char *e = getenv("GOWFX_GPU"); on = e && !strcmp(e, "g31"); }
    if (!on || !p || strcmp(p, gpuinfo_path)) return p;
    if (!made) {
        char buf[256];
        long n = 0;
        if (!r_open) r_open = dlsym(RTLD_NEXT, "open");
        int fd = r_open(gpuinfo_path, 0);
        if (fd >= 0) { n = read(fd, buf, sizeof buf - 1); close(fd); }
        if (n <= 0) return p;
        buf[n] = 0;
        char *g = strstr(buf, "Mali-G52");
        if (!g) { LOG("gpuinfo sem Mali-G52 (%s): mantido\n", buf); return p; }
        g[6] = '3'; g[7] = '1';
        fd = r_open(gpuinfo_fake, 01 | 0100 | 01000, 0644);      /* O_WRONLY | O_CREAT | O_TRUNC */
        if (fd < 0 || write(fd, buf, n) != n) { if (fd >= 0) close(fd); return p; }
        close(fd);
        made = 1;
        dprintf(2, "[gowfx] GPU apresentada como %s", buf);
    }
    return gpuinfo_fake;
}

int open(const char *p, int f, ...)
{
    va_list a; va_start(a, f); int m = va_arg(a, int); va_end(a);
    if (!r_open) r_open = dlsym(RTLD_NEXT, "open");
    return r_open(gpu_path(p), f, m);
}
int open64(const char *p, int f, ...)
{
    va_list a; va_start(a, f); int m = va_arg(a, int); va_end(a);
    if (!r_open64) r_open64 = dlsym(RTLD_NEXT, "open64");
    return r_open64(gpu_path(p), f, m);
}
int openat(int d, const char *p, int f, ...)
{
    va_list a; va_start(a, f); int m = va_arg(a, int); va_end(a);
    if (!r_openat) r_openat = dlsym(RTLD_NEXT, "openat");
    return r_openat(d, gpu_path(p), f, m);
}
FILE *fopen(const char *p, const char *m)
{
    if (!r_fopen) r_fopen = dlsym(RTLD_NEXT, "fopen");
    return r_fopen(gpu_path(p), m);
}
FILE *fopen64(const char *p, const char *m)
{
    if (!r_fopen64) r_fopen64 = dlsym(RTLD_NEXT, "fopen64");
    return r_fopen64(gpu_path(p), m);
}

/* ---- nitidez no shader de apresentacao ------------------------------------------------------------- */
/* Os dois shaders de apresentacao do runtime (com e sem alfa) amostram 'tex' em vec2(uv.x,1.0-uv.y). */
static const char sharp_fmt[] =
    "precision mediump float;varying mediump vec2 uv;uniform sampler2D tex;\n"
    "const vec2 px=vec2(1.0/960.0,1.0/544.0);const float k=%.3f;\n"
    "void main(){vec2 p=vec2(uv.x,1.0-uv.y);vec4 c=texture2D(tex,p);\n"
    "vec3 n=texture2D(tex,p+vec2(0.0,px.y)).rgb,s=texture2D(tex,p-vec2(0.0,px.y)).rgb;\n"
    "vec3 e=texture2D(tex,p+vec2(px.x,0.0)).rgb,w=texture2D(tex,p-vec2(px.x,0.0)).rgb;\n"
    "vec3 mn=min(c.rgb,min(min(n,s),min(e,w))),mx=max(c.rgb,max(max(n,s),max(e,w)));\n"
    "vec3 r=clamp(c.rgb+k*(4.0*c.rgb-n-s-e-w),mn,mx);\n"
    "gl_FragColor=vec4(r,%s);}\n";

void glShaderSource(GLuint sh, GLsizei count, const GLchar *const *str, const GLint *len)
{
    init();
    if (sharpen > 0 && count == 1 && str && str[0] && !len &&
        strstr(str[0], "uniform sampler2D tex") && strstr(str[0], "vec2(uv.x,1.0-uv.y)") &&
        strstr(str[0], "gl_FragColor") && strlen(str[0]) < 200) {
        static char buf[2][1024];
        static int slot;
        int keep_alpha = strstr(str[0], ".rgb,1.0)") == 0;
        char *b = buf[slot++ & 1];
        snprintf(b, sizeof buf[0], sharp_fmt, (double)(sharpen * 0.5f), keep_alpha ? "c.a" : "1.0");
        const GLchar *one[1] = {b};
        LOG("shader de apresentacao trocado (alfa %s)\n", keep_alpha ? "da textura" : "1.0");
        r_ShaderSource(sh, 1, one, 0);
        return;
    }
    r_ShaderSource(sh, count, str, len);
}

/* ---- MSAA nas superficies do tamanho do jogo ---------------------------------------------------------- */
#define MAXTEX 65536
static unsigned short texw[MAXTEX], texh[MAXTEX];

/* tela do Vita (960x544) e a cena 3D do GoW (720x408, ou 640x360/512x288 se reduzida) */
static int big(int w, int h) { return w >= 500 && w <= 1100 && h >= 280 && h <= 640; }

static int ext_ready(void)
{
    static int tried;
    if (!tried) {
        tried = 1;
        if (r_eglGetProcAddress) {
            x_FramebufferTexture2DMS = r_eglGetProcAddress("glFramebufferTexture2DMultisampleEXT");
            x_RenderbufferStorageMS = r_eglGetProcAddress("glRenderbufferStorageMultisampleEXT");
        }
        LOG("MSAA: extensao %s\n", x_FramebufferTexture2DMS && x_RenderbufferStorageMS ? "ok" : "AUSENTE (desligado)");
        if (!x_FramebufferTexture2DMS || !x_RenderbufferStorageMS) msaa = 0;
    }
    return msaa;
}

void glTexImage2D(GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLint border, GLenum fmt, GLenum type, const void *data)
{
    init();
    if (msaa && target == GL_TEXTURE_2D && level == 0) {
        GLint t = 0;
        r_GetIntegerv(GL_TEXTURE_BINDING_2D, &t);
        if (t > 0 && t < MAXTEX) { texw[t] = (unsigned short)w; texh[t] = (unsigned short)h; }
    }
    r_TexImage2D(target, level, ifmt, w, h, border, fmt, type, data);
}

void glFramebufferTexture2D(GLenum target, GLenum att, GLenum textarget, GLuint tex, GLint level)
{
    init();
    if (msaa && textarget == GL_TEXTURE_2D && level == 0 && tex > 0 && tex < MAXTEX && big(texw[tex], texh[tex]) && ext_ready()) {
        static int n;
        if (n++ < 20) LOG("MSAA %dx: textura %u (%ux%u) anexo 0x%x\n", msaa, tex, texw[tex], texh[tex], att);
        x_FramebufferTexture2DMS(target, att, textarget, tex, level, msaa);
        return;
    }
    r_FramebufferTexture2D(target, att, textarget, tex, level);
}

void glRenderbufferStorage(GLenum target, GLenum fmt, GLsizei w, GLsizei h)
{
    init();
    if (msaa && target == GL_RENDERBUFFER && big(w, h) && ext_ready()) {
        static int n;
        if (n++ < 20) LOG("MSAA %dx: renderbuffer %dx%d formato 0x%x\n", msaa, w, h, fmt);
        x_RenderbufferStorageMS(target, msaa, fmt, w, h);
        return;
    }
    r_RenderbufferStorage(target, fmt, w, h);
}

GLenum glCheckFramebufferStatus(GLenum target)
{
    init();
    GLenum r = r_CheckFramebufferStatus(target);
    if (msaa && r != GL_FRAMEBUFFER_COMPLETE) {
        static int n;
        if (n++ < 20) LOG("framebuffer incompleto: 0x%x\n", r);
    }
    return r;
}

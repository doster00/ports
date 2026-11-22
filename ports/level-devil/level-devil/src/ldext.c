/* ldext: LD_PRELOAD para o motor Defold (dmengine, Linux ARM64) rodar o Level Devil.
 *
 * O jogo chama extensoes nativas que so existem na biblioteca Android dele (ExtensionUtility etc.).
 * O motor padrao nao as tem. Esta biblioteca roda um arquivo Lua (prelude.lua) em cada estado Lua
 * que o motor cria, logo depois de abrir as bibliotecas padrao, e e nele que ficam os substitutos.
 *
 * Como: o dmengine nao e stripado. Os enderecos de dm_luaL_openlibs, dm_luaL_loadbuffer, dm_lua_pcall,
 * dm_lua_tolstring e dm_lua_settop saem da .symtab do proprio executavel; a entrada de
 * dm_luaL_openlibs recebe um desvio (ldr x17,#8; br x17; endereco). O desvio restaura as instrucoes
 * originais, chama a funcao, roda o prelude e recoloca o desvio.
 *
 * Variaveis: LDEXT_PRELUDE (padrao ./prelude.lua), LDEXT_LOG=1 (mensagens em stderr). */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

/* versao base do aarch64: um so binario para glibc nova (dArkOS) e antiga (ArkOS) */
__asm__(".symver dlsym,dlsym@GLIBC_2.17");

typedef struct lua_State lua_State;
static void (*p_openlibs)(lua_State *);
static int (*p_loadbuffer)(lua_State *, const char *, size_t, const char *);
static int (*p_pcall)(lua_State *, int, int, int);
static const char *(*p_tolstring)(lua_State *, int, size_t *);
static void (*p_settop)(lua_State *, int);

static uintptr_t exe_base;
static uint8_t saved[16], jump[16];
static int verbose;

#define LOG(...) do { if (verbose) { fprintf(stderr, "[ldext] " __VA_ARGS__); fputc('\n', stderr); } } while (0)

/* --- Controle so pelo gptokeyb (LDEXT_NOJOY=1) ------------------------------------------------------------
 * O motor le os controles direto de /dev/input (GLFW) e o jogo move o proprio cursor com qualquer analogico.
 * Com a variavel ligada, open() de /dev/input/* falha para o motor: ele so recebe teclado e mouse do gptokeyb
 * (pelo Weston/Xwayland), e o mapa do .gptk vale sozinho. */
#include <errno.h>
#include <stdarg.h>
#include <sys/syscall.h>

static int blocked_path(const char *p)
{
    static int on = -1;
    if (on < 0) { const char *e = getenv("LDEXT_NOJOY"); on = e && *e == '1'; }
    if (!on || !p || strncmp(p, "/dev/input/", 11)) return 0;
    static int told;
    if (!told++) fprintf(stderr, "[ldext] controle direto bloqueado (%s): so gptokeyb\n", p);
    return 1;
}

static int open_common(const char *p, int flags, va_list ap)
{
    mode_t m = 0;
    if (flags & (O_CREAT | O_TMPFILE)) m = va_arg(ap, mode_t);
    if (blocked_path(p)) { errno = EACCES; return -1; }
    return syscall(SYS_openat, AT_FDCWD, p, flags, m);
}

int open(const char *p, int flags, ...) { va_list ap; va_start(ap, flags); int r = open_common(p, flags, ap); va_end(ap); return r; }
int open64(const char *p, int flags, ...) { va_list ap; va_start(ap, flags); int r = open_common(p, flags, ap); va_end(ap); return r; }

static int first_object(struct dl_phdr_info *info, size_t size, void *data)
{
    (void)size; (void)data;
    exe_base = info->dlpi_addr;     /* the first entry is the executable itself */
    return 1;
}

/* st_value of each wanted symbol, from the executable's .symtab */
static int find_symbols(const char **names, uintptr_t *out, int n)
{
    int fd = open("/proc/self/exe", O_RDONLY), found = 0;
    struct { off_t st_size; } st;                     /* lseek em vez de fstat: fstat exige glibc 2.33 */
    if (fd < 0 || (st.st_size = lseek(fd, 0, SEEK_END)) <= 0) return 0;
    uint8_t *m = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (m == MAP_FAILED) return 0;
    Elf64_Ehdr *eh = (Elf64_Ehdr *)m;
    Elf64_Shdr *sh = (Elf64_Shdr *)(m + eh->e_shoff);
    for (int i = 0; i < eh->e_shnum; i++) {
        if (sh[i].sh_type != SHT_SYMTAB) continue;
        Elf64_Sym *sym = (Elf64_Sym *)(m + sh[i].sh_offset);
        const char *str = (const char *)(m + sh[sh[i].sh_link].sh_offset);
        size_t count = sh[i].sh_size / sizeof(Elf64_Sym);
        for (size_t k = 0; k < count; k++)
            for (int j = 0; j < n; j++)
                if (!out[j] && sym[k].st_value && !strcmp(str + sym[k].st_name, names[j])) { out[j] = sym[k].st_value; found++; }
    }
    munmap(m, st.st_size);
    return found;
}

static void write_code(void *target, const uint8_t *bytes)
{
    long page = sysconf(_SC_PAGESIZE);
    uintptr_t start = (uintptr_t)target & ~(page - 1), end = ((uintptr_t)target + 16 + page - 1) & ~(page - 1);
    mprotect((void *)start, end - start, PROT_READ | PROT_WRITE | PROT_EXEC);
    memcpy(target, bytes, 16);
    mprotect((void *)start, end - start, PROT_READ | PROT_EXEC);
    __builtin___clear_cache((char *)target, (char *)target + 16);
}

static void run_prelude(lua_State *L)
{
    const char *path = getenv("LDEXT_PRELUDE");
    if (!path || !*path) path = "prelude.lua";
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "[ldext] sem prelude (%s): o jogo vai rodar sem os substitutos\n", path); return; }
    fseek(f, 0, SEEK_END); long size = ftell(f); fseek(f, 0, SEEK_SET);
    char *buf = malloc(size + 1);
    if (fread(buf, 1, size, f) != (size_t)size) size = 0;
    fclose(f);
    if (p_loadbuffer(L, buf, size, "=prelude.lua") || p_pcall(L, 0, 0, 0)) {
        fprintf(stderr, "[ldext] erro no prelude: %s\n", p_tolstring(L, -1, NULL));
        p_settop(L, -2);
    } else LOG("prelude aplicado no estado %p (%ld bytes)", (void *)L, size);
    free(buf);
}

static void my_openlibs(lua_State *L)
{
    write_code((void *)p_openlibs, saved);
    p_openlibs(L);
    run_prelude(L);
    write_code((void *)p_openlibs, jump);
}

/* --- EGL (so com a camada crusty do PortMaster, LDEXT_EGLFIX=1) ---------------------------------------
 * O GLFW do motor so aceita configuracoes EGL com EGL_WINDOW_BIT e o bit de ES2. Nos Mali so-GBM a camada
 * crusty devolve outros valores e o motor para em "Failed to find a suitable EGLConfig". O mesmo desvio
 * usado no Lua e aplicado em eglGetConfigAttrib (a da crusty, que e a que o GLFW recebe). */
#define EGL_SURFACE_TYPE 0x3033
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_COLOR_BUFFER_TYPE 0x303F
#define EGL_NATIVE_VISUAL_ID 0x302E
#define EGL_RGB_BUFFER 0x308E
static unsigned (*p_cfg)(void *, void *, int, int *);
static uint8_t cfg_saved[16], cfg_jump[16];
static int cfg_logged;

static unsigned my_cfg(void *dpy, void *config, int attr, int *value)
{
    write_code((void *)p_cfg, cfg_saved);
    unsigned r = p_cfg(dpy, config, attr, value);
    write_code((void *)p_cfg, cfg_jump);
    if (r && value) {
        int before = *value;
        if (attr == EGL_SURFACE_TYPE) *value |= 0x0004;                 /* EGL_WINDOW_BIT */
        if (attr == EGL_RENDERABLE_TYPE) *value |= 0x0004 | 0x0040;     /* ES2 e ES3 */
        if (attr == EGL_COLOR_BUFFER_TYPE) *value = EGL_RGB_BUFFER;
        if (verbose && cfg_logged < 400 && (attr == EGL_SURFACE_TYPE || attr == EGL_RENDERABLE_TYPE || attr == EGL_COLOR_BUFFER_TYPE || attr == EGL_NATIVE_VISUAL_ID)) {
            cfg_logged++;
            LOG("egl cfg=%p attr=0x%x valor=0x%x -> 0x%x", config, attr, before, *value);
        }
    }
    return r;
}

static void install_eglfix(void)
{
    const char *on = getenv("LDEXT_EGLFIX");
    if (!on || *on != '1') return;
    p_cfg = dlsym(RTLD_DEFAULT, "eglGetConfigAttrib");
    if (!p_cfg) { LOG("LDEXT_EGLFIX: nenhum eglGetConfigAttrib global (sem crusty?)"); return; }
    uint32_t code[2] = {0x58000051, 0xd61f0220};
    uintptr_t dest = (uintptr_t)my_cfg;
    memcpy(cfg_jump, code, 8);
    memcpy(cfg_jump + 8, &dest, 8);
    memcpy(cfg_saved, (void *)p_cfg, 16);
    write_code((void *)p_cfg, cfg_jump);
    LOG("desvio instalado em eglGetConfigAttrib (%p)", (void *)p_cfg);
}

/* --- Captura de tela para teste (LDEXT_CAPTURE=1, so com a crusty) ------------------------------------
 * Em kernels antigos nao ha como capturar a tela por fora. Com a variavel ligada, eglSwapBuffers e desviada e,
 * quando existe o arquivo capture.req na pasta atual, o quadro e gravado em capture.ppm (de cabeca para baixo,
 * como o OpenGL devolve). Custa duas trocas de protecao de pagina por quadro: nao deixar ligado. */
static unsigned (*p_swap)(void *, void *);
static uint8_t swap_saved[16], swap_jump[16];

static unsigned my_swap(void *dpy, void *surface)
{
    if (access("capture.req", F_OK) == 0) {
        void (*get_iv)(unsigned, int *) = dlsym(RTLD_DEFAULT, "glGetIntegerv");
        void (*read_px)(int, int, int, int, unsigned, unsigned, void *) = dlsym(RTLD_DEFAULT, "glReadPixels");
        int vp[4] = {0, 0, 0, 0};
        unlink("capture.req");
        if (get_iv && read_px) {
            get_iv(0x0BA2, vp);                                       /* GL_VIEWPORT */
            int w = vp[2], h = vp[3];
            uint8_t *px = (w > 0 && h > 0) ? malloc((size_t)w * h * 4) : NULL;
            FILE *f = px ? fopen("capture.tmp", "wb") : NULL;
            if (f) {
                read_px(0, 0, w, h, 0x1908, 0x1401, px);              /* GL_RGBA, GL_UNSIGNED_BYTE */
                fprintf(f, "P6\n%d %d\n255\n", w, h);
                for (int i = 0; i < w * h; i++) fwrite(px + i * 4, 1, 3, f);
                fclose(f);
                rename("capture.tmp", "capture.ppm");
            }
            free(px);
        }
    }
    write_code((void *)p_swap, swap_saved);
    unsigned r = p_swap(dpy, surface);
    write_code((void *)p_swap, swap_jump);
    return r;
}

static void install_capture(void)
{
    if (!getenv("LDEXT_CAPTURE")) return;
    p_swap = dlsym(RTLD_DEFAULT, "eglSwapBuffers");
    if (!p_swap) { LOG("LDEXT_CAPTURE: nenhum eglSwapBuffers global"); return; }
    uint32_t code[2] = {0x58000051, 0xd61f0220};
    uintptr_t dest = (uintptr_t)my_swap;
    memcpy(swap_jump, code, 8);
    memcpy(swap_jump + 8, &dest, 8);
    memcpy(swap_saved, (void *)p_swap, 16);
    write_code((void *)p_swap, swap_jump);
    LOG("captura ligada (eglSwapBuffers %p)", (void *)p_swap);
}

__attribute__((constructor)) static void ldext_init(void)
{
    static const char *names[] = {"dm_luaL_openlibs", "dm_luaL_loadbuffer", "dm_lua_pcall", "dm_lua_tolstring", "dm_lua_settop"};
    uintptr_t addr[5] = {0};
    verbose = getenv("LDEXT_LOG") != NULL;
    if (find_symbols(names, addr, 5) != 5) { LOG("este executavel nao e um dmengine com simbolos: nada a fazer"); return; }
    dl_iterate_phdr(first_object, NULL);
    p_openlibs = (void *)(exe_base + addr[0]);
    p_loadbuffer = (void *)(exe_base + addr[1]);
    p_pcall = (void *)(exe_base + addr[2]);
    p_tolstring = (void *)(exe_base + addr[3]);
    p_settop = (void *)(exe_base + addr[4]);
    uint32_t code[2] = {0x58000051, 0xd61f0220};    /* ldr x17, #8 ; br x17 */
    uintptr_t dest = (uintptr_t)my_openlibs;
    memcpy(jump, code, 8);
    memcpy(jump + 8, &dest, 8);
    memcpy(saved, (void *)p_openlibs, 16);
    write_code((void *)p_openlibs, jump);
    LOG("desvio instalado em dm_luaL_openlibs (%p)", (void *)p_openlibs);
    install_eglfix();
    install_capture();
}

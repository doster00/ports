/* Aggelos: shaders do Clickteam (GLSL desktop "#version 450"/"150 core", com in/out e texture()) -> ESSL 3.00.
 *
 * Incluído no xx_gles.h logo antes do normalizador do 20XX, que passa a se chamar xx_orig_glShaderSource e continua
 * tratando os shaders antigos (#version <= 120 ou sem versão). Para os modernos:
 *   A = "#version 300 es" + precisões + fonte original (ESSL 3.00 aceita o sufixo f e uma única "out vec4" sem layout);
 *   se A não compila, B = A com os inteiros das comparações virando float ("invert > 0" -> "invert > 0.0"),
 *   porque o ESSL não tem conversão implícita int->float. Vale a primeira que compilar; os erros vão para o log.
 * AGG_SHADER_DUMP=<pasta> grava cada fonte final; AGG_SHADER_LEGACY=1 manda tudo para o normalizador do 20XX.
 */
#ifndef AGGELOS_SHADER_H
#define AGGELOS_SHADER_H

static void xx_orig_glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length);

static int agg_shader_version(const char *s) {
    for (const char *p = s; (p = strstr(p, "#version")) != NULL; p += 8) {
        const char *q = p;
        while (q > s && (q[-1] == ' ' || q[-1] == '\t')) q--;
        if (q != s && q[-1] != '\n') continue;
        return atoi(p + 8);
    }
    return 0;
}

/* Driver sem GL_EXT_clip_control (Mali-G31 do R36S): glClipControl(GL_UPPER_LEFT) equivale a negar gl_Position.y no fim do
 * vertex shader. O jogo liga UPPER_LEFT uma vez, antes de criar os shaders, e nunca muda (aggelos_shims.h avisa se mudar).
 * Só inverter o quadro final não serve: o número de passagens por FBO varia por tela (menus de cabeça para baixo).
 * AGG_CLIP_CONTROL=0 força a emulação (teste no PC). */
static int agg_clip_emulated(void) {
    static int v = -1;
    if (v < 0) {
        const char *e = getenv("AGG_CLIP_CONTROL"), *x = (const char *)glGetString(GL_EXTENSIONS);
        v = (e && e[0] == '0') || !x || !strstr(x, "GL_EXT_clip_control");
        printf("AGG_CLIP_EMULATION on=%d\n", v);
    }
    return v;
}

static int agg_is_ident(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
}

/* Copia src trocando "<op> <inteiro>" por "<op> <inteiro>.0" fora de comentários. */
static char *agg_fix_int_compares(const char *src, unsigned *changes) {
    size_t n = strlen(src);
    char *out = (char *)malloc(n * 2 + 1);
    if (!out) return NULL;
    size_t i = 0, o = 0;
    *changes = 0;
    while (i < n) {
        if (src[i] == '/' && src[i + 1] == '/') { while (i < n && src[i] != '\n') out[o++] = src[i++]; continue; }
        if (src[i] == '/' && src[i + 1] == '*') {
            out[o++] = src[i++]; out[o++] = src[i++];
            while (i < n && !(src[i] == '*' && src[i + 1] == '/')) out[o++] = src[i++];
            if (i < n) { out[o++] = src[i++]; out[o++] = src[i++]; }
            continue;
        }
        if (src[i] == '#') { while (i < n && src[i] != '\n') out[o++] = src[i++]; continue; }
        int oplen = 0;
        if ((src[i] == '<' || src[i] == '>' || src[i] == '=' || src[i] == '!') && src[i + 1] == '=') oplen = 2;
        else if ((src[i] == '<' || src[i] == '>') && src[i + 1] != src[i] && (i == 0 || src[i - 1] != src[i])) oplen = 1;
        if (!oplen) { out[o++] = src[i++]; continue; }
        for (int k = 0; k < oplen; k++) out[o++] = src[i++];
        while (i < n && (src[i] == ' ' || src[i] == '\t')) out[o++] = src[i++];
        size_t d = i;
        while (d < n && src[d] >= '0' && src[d] <= '9') d++;
        if (d > i && !agg_is_ident(src[d]) && !(d < n && (src[d] == 'e' || src[d] == 'E' || src[d] == 'u' || src[d] == 'U'))) {
            while (i < d) out[o++] = src[i++];
            out[o++] = '.'; out[o++] = '0';
            (*changes)++;
        }
    }
    out[o] = 0;
    return out;
}

static int agg_try_compile(GLenum type, const char *src, char *log, size_t logsz) {
    GLuint s = glCreateShader(type);
    if (!s) return 0;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok && log && logsz) { GLsizei got = 0; glGetShaderInfoLog(s, (GLsizei)logsz, &got, log); log[logsz - 1] = 0; }
    glDeleteShader(s);
    return ok != 0;
}

static void agg_dump_shader(unsigned seq, GLenum type, char variant, const char *src) {
    const char *dir = getenv("AGG_SHADER_DUMP");
    if (!dir || !*dir) return;
    char path[512];
    snprintf(path, sizeof(path), "%s/%03u-%s-%c.glsl", dir, seq, type == GL_FRAGMENT_SHADER ? "frag" : "vert", variant);
    FILE *f = fopen(path, "w");
    if (f) { fputs(src, f); fclose(f); }
}

/* Shader que nem a cópia direta nem o ajuste de inteiros compilam: procura shaders/<sha16>.glsl (pasta data/), convertido no PC
 * por src/tools/shaders.py a partir do jogo do usuário. Com AGG_SHADER_DUMP=<pasta>, grava a fonte como <sha16>.src. */
static char *lf_shader_catalog(const char *src, GLenum type) {
    uint8_t d[32]; char name[17], path[512];
    zero_sha256((const uint8_t *)src, strlen(src), d);
    for (int i = 0; i < 8; i++) snprintf(name + 2 * i, 3, "%02x", d[i]);
    const char *dump = getenv("AGG_SHADER_DUMP");
    if (dump && *dump) {
        snprintf(path, sizeof(path), "%s/%s.%s", dump, name, type == GL_FRAGMENT_SHADER ? "frag" : "vert");
        FILE *w = fopen(path, "w"); if (w) { fputs(src, w); fclose(w); }
    }
    snprintf(path, sizeof(path), "shaders/%s.glsl", name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("LF_SHADER_MISSING %s\n", name); return NULL; }
    char *out = (char *)malloc(65536);
    size_t n = out ? fread(out, 1, 65535, f) : 0;
    fclose(f);
    if (!n) { free(out); return NULL; }
    out[n] = 0;
    return out;
}

/* Bloom30/BgBloom30/...: laço de 30 amostras com pow() em tela cheia. LF_BLOOM_STEP=N usa 1 amostra a cada N (N divide 30);
 * vazio ou 1 = original. Só troca o laço e a média do texto convertido; se um dos dois não casar, não mexe em nada. */
static void lf_bloom_step(char *src, size_t cap) {
    const char *e = getenv("LF_BLOOM_STEP");
    int n = e ? atoi(e) : 1;
    if (n < 2 || 30 % n) return;
    static const char a[] = "i < 30; i++", b[] = "vec4(31.0)";
    char *p = strstr(src, a), *q = strstr(src, b), t[32];
    if (!p || !q || strstr(p + 1, a) || strstr(q + 1, b)) return;
    if (strlen(src) + 8 >= cap) return;
    snprintf(t, sizeof(t), "vec4(%d.0)", 30 / n + 1);        /* mesma largura ou menor: completa com espaços */
    if (strlen(t) > sizeof(b) - 1) return;
    memset(q, ' ', sizeof(b) - 1); memcpy(q, t, strlen(t));
    int k = snprintf(t, sizeof(t), "i < 30; i += %d", n);
    memmove(p + k, p + sizeof(a) - 1, strlen(p + sizeof(a) - 1) + 1);
    memcpy(p, t, (size_t)k);
    printf("LF_BLOOM_STEP %d aplicado\n", n);
}

static void shim_glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length) {
    if (count <= 0 || !string) return;
    size_t total = 0;
    for (GLsizei i = 0; i < count; i++)
        if (string[i]) total += (length && length[i] >= 0) ? (size_t)length[i] : strlen(string[i]);
    char *raw = (char *)malloc(total + 1);
    if (!raw) return;
    size_t pos = 0;
    for (GLsizei i = 0; i < count; i++) {
        if (!string[i]) continue;
        size_t sl = (length && length[i] >= 0) ? (size_t)length[i] : strlen(string[i]);
        memcpy(raw + pos, string[i], sl);
        pos += sl;
    }
    raw[pos] = 0;
    const int version = agg_shader_version(raw);
    const char *legacy = getenv("AGG_SHADER_LEGACY");
    if (version < 130 || xx_gl.es_major < 3 || (legacy && !strcmp(legacy, "1"))) {
        free(raw);
        xx_orig_glShaderSource(shader, count, string, length);
        return;
    }
    for (char *p = raw; (p = strstr(p, "#version")) != NULL;) {          /* apaga a linha, mantém a numeração */
        while (*p && *p != '\n') *p++ = ' ';
    }
    GLint type = 0;
    glGetShaderiv(shader, GL_SHADER_TYPE, &type);
    static const char head[] = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
    const int flip = type == GL_VERTEX_SHADER && agg_clip_emulated();
    const char *pre = flip ? "#define main lf_guest_main\n" : "";
    const char *post = flip ? "\n#undef main\nvoid main() { lf_guest_main(); gl_Position.y = -gl_Position.y; }\n" : "";
    size_t asz = sizeof(head) + strlen(pre) + pos + strlen(post) + 1;
    char *a = (char *)malloc(asz);
    if (!a) { free(raw); return; }
    snprintf(a, asz, "%s%s%s%s", head, pre, raw, post);
    free(raw);

    static unsigned seq;
    unsigned id = __atomic_add_fetch(&seq, 1, __ATOMIC_RELAXED);
    char log_a[1024] = {0}, log_b[1024] = {0};
    const char *chosen = a;
    char variant = 'A';
    char *b = NULL, *c = NULL;
    unsigned changes = 0;
    if (!agg_try_compile((GLenum)type, a, log_a, sizeof(log_a))) {
        b = agg_fix_int_compares(a, &changes);
        if (b && agg_try_compile((GLenum)type, b, log_b, sizeof(log_b))) { chosen = b; variant = 'B'; }
        else {
            chosen = b ? b : a; variant = 'X';
            c = lf_shader_catalog(a, (GLenum)type);
            if (c) lf_bloom_step(c, 65536);
            if (c && agg_try_compile((GLenum)type, c, log_b, sizeof(log_b))) { chosen = c; variant = 'C'; }
        }
    }
    printf("AGG_SHADER id=%u obj=%u type=%s version=%d variant=%c int-fixes=%u len=%zu\n", id, shader,
           type == GL_FRAGMENT_SHADER ? "frag" : "vert", version, variant, changes, strlen(chosen));
    if (variant == 'X') printf("AGG_SHADER_LOG id=%u A: %s\n", id, log_a);
    if (variant == 'X') printf("AGG_SHADER_LOG id=%u B: %s\n", id, log_b);
    agg_dump_shader(id, (GLenum)type, variant, chosen);
    if (shader < XX_SH_ROLE_MAX) xx_shader_role[shader] = XX_SH_NONE;
    glShaderSource(shader, 1, &chosen, NULL);
    free(a);
    free(b);
    free(c);
}

#endif

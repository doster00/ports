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
    char *a = (char *)malloc(sizeof(head) + pos + 1);
    if (!a) { free(raw); return; }
    memcpy(a, head, sizeof(head) - 1);
    memcpy(a + sizeof(head) - 1, raw, pos + 1);
    free(raw);

    static unsigned seq;
    unsigned id = __atomic_add_fetch(&seq, 1, __ATOMIC_RELAXED);
    char log_a[1024] = {0}, log_b[1024] = {0};
    const char *chosen = a;
    char variant = 'A';
    char *b = NULL;
    unsigned changes = 0;
    if (!agg_try_compile((GLenum)type, a, log_a, sizeof(log_a))) {
        b = agg_fix_int_compares(a, &changes);
        if (b && agg_try_compile((GLenum)type, b, log_b, sizeof(log_b))) { chosen = b; variant = 'B'; }
        else { chosen = b ? b : a; variant = 'X'; }
    }
    printf("AGG_SHADER id=%u type=%s version=%d variant=%c int-fixes=%u len=%zu\n", id,
           type == GL_FRAGMENT_SHADER ? "frag" : "vert", version, variant, changes, strlen(chosen));
    if (variant != 'A') printf("AGG_SHADER_LOG id=%u A: %s\n", id, log_a);
    if (variant == 'X') printf("AGG_SHADER_LOG id=%u B: %s\n", id, log_b);
    agg_dump_shader(id, (GLenum)type, variant, chosen);
    if (shader < XX_SH_ROLE_MAX) xx_shader_role[shader] = XX_SH_NONE;
    glShaderSource(shader, 1, &chosen, NULL);
    free(a);
    free(b);
}

#endif

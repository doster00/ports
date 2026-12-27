"""Aplica UA_VIDEO_ALPHA no runtime/host/glhooks.c do pmunity (tag last-armhf). Uso: ua_host-videoalpha.py <glhooks.c>

Vídeo branco (Souldiers, 23/12/2026): o Hidden/VideoDecodeAndroid que o pmunity põe no unity_builtin_extra escreve
SV_Target0.w = _AlphaParam no passe RGBAExternal_To_RGBA, mas não declara _AlphaParam como propriedade (o
Hidden/VideoDecode do desktop, de onde vem o objeto, não tem). No modo RenderTexture do VideoPlayer o Unity Android não
define o uniforme -> 0 -> o RT do vídeo fica transparente e a RawImage mostra o fundo (branco no splash do Souldiers).
Com a opção (padrão; UA_VIDEO_ALPHA=0 desliga) o glShaderSource troca, só em fontes com samplerExternalOES,
"SV_Target0.w = _AlphaParam;" por "SV_Target0.w = 1.0;" (mesmo tamanho). Modos de câmera com alfa < 1 perdem a
transparência (o Souldiers não usa: os 4 VideoPlayer são RenderTexture com alfa 1). Idempotente."""
import sys
p = sys.argv[1]; s = open(p, encoding="utf-8").read()
if "UA_VIDEO_ALPHA" in s: print("ja aplicado"); sys.exit()
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a)
    s = s.replace(a, b)

rep("static void w_ShaderSource(unsigned shader, int count, const char *const *string, const int *length)\n{\n    if (!r_ShaderSource) return;\n",
'''// UA_VIDEO_ALPHA (default on): the video shader's alpha as 1 (see the port's src/ua_host-videoalpha.py)
static int g_video_alpha = -1;
static int video_alpha_on(void)
{
    if (g_video_alpha < 0) { const char *e = getenv("UA_VIDEO_ALPHA"); g_video_alpha = !(e && !strcmp(e, "0")); }
    return g_video_alpha;
}
static void w_ShaderSource(unsigned shader, int count, const char *const *string, const int *length)
{
    if (!r_ShaderSource) return;
    char *va_src = NULL;
    const char *va_one[1];
    if (video_alpha_on() && count > 0 && string) {
        size_t n = 0;
        for (int i = 0; i < count; i++)
            if (string[i]) n += length && length[i] >= 0 ? (size_t)length[i] : strlen(string[i]);
        static const char OLD[] = "SV_Target0.w = _AlphaParam;", NEW[] = "SV_Target0.w = 1.0;        ";
        char *j = malloc(n + 1);
        if (j) {
            size_t o = 0;
            for (int i = 0; i < count; i++) {
                if (!string[i]) continue;
                size_t l = length && length[i] >= 0 ? (size_t)length[i] : strlen(string[i]);
                memcpy(j + o, string[i], l); o += l;
            }
            j[o] = 0;
            char *q = strstr(j, "samplerExternalOES") ? strstr(j, OLD) : NULL;
            if (q) {
                for (; q; q = strstr(q, OLD)) memcpy(q, NEW, sizeof NEW - 1);
                static int logged;
                if (!logged++) fprintf(stderr, "[gl] video shader: alpha written as 1 (UA_VIDEO_ALPHA)\\n");
                va_src = j; va_one[0] = j; string = va_one; count = 1; length = NULL;
            } else free(j);
        }
    }
''')
# every return of the function frees the copy: wrap the body's tail
rep("    if (!g_dump && !g_override) { r_ShaderSource(shader, count, string, length); return; }\n    char path[600];\n",
    "    if (!g_dump && !g_override) { r_ShaderSource(shader, count, string, length); free(va_src); return; }\n    char path[600];\n")
rep("            r_ShaderSource(shader, 1, one, NULL);\n            free(src);\n            return;\n        }\n    }\n    r_ShaderSource(shader, count, string, length);\n}\n",
    "            r_ShaderSource(shader, 1, one, NULL);\n            free(src);\n            free(va_src);\n            return;\n        }\n    }\n    r_ShaderSource(shader, count, string, length);\n    free(va_src);\n}\n")
# the hook is registered when nothing else asked for it
rep("    g_proglog = getenv(\"UA_GL_PROGLOG\") && atoi(getenv(\"UA_GL_PROGLOG\")) > 0;\n",
    "    g_proglog = getenv(\"UA_GL_PROGLOG\") && atoi(getenv(\"UA_GL_PROGLOG\")) > 0;\n"
    "    int va_need = video_alpha_on() && !g_dump && !g_override;\n")
rep("    if (getenv(\"UA_SWAP_INTERVAL\") && *getenv(\"UA_SWAP_INTERVAL\")) {\n",
    "    if (va_need && !g_progcache && !g_proglog && (r_ShaderSource = (shader_source_fn)gl_real(L, A, \"glShaderSource\")))\n"
    "        g_shims[k++] = (so_shim){ \"glShaderSource\", (void *)w_ShaderSource };\n"
    "    if (getenv(\"UA_SWAP_INTERVAL\") && *getenv(\"UA_SWAP_INTERVAL\")) {\n")
open(p, "w", encoding="utf-8", newline="\n").write(s); print("aplicado")

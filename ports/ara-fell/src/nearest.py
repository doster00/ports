# UA_RENDER_FILTER=nearest: a janela menor (UA_RENDER_SIZE) e' ampliada sem borrar (pixel art). uso: nearest.py <runtime/host>
import sys
d = sys.argv[1]
for f, a in (('display.c', 'g_sfw == g_srw && g_sfh == g_srh ? GL_NEAREST : GL_LINEAR'), ('glpresent.c', 'g_rw == g_dw && g_rh == g_dh ? GL_NEAREST : GL_LINEAR')):
    p = d + '/' + f; s = open(p, encoding='utf-8').read(); assert s.count(a) == 1, f
    s = s.replace(a, '(' + a.split(' ?')[0] + ') || scale_nearest() ? GL_NEAREST : GL_LINEAR')
    i = s.index('#define GL_NEAREST 0x2600\n') + len('#define GL_NEAREST 0x2600\n')
    s = s[:i] + '''// UA_RENDER_FILTER=nearest: a smaller window enlarged pixel by pixel (pixel art at a whole multiple)
static int scale_nearest(void)
{
    static int v = -1;
    if (v < 0) { const char *e = getenv("UA_RENDER_FILTER"); v = e && !strcmp(e, "nearest"); }
    return v;
}
''' + s[i:]
    open(p, 'w', encoding='utf-8', newline='\n').write(s)
# as capturas (shot.req) sao lidas depois da ampliacao: fotografar a janela inteira, nao so o canto com o tamanho do quadro
import re
p = d + '/display.c'; s = open(p, encoding='utf-8').read()
s, n = re.subn(r'(\nvoid display_frame_rect\(int \*x, int \*y, int \*w, int \*h\)\n\{\n)', r'\1    if (g_srw && !g_sbars && !g_spanned && g_sstate == 1) { *x = *y = 0; *w = g_sdw; *h = g_sdh; return; }   // scaled over the whole surface\n', s)
assert n == 1; open(p, 'w', encoding='utf-8', newline='\n').write(s)

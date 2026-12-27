"""UA_PRESENT_THREAD together with UA_ASPECT, and UA_FRAME_LOG, for the armv7 ua_host (tag last-armhf). 24/12/2026.
uso (WSL): ua_host-presentaspect.py <runtime/host>   (idempotente; UA_FRAME_LOG vem do frames.c do clone portmaster-unity, port do Olija)
The present thread's blit covered the whole window, so upstream leaves it off with UA_ASPECT: here the frame goes to the picture's
rectangle (the same arithmetic as display_gpu_scale) and the window is cleared to black first (GLES clears whole, no tile load)."""
import sys, os, subprocess
H = sys.argv[1]
def sub(f, pairs, mark):
    p = os.path.join(H, f); s = open(p).read()
    if mark in s: print(f, "ja aplicado"); return
    for a, b in pairs:
        assert s.count(a) == 1, (f, s.count(a), a[:60]); s = s.replace(a, b)
    open(p, "w").write(s); print(f, "ok")
sub("glpresent.c", [
 ("    void (*ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);\n} D;",
  "    void (*ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);\n    void (*Clear)(GLbitfield), (*ClearColor)(float, float, float, float);\n} D;\n"
  "static int g_vx, g_vy, g_vw, g_vh, g_bars;       // UA_ASPECT: where the picture goes in the window, black around it"),
 ("        D.InvalidateFramebuffer(GL_DRAW_FRAMEBUFFER, 3, all);    // (the whole window is drawn: nothing of it loaded)\n",
  "        D.InvalidateFramebuffer(GL_DRAW_FRAMEBUFFER, 3, all);    // (the whole window is drawn: nothing of it loaded)\n"
  "        if (g_bars) { D.ClearColor(0, 0, 0, 1); D.Clear(GL_COLOR_BUFFER_BIT); }\n"),
 ("D.BlitFramebuffer(0, 0, g_rw, g_rh, 0, 0, g_dw, g_dh, GL_COLOR_BUFFER_BIT,\n                          g_rw == g_dw && g_rh == g_dh ? GL_NEAREST : GL_LINEAR);",
  "D.BlitFramebuffer(0, 0, g_rw, g_rh, g_vx, g_vy, g_vx + g_vw, g_vy + g_vh, GL_COLOR_BUFFER_BIT,\n                          g_rw == g_vw && g_rh == g_vh ? GL_NEAREST : GL_LINEAR);"),
 ("    g_rw = rw; g_rh = rh; g_dw = dw; g_dh = dh; g_win = w;\n",
  "    g_rw = rw; g_rh = rh; g_dw = dw; g_dh = dh; g_win = w;\n    g_vx = g_vy = g_bars = 0; g_vw = dw; g_vh = dh;\n"
  "    const char *asp = getenv(\"UA_ASPECT\");\n    if (asp && *asp && D.Clear && D.ClearColor) {        // (display_gpu_scale's rectangle)\n"
  "        int fw = dw, fh = (int)((double)dw * rh / rw + 0.5);\n        if (fh > dh) { fh = dh; fw = (int)((double)dh * rw / rh + 0.5); }\n"
  "        if (fw < dw - 1 || fh < dh - 1) { g_vw = fw; g_vh = fh; g_vx = (dw - fw) / 2; g_vy = (dh - fh) / 2; g_bars = 1; }\n"
  "        fprintf(stderr, \"[present] UA_ASPECT: the picture at %d,%d %dx%d of the %dx%d window\\n\", g_vx, g_vy, g_vw, g_vh, dw, dh);\n    }\n"),
 ("L(Flush); L(ReadPixels);", "L(Flush); L(ReadPixels); L(Clear); L(ClearColor);"),
], "g_bars")
sub("display_sdl.c", [
 ("if (!(asp && *asp) && !pt_driver)", "if (!pt_driver)"),
 ("if (!(asp && *asp) && pt_driver) {", "(void)asp;   // UA_ASPECT: glpresent.c places the picture\n        if (pt_driver) {"),
], "glpresent.c places the picture")
clone = os.path.expanduser("~/gk/portmaster-unity/runtime/host/frames.c"); s = open(os.path.join(H, "frames.c")).read()
if "UA_FRAME_LOG" not in s:
    assert open(clone + ".before-olija-flog").read() == s
    open(os.path.join(H, "frames.c"), "w").write(open(clone).read()); print("frames.c ok")
# jitwarm: a sonda de .cctor do Olija (clone portmaster-unity) tambem para o libmono do 2019.4.32f1 armv7: mesmo codigo (FNV dos 0x5c
# primeiros bytes igual), outro endereco (0x366f24). Prova: UA_JIT_WARM_CHECK=1 -> "0 static constructors ran inside them"
C = os.path.expanduser("~/gk/portmaster-unity/runtime/host/"); j = open(os.path.join(H, "jitwarm.c")).read()
if "0x366f24" not in j:
    assert open(C + "jitwarm.c.before-olija-probe").read() == j
    n = open(C + "jitwarm.c").read()
    a = "|| (uintptr_t)ci != bias + 0x367b1c) return 0;"; b = "(const unsigned char *)bias + 0x367b1c;"
    assert n.count(a) == 1 and n.count(b) == 1
    n = n.replace(a, "|| ((uintptr_t)ci != bias + 0x367b1c && (uintptr_t)ci != bias + 0x366f24)) return 0;   // (0x366f24: 2019.4.32f1's)").replace(b, "(const unsigned char *)ci;")
    open(os.path.join(H, "jitwarm.c"), "w").write(n); open(os.path.join(H, "jitwarm.h"), "w").write(open(C + "jitwarm.h").read()); print("jitwarm ok")
# jitwarm: os metodos em espera de .cctor eram retomados 1 quadro em cada 30 (4 ms): ~750 metodos levavam ~12 min. Aqui, 1 em cada 3.
j = open(os.path.join(H, "jitwarm.c")).read()
if "g_frame % 3 == 0" not in j:
    for a, b in (("(!g_wait_n || g_frame % 30))) return;", "(!g_wait_n || g_frame % 3))) return;"), ("warm_step(now() + g_budget, g_frame % 30 == 0);", "warm_step(now() + g_budget, g_frame % 3 == 0);")):
        assert j.count(a) == 1, a; j = j.replace(a, b)
    open(os.path.join(H, "jitwarm.c"), "w").write(j); print("jitwarm retomada ok")

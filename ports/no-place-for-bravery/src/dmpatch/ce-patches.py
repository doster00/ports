#!/usr/bin/env python3
"""Patches do Chained Echoes sobre ~/sw/droidplay-core (idempotentes, tudo atrás de variáveis DM_CE_*; sem elas o host age igual).
Uso: python3 ce-patches.py ~/sw/droidplay-core"""
import sys, os
root = sys.argv[1]
P = [
 # 1) DM_CE_TEXSTAT=1: uma linha por imagem de textura >= 1 MB (formato NVN/Vulkan, conversão BC, flags) para saber o que ocupa a GPU
 ("dm/android/gfx_vk.c",
  "v->conv = conv; v->px = px; v->aspect = aspect_of(f);\n",
  "v->conv = conv; v->px = px; v->aspect = aspect_of(f);\n"
  "    { static int ts = -1; if (ts < 0) { const char *e = getenv(\"DM_CE_TEXSTAT\"); ts = e && *e == '1'; }\n"
  "      if (ts && (uint64_t)t->d.width * t->d.height * 4 >= (1u << 20)) LOG(\"[ce-tex] ser=%llu %ux%u lv%u nvn=%#x vk_src=%d vk=%d conv=%d nvflags=%#x target=%d\", (unsigned long long)t->serial, t->d.width, t->d.height, t->d.levels, t->d.format, nf, f, conv, t->d.flags, t->d.target); }\n"),
]
for f, old, new in P:
    p = os.path.join(root, f); s = open(p).read()
    if new in s: print("ja aplicado:", f); continue
    if s.count(old) != 1: sys.exit("ancora nao unica em %s (%d)" % (f, s.count(old)))
    open(p, "w").write(s.replace(old, new)); print("aplicado:", f)

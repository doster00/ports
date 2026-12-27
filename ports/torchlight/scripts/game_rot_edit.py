#!/usr/bin/env python3
"""TL1 rotate (jogo): com TL1_ROTATE=90|270 e janela SDL em retrato (ou TL1_ROTATE_FORCE=1), o jogo vê o tamanho em paisagem.
Uso: python3 game_rot_edit.py ~/work/torchlight-recomp"""
import sys, pathlib
r = pathlib.Path(sys.argv[1]) / "src"
HELP = '''
// TL1 rotate: painel em retrato girado pela OGRE (ver scripts/ogre_rot_edit.py do port torchlight1)
static inline void Tl1RotSize(int& w, int& h) {
  const char* e = std::getenv("TL1_ROTATE");
  if (!e || (std::strcmp(e, "90") && std::strcmp(e, "270"))) return;
  const char* f = std::getenv("TL1_ROTATE_FORCE");
  if (h > w || (f && *f == '1')) std::swap(w, h);
}
'''
def edit(p, pairs):
    s = p.read_text()
    if "TL1 rotate" in s: print("já:", p); return
    for a, b in pairs:
        assert a in s, (p, a); s = s.replace(a, b, 1)
    p.write_text(s, newline="\n"); print("ok:", p)
edit(r / "platform/platform_sdl.cpp", [
    ("#include", "#include <cstdlib>\n#include <cstring>\n#include <utility>\n#include"),
    ("bool FindGameWindow(", HELP + "\nbool FindGameWindow("),
    ("  SDL_GetWindowSizeInPixels(game, &w, &h);\n", "  SDL_GetWindowSizeInPixels(game, &w, &h);\n  Tl1RotSize(w, h);  // TL1 rotate\n"),
])
edit(r / "torchlight_app.h", [
    ("    torchlight::live::OnWindowPixelSizeChanged(pixel_width, pixel_height);",
     """    {  // TL1 rotate: painel em retrato -> tamanho em paisagem
      const char* e = std::getenv("TL1_ROTATE");
      const char* f = std::getenv("TL1_ROTATE_FORCE");
      if (e && (!std::strcmp(e, "90") || !std::strcmp(e, "270")) &&
          (pixel_height > pixel_width || (f && *f == '1')))
        std::swap(pixel_width, pixel_height);
    }
    torchlight::live::OnWindowPixelSizeChanged(pixel_width, pixel_height);"""),
])

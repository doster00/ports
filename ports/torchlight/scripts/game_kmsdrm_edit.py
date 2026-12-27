"""torchlight-recomp: ramo kmsdrm (dArkOS) no módulo Linux. Idempotente.
A janela do jogo é a do SDL em kmsdrm (OpenGL ES, ver rexglue-tl1-kmsdrm.patch); o contexto EGL do SDL
(GBM) fica corrente e a OGRE (patch ogre-tl1-kmsdrm-current-context) o adota; SDL_GL_SwapWindow faz o flip.
Uso: python3 game_kmsdrm_edit.py <checkout do torchlight-recomp>"""
import sys, pathlib
R = pathlib.Path(sys.argv[1]) / "src/platform"
def edit(rel, pairs):
    p = R / rel; s = p.read_text()
    if "TL1 kmsdrm" in s: return
    for old, new in pairs:
        assert s.count(old) == 1, (rel, old[:70])
        s = s.replace(old, new)
    p.write_text(s)

edit("platform.h", [(
"kCocoa = 4, kAndroid = 5 };",
"kCocoa = 4, kAndroid = 5, kKmsdrm = 6 };  // TL1 kmsdrm: window = SDL_Window*")])

edit("platform_sdl.cpp", [(
"    case NativeWindow::kAndroid: return \"android\";",
"    case NativeWindow::kAndroid: return \"android\";\n    case NativeWindow::kKmsdrm: return \"kmsdrm\";  // TL1 kmsdrm")])

edit("platform_linux.cpp", [
("""bool NativeGameWindow(SDL_Window* game, NativeWindow& window) {
  SDL_PropertiesID props = SDL_GetWindowProperties(game);
  window = NativeWindow();
  if (VideoDriver() == "wayland") {""",
"""namespace {
// TL1 kmsdrm: o contexto GLES do SDL (EGL sobre GBM) que a OGRE adota, e a troca de quadros dele.
SDL_Window* g_kms_window = nullptr;
SDL_GLContext g_kms_context = nullptr;
void KmsSwap(void* window) {
  auto* w = static_cast<SDL_Window*>(window);
  if (SDL_GL_GetCurrentWindow() != w) SDL_GL_MakeCurrent(w, g_kms_context);
  SDL_GL_SwapWindow(w);
}
}  // namespace

bool NativeGameWindow(SDL_Window* game, NativeWindow& window) {
  SDL_PropertiesID props = SDL_GetWindowProperties(game);
  window = NativeWindow();
  if (VideoDriver() == "kmsdrm") {  // TL1 kmsdrm
    window.system = NativeWindow::kKmsdrm;
    window.window = uint64_t(uintptr_t(game));
    return true;
  }
  if (VideoDriver() == "wayland") {"""),
("""  if (current && (std::strcmp(current, "x11") == 0 || std::strcmp(current, "wayland") == 0)) {""",
"""  if (current && (std::strcmp(current, "x11") == 0 || std::strcmp(current, "wayland") == 0 ||
                  std::strcmp(current, "kmsdrm") == 0)) {"""),
("""bool HasDisplay() { return std::getenv("DISPLAY") || std::getenv("WAYLAND_DISPLAY"); }""",
"""bool HasDisplay() {
  return std::getenv("DISPLAY") || std::getenv("WAYLAND_DISPLAY") || std::getenv("TL1_EGL_KMSDRM");
}"""),
("""std::vector<std::pair<std::string, std::string>> OgreWindowParams(const NativeWindow& window) {
  if (window.system == NativeWindow::kWayland) {""",
"""std::vector<std::pair<std::string, std::string>> OgreWindowParams(const NativeWindow& window) {
  if (window.system == NativeWindow::kKmsdrm) {
    // TL1 kmsdrm: contexto GLES do SDL corrente nesta thread; a OGRE o adota (currentGLContext).
    setenv("TL1_EGL_KMSDRM", "1", 0);
    auto* sdl = reinterpret_cast<SDL_Window*>(uintptr_t(window.window));
    if (!g_kms_context || g_kms_window != sdl) {
      g_kms_window = sdl;
      g_kms_context = SDL_GL_CreateContext(sdl);
      if (!g_kms_context) std::fprintf(stderr, "kmsdrm: SDL_GL_CreateContext: %s\\n", SDL_GetError());
    }
    SDL_GL_MakeCurrent(sdl, g_kms_context);
    return {{"currentGLContext", "true"},
            {"externalSwapFn", std::to_string(uintptr_t(&KmsSwap))},
            {"externalSwapArg", std::to_string(window.window)}};
  }
  if (window.system == NativeWindow::kWayland) {"""),
])
print("ok")

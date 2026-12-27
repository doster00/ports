"""Ajuste local do SDK ReXGlue p/ dArkOS (kmsdrm): SDL3 com KMSDRM+GLES e janela OpenGL ES no kmsdrm.
Uso: python3 sdk_kmsdrm_edit.py <checkout do rexglue-sdk>. Idempotente."""
import sys, pathlib
root = pathlib.Path(sys.argv[1])
t = root / "thirdparty/CMakeLists.txt"
s = t.read_text()
BLOCK = ('# TL1 kmsdrm (dArkOS): OpenGL ES por EGL sobre GBM, sem X11/Wayland\n'
         'if(UNIX AND NOT APPLE AND NOT ANDROID)\n'
         '    set(SDL_OPENGLES ON CACHE BOOL "" FORCE)\n'
         '    set(SDL_KMSDRM ON CACHE BOOL "" FORCE)\n'
         '    set(SDL_KMSDRM_SHARED OFF CACHE BOOL "" FORCE)\n'
         'endif()\n'
         'set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)\n')
s = s.replace(BLOCK, "")  # versão antiga caía dentro de um else() do patch sdl-software-renderer
anchor = "# Disable dummy drivers"
assert s.count(anchor) == 1
s = s.replace(anchor, BLOCK + "\n" + anchor)
t.write_text(s)
w = root / "src/ui/window_sdl.cpp"
s = w.read_text()
if "TL1 kmsdrm" not in s:
    old = "  sdl_window_ = SDL_CreateWindow(GetTitle().c_str(), initial_width, initial_height, flags);"
    new = ("#if REX_PLATFORM_LINUX\n"
           "  // TL1 kmsdrm: sem servidor gráfico só há janela GL; OpenGL ES 3 para a OGRE (GLES2 RS).\n"
           "  if (const char* drv = SDL_GetCurrentVideoDriver(); drv && std::strcmp(drv, \"kmsdrm\") == 0) {\n"
           "    flags = SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN;\n"
           "    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);\n"
           "    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);\n"
           "    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);\n"
           "    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);\n"
           "    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);\n"
           "  }\n"
           "#endif\n" + old)
    assert s.count(old) == 1
    s = s.replace(old, new)
    w.write_text(s)
x = root / "src/kernel/xam/xam_ui.cpp"
s = x.read_text()
if "TL1_KEYBOARD_TEXT" not in s:
    # Sem teclado físico a caixa ImGui é inútil: com TL1_KEYBOARD_TEXT, responde sem diálogo
    # com esse texto (ou o texto padrão do jogo, se a variável estiver vazia).
    old = "  if (REXCVAR_GET(headless)) {\n    auto run = [default_text, buffer, buffer_length, buffer_size]() -> X_RESULT {\n"
    new = ("  const char* tl1_text = std::getenv(\"TL1_KEYBOARD_TEXT\");\n"
           "  if (REXCVAR_GET(headless) || tl1_text) {\n"
           "    auto run = [default_text, buffer, buffer_length, buffer_size, tl1_text]() -> X_RESULT {\n"
           "      if (tl1_text && *tl1_text) {\n"
           "        rex::string::copy_and_swap_truncating(buffer, rex::string::to_utf16(tl1_text), buffer_length);\n"
           "        return X_ERROR_SUCCESS;\n"
           "      }\n")
    assert s.count(old) == 1
    s = s.replace(old, new)
    if "#include <cstdlib>" not in s:
        s = "#include <cstdlib>\n" + s
    x.write_text(s)
s = x.read_text()
if "TL1 OSK" not in s:
    # Teclado na tela: grade de teclas navegável pelo controle no lugar do InputText.
    old = """      if (first_draw) {
        ImGui::SetKeyboardFocusHere();
      }
      if (ImGui::InputText("##body", text_buffer_.data(), text_buffer_.size(),
                           ImGuiInputTextFlags_EnterReturnsTrue)) {
        text_ = std::string(text_buffer_.data(), text_buffer_.size());
        cancelled_ = false;
        ImGui::CloseCurrentPopup();
        Close();
      }
"""
    new = """      // TL1 OSK: sem teclado físico, letras escolhidas pelo direcional e A.
      ImGui::Text("%s_", text_buffer_.data());
      ImGui::Spacing();
      {
        static const char* kRows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
        const ImVec2 key(44, 44);
        for (int r = 0; r < 4; ++r) {
          for (const char* c = kRows[r]; *c; ++c) {
            if (c != kRows[r]) ImGui::SameLine();
            char label[2] = {(osk_lower_ && *c >= 'A' && *c <= 'Z') ? char(*c + 32) : *c, 0};
            if (ImGui::Button(label, key)) OskAppend(label[0]);
            if (first_draw && r == 1 && c == kRows[1]) ImGui::SetItemDefaultFocus();
          }
        }
        if (ImGui::Button(osk_lower_ ? "ABC" : "abc", ImVec2(96, 44))) osk_lower_ = !osk_lower_;
        ImGui::SameLine();
        if (ImGui::Button("Space", ImVec2(150, 44))) OskAppend(' ');
        ImGui::SameLine();
        if (ImGui::Button("Del", ImVec2(96, 44))) {
          size_t n = std::strlen(text_buffer_.data());
          if (n) text_buffer_[n - 1] = 0;
        }
      }
      ImGui::Spacing();
"""
    assert s.count(old) == 1, "OSK anchor"
    s = s.replace(old, new)
    s = s.replace("""      if (ImGui::Button("OK")) {
        text_ = std::string(text_buffer_.data(), text_buffer_.size());""",
                  """      if (ImGui::Button("OK", ImVec2(96, 44))) {
        text_ = std::string(text_buffer_.data());""")
    s = s.replace("""      if (ImGui::Button("Cancel")) {""", """      if (ImGui::Button("Cancel", ImVec2(96, 44))) {""")
    old2 = """ private:
  bool has_opened_ = false;
  std::string title_;
  std::string description_;
  std::string default_text_;"""
    new2 = """ private:
  void OskAppend(char ch) {
    size_t n = std::strlen(text_buffer_.data());
    if (n + 1 < text_buffer_.size() && n + 1 < max_length_) {
      text_buffer_[n] = ch;
      text_buffer_[n + 1] = 0;
    }
  }
  bool osk_lower_ = false;
  bool has_opened_ = false;
  std::string title_;
  std::string description_;
  std::string default_text_;"""
    assert s.count(old2) == 1, "OSK private"
    s = s.replace(old2, new2)
    if "#include <cstring>" not in s:
        s = "#include <cstring>\n" + s
    x.write_text(s)
print("ok", root)

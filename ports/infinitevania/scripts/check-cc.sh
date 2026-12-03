#!/bin/bash
for c in arm-linux-gnueabihf-gcc arm-linux-gnueabihf-gcc-14 arm-linux-gnueabihf-gcc-13 clang zig; do command -v $c && $c --version 2>/dev/null | head -1; done
ls /usr/arm-linux-gnueabihf/lib 2>/dev/null | head -3
ls ~/gk/portmaster-unity/runtime/host/*.c | head -50 | xargs -n1 basename | tr '\n' ' '
echo; grep -rn "SDL_GL_SwapWindow\|eglSwapBuffers" ~/gk/portmaster-unity/runtime/host/*.c | cut -c1-160 | head -12

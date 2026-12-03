#!/bin/bash
cd ~/gk/portmaster-unity/runtime/host
sed -n 1,60p display_sdl.c | cut -c1-200
grep -n "dlopen\|dlsym\|SDL_GL_SetSwapInterval\|swap interval" display_sdl.c display.c | cut -c1-180 | head -20

#!/bin/bash
echo '=== PORTMASTER ==='
find /opt /roms/ports/PortMaster -maxdepth 5 \( -iname '*weston*' -o -iname '*mesa*' -o -name control.txt -o -name dmengine \) 2>/dev/null | head -70
echo '=== GRAPHICS ==='
ldconfig -p | grep -E 'lib(EGL|GLES|GLX|X11|wayland|SDL2|Mali|mali)'
echo '=== COMPILERS ==='
gcc --version | head -1
echo '=== DISPLAY ==='
ls -l /dev/dri
cat /sys/class/drm/card0-*/status
echo '=== PACKAGES ==='
dpkg-query -W '*weston*' '*xwayland*' '*xvfb*' '*sdl*' 2>/dev/null

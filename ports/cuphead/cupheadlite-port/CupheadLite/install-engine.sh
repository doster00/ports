#!/bin/bash
# Instala o motor (Qt6 WebEngine via PyQt6) no Debian do console. Precisa de internet e sudo. Rode UMA vez.
set -eu
cd -- "$(dirname -- "$0")"
sudo apt-get update
sudo apt-get install -y --no-install-recommends python3-pyqt6.qtwebengine
# O firmware removeu libGL/libGLX/libGLdispatch (e a libwayland-egl e do Mali, sem simbolos Wayland).
# Extrai as reais so para esta pasta (/roms e exFAT: sem symlinks, entao copia com o nome do soname).
mkdir -p syslibs/_d && cd syslibs/_d
apt-get download libgl1:arm64 libglx0:arm64 libglvnd0:arm64 libwayland-egl1:arm64
for d in *.deb; do dpkg -x "$d" . 2>/dev/null || true; done
L=usr/lib/aarch64-linux-gnu
cp "$L"/libGL.so.1.* ../libGL.so.1; cp "$L"/libGLX.so.0.* ../libGLX.so.0
cp "$L"/libGLdispatch.so.0.* ../libGLdispatch.so.0; cp "$L"/libwayland-egl.so.1.* ../libwayland-egl.so.1
cd .. && rm -rf _d
echo "pronto: syslibs/ + PyQt6 WebEngine"

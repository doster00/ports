#!/bin/bash
# Extrai .so e assets do APK do usuário para a área de trabalho no WSL (nunca distribuir)
set -eu
apk=/mnt/c/Users/usuario/Downloads/rush-rally-origins-mod_1.121-apkvision.apk
g=/home/usuario/rush-rally-origins-work/gamedata
mkdir -p $g
cd $g
[ -d lib ] || unzip -q -o "$apk" 'lib/*' 'assets/*'
ls -la lib/arm64-v8a
chmod 644 lib/arm64-v8a/*.so; sha256sum lib/arm64-v8a/*.so
du -sh assets; ls assets | head -40; ls assets | wc -l
command -v aarch64-linux-gnu-gcc clang zig readelf aarch64-linux-gnu-readelf llvm-readelf || true
ls /home/usuario/nsmbw/ 2>/dev/null | head

#!/bin/bash
# cfgpgo.sh gen|use : configura e compila o NSMBW vgx com PGO (instrumentado ou usando o perfil)
# Opcionais: PGO_SUFFIX (sufixo dos diretórios de build), PGO_PROFILE (perfil .profdata),
# PGO_EXTRA (flags a mais, ex.: -DMKW_GUEST_FLAT_FIXED_PAGE_SIZE=1).
set -e
MODE=$1
cd $HOME/nsmbw/base-vgx
R=$HOME/nsmbw/pgo/resdir
if [ "$MODE" = gen ]; then
  B=$HOME/nsmbw/build-a64-pgogen$PGO_SUFFIX
  PF="-fprofile-generate -resource-dir=$R"
  LF="-fuse-ld=lld -fprofile-generate -resource-dir=$R"
else
  B=$HOME/nsmbw/build-a64-pgouse$PGO_SUFFIX
  P=${PGO_PROFILE:-$HOME/nsmbw/pgo/nsmbw.profdata}
  PF="-fprofile-use=$P -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date -Wno-backend-plugin -fsplit-machine-functions -ffunction-sections"
  LF="-fuse-ld=lld -fprofile-use=$P -Wl,-z,keep-text-section-prefix"
fi
PF="$PF $PGO_EXTRA"
nice -n 19 cmake -S runtime -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$HOME/nsmbw/cross/aarch64-trixie.cmake -DNSMBW_VGX=ON \
  "-DCMAKE_C_FLAGS=$PF" "-DCMAKE_CXX_FLAGS=$PF" "-DCMAKE_EXE_LINKER_FLAGS=$LF" \
  -DAURORA_DAWN_PROVIDER=package -DAURORA_DAWN_PACKAGE_URL=file://$HOME/nsmbw/src/dawn-pkg/dawn.tgz -DAURORA_DAWN_PACKAGE_URL_HASH=SHA256=2415e253d46f91b2d72fc73bf6055fb31b98b67c773dc546e1991b1cf019732f -DMKW_TRANSLATED_COMPILE_JOBS=4 -DNSMBW_GAME_ID=SMNE01 \
  -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_KMSDRM=ON -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_PIPEWIRE=OFF -DSDL_PULSEAUDIO=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_ALSA=ON \
  -DSDL_OPENGL=OFF -DSDL_OPENGLES=ON -DSDL_VULKAN=OFF -DSDL_LIBUDEV=ON -DSDL_DBUS=OFF -DSDL_IBUS=OFF \
  > $HOME/nsmbw/cfg-pgo-$MODE$PGO_SUFFIX.log 2>&1 || { tail -40 $HOME/nsmbw/cfg-pgo-$MODE$PGO_SUFFIX.log; exit 1; }
tail -2 $HOME/nsmbw/cfg-pgo-$MODE$PGO_SUFFIX.log
cd $B
start=$(date +%s)
nice -n 10 ninja -j8 WiiCompiled > $HOME/nsmbw/build-pgo-$MODE$PGO_SUFFIX.log 2>&1 || { grep -m5 -B2 -A8 "error" $HOME/nsmbw/build-pgo-$MODE$PGO_SUFFIX.log; exit 1; }
echo "build $MODE ok em $(( ($(date +%s)-start)/60 )) min"
ls -l $B/WiiCompiled; md5sum $B/WiiCompiled

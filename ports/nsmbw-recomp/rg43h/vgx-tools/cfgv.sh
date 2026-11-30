#!/bin/bash
set -e
cd $HOME/nsmbw/base-vgx
B=$HOME/nsmbw/build-a64-vgx
nice -n 19 cmake -S runtime -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$HOME/nsmbw/cross/aarch64-trixie.cmake -DNSMBW_VGX=ON \
  -DAURORA_DAWN_PROVIDER=package -DAURORA_DAWN_PACKAGE_URL=file://$HOME/nsmbw/src/dawn-pkg/dawn.tgz -DAURORA_DAWN_PACKAGE_URL_HASH=SHA256=2415e253d46f91b2d72fc73bf6055fb31b98b67c773dc546e1991b1cf019732f -DMKW_TRANSLATED_COMPILE_JOBS=3 -DNSMBW_GAME_ID=SMNE01 \
  -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_KMSDRM=ON -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_PIPEWIRE=OFF -DSDL_PULSEAUDIO=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_ALSA=ON \
  -DSDL_OPENGL=OFF -DSDL_OPENGLES=ON -DSDL_VULKAN=OFF -DSDL_LIBUDEV=ON -DSDL_DBUS=OFF -DSDL_IBUS=OFF \
  > $HOME/nsmbw/cfg-vgx.log 2>&1 || { tail -40 $HOME/nsmbw/cfg-vgx.log; exit 1; }
grep -i -E "error|imgui|AURORA_ENABLE_GX|warning" $HOME/nsmbw/cfg-vgx.log | head -20
tail -3 $HOME/nsmbw/cfg-vgx.log

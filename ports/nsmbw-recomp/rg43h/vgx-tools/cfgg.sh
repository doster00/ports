cd $HOME/nsmbw/base-gles
B=$HOME/nsmbw/build-a64-gles
nice -n 19 cmake -S runtime -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$HOME/nsmbw/cross/aarch64-trixie.cmake \
  -DMKW_TRANSLATED_COMPILE_JOBS=3 -DNSMBW_GAME_ID=SMNE01 -DAURORA_ENABLE_GX=ON \
  -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_KMSDRM=ON -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_PIPEWIRE=OFF -DSDL_PULSEAUDIO=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_ALSA=ON \
  -DSDL_OPENGL=OFF -DSDL_OPENGLES=ON -DSDL_VULKAN=OFF -DSDL_LIBUDEV=ON -DSDL_DBUS=OFF -DSDL_IBUS=OFF \
  > $HOME/nsmbw/cfg-gles.log 2>&1; echo "cmake rc=$?"
grep -n -i -E "CMake Error|error:" $HOME/nsmbw/cfg-gles.log | head -20
tail -5 $HOME/nsmbw/cfg-gles.log

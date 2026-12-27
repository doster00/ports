#!/bin/bash
cat /etc/os-release | head -3
nproc; free -g; df -h ~ /mnt/d | tail -2
for t in gcc g++ clang clang-18 clang-19 clang-20 ld.lld python3 pip3 sdl2-config pkg-config qemu-aarch64 qemu-aarch64-static aarch64-linux-gnu-gcc git podman; do printf "%s: " $t; command -v $t || echo -; done
python3 --version
ls -d ~/work/sysroot-trixie-arm64 2>&1
dpkg --print-foreign-architectures
echo DISPLAY=$DISPLAY WAYLAND=$WAYLAND_DISPLAY
dpkg -l | grep -E "libsdl2-dev|libavcodec-dev|mesa-utils|libgl-dev|libopenal" | awk '{print $2,$3}'

R=~/nsmbw/sysroot-trixie-arm64
ls $R $R/usr/bin 2>/dev/null | head -40
find $R/usr/lib -maxdepth 3 \( -name "libSDL2*.so*" -o -name "libEGL*.so*" -o -name "libgallium*" -o -name "swrast_dri.so" -o -name "libGLESv2*" -o -name "libLLVM*" -o -name "libgbm*" \) | head -30
for d in ~/estudo ~/fzrun ~/fzerogx ~/work ~/uga ~/gk ~/um; do echo "== $d"; ls $d | head -12; done
cat /proc/sys/fs/binfmt_misc/qemu-aarch64 2>/dev/null | head -5
dpkg --print-foreign-architectures; dpkg -l | grep -E "debootstrap|mmdebstrap|xvfb|mesa" | awk '{print $2,$3}' | head
find ~ -maxdepth 5 -type d \( -iname "*rootfs*" -o -iname "*arm64*" -o -iname "*aarch64*" \) -not -path "*/Arch-R/*" 2>/dev/null | head -30
sudo -n true && echo sudo-ok || echo sudo-senha

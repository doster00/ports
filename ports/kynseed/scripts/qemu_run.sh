# WSL: aarch64 smoke test with qemu-user + a Debian arm64 sysroot (same Mono 6.12 as PortMaster). usage: qemu_run.sh <seconds> <outdir>
P=/mnt/d/Projetos/ports/kynseed; W=~/work/kynseed; R=$W/run; S=~/work/sysroot-trixie-arm64-psy; OUT=$2; mkdir -p $OUT
cp -f $P/build/patched/* $P/build/libs/* $R/; mkdir -p $R/native_arm; cp $P/build/out/native/libkynnative.aarch64.so $R/native_arm/libkynnative.so
M=$W/monoarm; cd $R
export MONO_PATH=$M/lib/mono/4.5:$M/lib/mono/4.5/Facades MONO_CFG_DIR=$M/etc MONO_GC_PARAMS="major=marksweep-conc,nursery-size=16m"
export KYN_ROOT=$R KYN_LOG=1 KYN_SCREEN=640x480 ALSOFT_DRIVERS=null LIBGL_ALWAYS_SOFTWARE=1 SDL_VIDEODRIVER=x11
export QEMU_SET_ENV=LD_LIBRARY_PATH=$R/native_arm:$M/lib,LD_PRELOAD=$R/native_arm/libkynnative.so
unset WAYLAND_DISPLAY PULSE_SERVER LD_LIBRARY_PATH
timeout -k 3 $1 xvfb-run -a -s "-screen 0 640x480x24" qemu-aarch64 -L $S $M/bin/mono-sgen --ffast-math -O=all Kynseed.exe > $OUT/log.txt 2>&1
tail -${TAIL:-25} $OUT/log.txt

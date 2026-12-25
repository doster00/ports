# WSL test run. usage: wsl_run.sh <seconds> <outdir> [x64|arm]   env passes through (KYN_*)
T=${1:-60}; OUT=${2:-/tmp/kynrun}; ARCH=${3:-x64}
P=/mnt/d/Projetos/ports/kynseed; W=~/work/kynseed; R=$W/run; mkdir -p $R $OUT
for f in Audio Content Data Graphics PlaceholderGraphics Shaders; do ln -sfn $W/gog/$f $R/$f; done
cp -f $W/gog/checksum.txt $W/gog/*.config $W/gog/{NAudio,NAudio.Vorbis,NVorbis,Newtonsoft.Json,Magick.NET-Q16-AnyCPU,Magick.NET.Core}.dll $R/
cp -f $P/build/patched/* $P/build/libs/* $R/
export KYN_ROOT=$R KYN_LOG=${KYN_LOG:-1}
cd $R; rm -f Error.txt
export LIBGL_ALWAYS_SOFTWARE=1 KYN_SCREEN=${KYN_SCREEN:-640x480} ALSOFT_DRIVERS=${ALSOFT_DRIVERS:-null}
if [ $ARCH = x64 ]; then
  mkdir -p $R/native; cp $P/build/out/native/libkynnative.x86_64.so $R/native/libkynnative.so
  M=$W/monox64/usr; export MONO_PATH=$M/lib/mono/4.5 MONO_CFG_DIR=$W/monox64/etc
  export LD_LIBRARY_PATH=$R/native:$W/openal/usr/lib/x86_64-linux-gnu
  RUN="env LD_PRELOAD=$R/native/libkynnative.so $M/bin/mono-sgen ${MONO_ARGS} Kynseed.exe"
fi
XS=$KYN_SCREEN; [ -n "$AUTO" ] && unset KYN_SCREEN   # AUTO=1: the game asks SDL for the screen, as on the console
unset WAYLAND_DISPLAY PULSE_SERVER; export SDL_VIDEODRIVER=x11
xvfb-run -a -s "-screen 0 ${XS}x24" bash -c '
  '"$RUN"' >'$OUT'/log.txt 2>&1 & PID=$!
  t=0; while [ $t -lt '$T' ] && kill -0 $PID 2>/dev/null; do sleep 5; t=$((t+5));
    [ $((t%'${SHOT:-15}')) = 0 ] && import -window root '$OUT'/s$t.png 2>/dev/null && xwininfo -root -tree > '$OUT'/win.txt; done
  [ -n "'"$KEEPSTACK"'" ] && kill -QUIT $PID && sleep 3
  grep -E "VmHWM|VmRSS" /proc/$PID/status; kill $PID; sleep 1; kill -9 $PID 2>/dev/null'
tail -${TAIL:-40} $OUT/log.txt; [ -f Error.txt ] && cat Error.txt

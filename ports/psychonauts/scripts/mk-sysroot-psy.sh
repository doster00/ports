#!/bin/bash
# Sysroot Debian trixie arm64 (dArkOS = trixie) para o Psychonauts (fase 4, plataforma Linux).
# Separado do sysroot do Torchlight 1 (~/work/sysroot-trixie-arm64) para não mexer nele.
# Acrescenta SDL2, FFmpeg (libavformat/libavcodec/libavutil), OpenAL-soft e Vorbis.
set -e
S=${PSY_SYSROOT:-$HOME/work/sysroot-trixie-arm64-psy}
if [ -f $S/usr/include/SDL2/SDL.h ] && [ -f $S/usr/include/libavcodec/avcodec.h ] && [ -f $S/usr/include/AL/al.h ]; then
  echo "sysroot já existe: $S"; exit 0
fi
rm -rf $S
mmdebstrap --mode=unshare --variant=extract --architectures=arm64 \
  --include=libc6-dev,libstdc++-14-dev,libgcc-14-dev,linux-libc-dev,zlib1g-dev,libdrm-dev,libgbm-dev,libegl-dev,libgles-dev,libsdl2-dev,libavformat-dev,libavcodec-dev,libavutil-dev,libswresample-dev,libopenal-dev,libvorbis-dev,libogg-dev \
  trixie $S.tar http://deb.debian.org/debian
mkdir -p $S && chmod u+w $S
tar --no-same-owner --no-same-permissions --no-overwrite-dir --delay-directory-restore -xf $S.tar -C $S --exclude="./dev/*" && rm $S.tar
for d in lib bin sbin; do [ -e $S/$d ] || ln -s usr/$d $S/$d; done
cd $S && find . -xtype l -lname '/*' | while read l; do t=$(readlink "$l"); ln -sfn "$S$t" "$l"; done
ls $S/usr/include/SDL2/SDL.h $S/usr/include/libavcodec/avcodec.h $S/usr/include/AL/al.h $S/usr/include/vorbis/vorbisfile.h
echo OK

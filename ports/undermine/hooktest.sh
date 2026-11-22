#!/bin/bash
T=$(mktemp -d); GAMEDIR=$T/port; GD=$T/gamedata; mkdir -p $GAMEDIR/lib $GD
cp /mnt/c/Users/$USER/Downloads/fmodstudioapi20107android.tar.gz $GD/
. <(tr -d '\r' < /mnt/d/Projetos/ports/undermine/hooks/post_install.sh)
ls -la $GAMEDIR/lib $GAMEDIR/fmod-lib
file $GAMEDIR/lib/libfmodstudio.so
rm -rf $T

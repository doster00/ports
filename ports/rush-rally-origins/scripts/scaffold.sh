#!/bin/bash
set -eu
src=/home/usuario/estudo/AI-Port-Arm/nextos_ports_android-master
stage=/home/usuario/rush-rally-origins-work/framework
mkdir -p "$stage"
cp -a "$src/core" "$src/template" "$src/tools" "$src/LICENSE" "$src/NOTICE" "$stage/"
git -C /home/usuario/estudo/AI-Port-Arm rev-parse HEAD
bash "$stage/tools/new-port.sh" /mnt/c/Users/usuario/Downloads/rush-rally-origins-mod_1.121-apkvision.apk rushrallyorigins

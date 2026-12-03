#!/bin/bash
# extrai so o bhd.exe (e dlls da raiz) do instalador GOG e compara com os hashes da recomp
SETUP="/mnt/c/Users/usuario/Downloads/resident_evil_hd_remaster_85280/setup_resident_evil_hd_remaster_1.0_gog_(85280).exe"
OUT=~/re1-hd-gog; mkdir -p $OUT; cd $OUT
innoextract -l "$SETUP" 2>&1 | grep -v -i "nativePC/" | head -40
innoextract -l "$SETUP" 2>&1 | tail -2
innoextract -e -q -I app/bhd.exe -I bhd.exe -d $OUT "$SETUP" 2>&1 | tail -3
find $OUT -iname "bhd.exe" -exec sha256sum {} \; -exec ls -la {} \;
echo "esperado UNWRAPPED fc098aeb3dc6892daa128ae5608db640e18eb4f0a0620b16867351ef2b17bbf0"
echo "esperado WRAPPED   39b840663e4b1a6835c60cbd176e4ee6c21b9197fc2c2dd733f2a7c36a0b429a"

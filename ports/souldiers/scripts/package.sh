#!/bin/bash
# WSL: regenera o port (port.toml do repositório de trabalho + hooks) e empacota sem dados do jogo. Saída: dist/souldiers.zip
set -e
S=/mnt/d/Projetos/ports/souldiers; B=$HOME/gk/ports/souldiers-src; OLD=$HOME/gk/pmu-armhf; H=$HOME/gk/portmaster-unity/tools/hlslcc/out/linux-arm64/pmhlslcc
export PMUNITY_REPO=$OLD PMU_TPK=$(find $HOME/gk/venv -path '*UnityPy/resources/lzma.tpk' | head -1)
PMU=$HOME/gk/target-pmu-lastarmhf/release/pmu
P=$B/souldiers; mkdir -p $P/hooks $P/stubs $S/dist
[ -f $P/port.toml.orig ] || cp $P/port.toml $P/port.toml.orig
cp $S/src/hooks/*.sh $P/hooks/; cp $S/src/stubs/libXInputInterface.so $P/stubs/; cp $S/src/port_clocks.py $S/src/sounds.json $S/src/meshes.json $S/src/rendertex.json $S/build/tools/SoMaps.dll $P/   # SoMaps.dll e asmpatch: src/somaps/build.sh
rm -f $P/Souldiers.sh   # regenerado limpo, depois ajustado
python3 - $P/port.toml.orig $P/port.toml <<'PY'
import re, sys
s = open(sys.argv[1]).read()
def rep(pat, new):
    global s
    s, n = re.subn(pat, lambda m: new, s, count=1, flags=re.M)
    if not n: raise SystemExit('nao achei: ' + pat)
rep(r'^porter = \[.*\]', 'porter = ["doster00"]')
rep(r'^desc = ""', 'desc = "A pixel art action adventure with metroidvania exploration and soulslike combat."')
rep(r'^genres = \[.*\]', 'genres = ["action", "adventure", "platformer"]')
rep(r'^availability = ".*"', 'availability = "paid"')
rep(r'^hooks = .*', 'hooks = {post_convert = "hooks/post_convert.sh", post_install = "hooks/post_install.sh"}')
rep(r'^extra = .*', 'extra = ["stubs/libXInputInterface.so", "port_clocks.py"]')
# RTs dos mapas sem depth e RT do video de abertura em 640x360: -29 a -43 MB de GPU no R36S (m2, 22/12/2026; scripts/patch-rt.py)
# mapas sem duas texturas inteiras por mapa (src/somaps) e efeitos sonoros comprimidos na memoria (scripts/make-sounds.py)
rep(r'^asmpatch = .*', 'asmpatch = ["auto", "souldiers-maps", "souldiers-perf", "playmaker-delayedquiet", "imgui-no-layout"]')
rep(r'^managed = .*', 'managed = ["SoMaps.dll"]')
rep(r'^plugins = .*', 'plugins = ["sounds.json", "meshes.json", "rendertex.json"]')
rep(r'^steps = .*', 'steps = ["shaders", "settings", "audio", "quality", "sounds", "meshes", "rendertex", "textures"]')
# nome sem "Wireless" (o jogo trataria como PS4); botoes/eixos na numeracao do Windows (src/ua_host-winpad.py)
# jogo desenhado em multiplos de 640x360: 16:9 centralizado num painel 4:3
rep(r'^UA_PAD_NAME = .*', 'UA_PAD_NAME = "Microsoft X-Box 360 pad"\nUA_PAD_WINXINPUT = "1"\nUA_ASPECT = "16:9"\nUA_RENDER_SIZE = "640x360"\nUA_MONO_IMAGE_MAP = "1"\n# videos VP8 1080p pelo decodificador do aparelho (libpmhwdec + MPP em pmhwdec/; 23/12/2026)\nUM_PMHWDEC = "pmhwdec/libpmhwdec.so.1"')
if '[convert.textures]' in s: raise SystemExit('port.toml ja tem convert.textures')
# 1 GB: blocos ASTC 6x6 (3,56 bits por pixel, contra 8 do 4x4); as fontes SDF ficam em 4x4
s += '\n[convert.textures]\nlowmem_block = [6, 6]\nsharp_names = "SDF|Font Texture"\n'
# personagens pintados por paleta: o vermelho da textura e o indice da cor, ASTC embaralha (scripts/make-exact.py)
s += "exact_names = '" + open('/mnt/d/Projetos/ports/souldiers/src/exact-names.txt').read().strip() + "'\n"
open(sys.argv[2], 'w').write(s)
PY
cd $B; $PMU port new souldiers --data $HOME/gk/souldiers-gog > $S/experiments/port-new.txt 2>&1 || { tail -30 $S/experiments/port-new.txt; exit 1; }
python3 $S/src/launcher-patch.py $P/Souldiers.sh; bash -n $P/Souldiers.sh
$PMU port package souldiers --out $B/out --donors $S/donors --runtime $OLD --ua-host $S/build/ua_host \
  --asmpatch-bin $S/build/tools/asmpatch --pmu $OLD/tools/port/out/pmu --pmhlslcc-bin $H --media-licenses $OLD/runtime/media/out/licenses --no-build > $S/experiments/port-package.txt 2>&1 || { tail -40 $S/experiments/port-package.txt; exit 1; }
tail -8 $S/experiments/port-package.txt
python3 - $B/out/souldiers.zip <<'PY'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1]); n = z.namelist(); print('testzip', z.testzip(), len(n), 'arquivos')
for f in ('setup/hooks/post_convert', 'setup/hooks/post_install', 'libXInputInterface.so', 'setup/pmhlslcc', 'setup/pmu', 'ua_host', 'setup/asmpatch', 'donor/donor-2019.4.32f1-mono-armv7.apk'):
    print('ok' if 'souldiers/' + f in n else 'FALTA', f)
print('dados do jogo (deve ser vazio):', [x for x in n if x.lower().endswith(('.assets', '.ress', '.bundle', '.webm', 'assembly-csharp.dll', 'globalgamemanagers'))])
PY
# libpmhwdec (Knifethrower, LGPL-2.1+) + Rockchip MPP (Apache-2.0) para os videos: scripts/build-pmhwdec.sh + copy-pmhwdec.sh
python3 - $B/out/souldiers.zip $S/build/pmhwdec <<'PY'
import sys, zipfile, os
z, d = sys.argv[1:3]
with zipfile.ZipFile(z, 'a', zipfile.ZIP_DEFLATED) as o:
    have = set(o.namelist())
    for f in ('libpmhwdec.so.1', 'librockchip_mpp.so', 'LICENSE.pmhwdec.txt', 'LICENSE.mpp.txt', 'SOURCES.txt'):
        n = 'souldiers/pmhwdec/' + f
        if n not in have: o.write(os.path.join(d, f), n)
print('pmhwdec no pacote')
PY
cp $B/out/souldiers.zip $S/dist/; ls -la $S/dist

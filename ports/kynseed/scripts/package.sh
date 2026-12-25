# Git Bash: assembles dist/ from the last build (no game data). usage: package.sh <version> [build number]
# The build number is what the menu compares: always higher than the previous package (default: the digits that end the version).
set -e; cd "$(dirname "$0")/.."; V=$1; [ -n "$V" ]; B=${2:-$(echo "$V" | grep -oE '[0-9]+$')}; B=$((10#$B))
K=port/kynseed; MENU=${PORTMENU:-D:/Projetos/claude/tools/device/portmenu}; mkdir -p $K/{libs,tools,native,licenses,gamedata,menu} dist
cp build/libs/{MonoGame.Framework,KynShim,WindowsSpecific}.dll $K/libs/
cp build/out/patcher/{kynpatch.exe,Mono.Cecil.dll} $K/tools/; cp build/out/native/libkynnative.aarch64.so $K/native/libkynnative.so
cp $MENU/{portmenu.py,font.bin} $K/menu/; cp $MENU/DejaVu-LICENSE.txt $K/licenses/DejaVu.txt
echo $V > $K/tools/version.txt; echo "Your copy of the game goes here (GOG installer or installed files)." > $K/gamedata/PUT_GAME_HERE.txt
python - $V $B <<'P'
import sys, os, json, zipfile
v, b = sys.argv[1], int(sys.argv[2])
menu = {"port": "kynseed", "title": "Kynseed", "version": v, "build": b, "folder": "kynseed", "accent": "#d9a441",
        "feed": "https://raw.githubusercontent.com/doster00/ports/main/updates/kynseed.json", "log_url": "",
        "logs": ["log.txt", "log.1.txt", "log.2.txt", "setup.txt", "menu.txt", "port.env"], "keep": ["gamedata", "port.env", "keepes", "menu.cfg"]}
json.dump(menu, open('port/kynseed/menu/menu.json', 'w', newline='\n'), indent=1)
open('port/kynseed/menu/files.txt', 'w').close(); names = {}
for d, _, fs in os.walk('port'):
    for f in fs:
        p = os.path.join(d, f)
        assert not ('gamedata' in d and f != 'PUT_GAME_HERE.txt'), p
        if f.endswith(('.sh', '.py', 'patchscript')): assert b'\r' not in open(p, 'rb').read(), p + ': CRLF'
        names[os.path.relpath(p, 'port').replace(os.sep, '/')] = p
open('port/kynseed/menu/files.txt', 'w', newline='\n').write('\n'.join(sorted(names)) + '\n')
with zipfile.ZipFile('dist/kynseed-%s.zip' % v, 'w', zipfile.ZIP_DEFLATED) as z:
    for n in sorted(names): z.write(names[n], n)
print(z.filename, len(names), 'files, build', b)
P

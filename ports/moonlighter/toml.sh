#!/bin/bash
set -e
cd ~/gk/ports/moonlighter
[ -f port.toml.orig ] || cp port.toml port.toml.orig
python3 - <<'EOF'
import re
p = 'port.toml'
s = open(p).read()
def rep(pat, new):
    global s
    s2, n = re.subn(pat, new, s, count=1, flags=re.M)
    if n != 1:
        raise SystemExit('nao achei: ' + pat)
    s = s2
rep(r'^porter = \[\]', 'porter = ["doster00"]')
rep(r'^genres = \[\]', 'genres = ["action", "rpg"]')
rep(r'^availability = "free"', 'availability = "paid"')
rep(r'^store = \[\]', 'store = [{name = "GOG", gameurl = "https://www.gog.com/game/moonlighter", developerurl = "https://digitalsungames.com/"}]')
rep(r'^publisher = ""', 'publisher = "11 bit studios"')
rep(r'^release_date = ""', 'release_date = "2018-05-29"')
rep(r'^steps = \[(.*)\]', lambda m: 'steps = [' + m.group(1) + (', "textures"' if 'textures' not in m.group(1) else '') + ']')
rep(r'^data_path = false', 'data_path = true')
open(p, 'w').write(s)
EOF
diff port.toml.orig port.toml || true
grep -n -E "^(streaming_assets|steps|asmpatch|UA_)" port.toml

#!/bin/bash
# Hades: mod "FonteMaior" - texto do jogo maior, para telas pequenas (R36S, 640x480).
# Um script Lua (pelo importador de mods do port) multiplica o FontSize de toda caixa de texto criada ou
# alterada pelos scripts do jogo (CreateTextBox / ModifyTextBox): dialogos, descricoes, escolhas.
# Menus fixos (arquivos de interface .sjson de Game/GUI): copias geradas do APK do jogador, com FontSize x
# fator dos menus, postas no lugar pelo importador (Replace). Ficam so no cartao do jogador.
# uso: fonte.sh [fator do texto, padrao 1.6] [fator dos menus, padrao 1.2]
F="${1:-1.6}"; FM="${2:-1.2}"
T="$(cd "$(dirname "$0")" && pwd)"; HADES="$(cd "$T/../.." && pwd)"; PORTS="$(dirname "$HADES")"
MOD="$HADES/Mods/FonteMaior"
APK="$(ls "$HADES"/*.apk 2>/dev/null | head -1)"
[ -n "$APK" ] || { echo "Nao achei o APK do Hades em $HADES"; exit 1; }
mkdir -p "$MOD"; rm -rf "$MOD/FontSizes.remap" "$MOD/GUI"
cat > "$MOD/FonteMaior.lua" <<LUA
-- FonteMaior: FontSize * $F em toda caixa de texto dos scripts (a tabela do jogo e copiada, nunca alterada)
local FonteMaiorFator = $F
local function FonteMaiorEmbrulha( base )
	return function( args, ... )
		local pt = type( args ) == "table" and type( args.LangPtBrScaleModifier ) == "number" and args.LangPtBrScaleModifier < 1
		if type( args ) == "table" and ( type( args.FontSize ) == "number" or pt ) then
			local c = {}
			for k, v in pairs( args ) do c[k] = v end
			if type( args.FontSize ) == "number" then c.FontSize = args.FontSize * FonteMaiorFator end
			if pt then c.LangPtBrScaleModifier = 1 end   -- o jogo encolhe o texto em portugues (~0,8)
			args = c
		end
		return base( args, ... )
	end
end
if CreateTextBox and not FonteMaiorFeito then
	FonteMaiorFeito = true
	CreateTextBox = FonteMaiorEmbrulha( CreateTextBox )
	ModifyTextBox = FonteMaiorEmbrulha( ModifyTextBox )
end
LUA
cat > "$MOD/modfile.txt" <<MF
:: Texto maior para telas pequenas (R36S): FontSize x $F nas caixas de texto criadas pelos scripts e
:: x $FM nos menus (Game/GUI/*.sjson, copias geradas do APK do jogador)
Load Priority 60

To "Scripts/Main.lua"
Import "FonteMaior.lua"
MF
python3 - "$APK" "$MOD" "$FM" "$HADES/Mods" <<'PY'
import sys, os, re, zipfile
apk, mod, f, mods = sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4]
# arquivos que outro mod ja substitui ou mescla ficam de fora (o dele vale)
taken = set()
for d in os.listdir(mods):
    mf = os.path.join(mods, d, 'modfile.txt')
    if d == os.path.basename(mod) or not os.path.isfile(mf): continue
    to = None
    for line in open(mf, encoding='utf-8', errors='replace'):
        m = re.match(r'\s*To\s+"([^"]+)"', line)
        if m: to = m.group(1).replace(chr(92), '/')
        elif to and re.match(r'\s*(Replace|SJSON)\b', line): taken.add(to.lower())
z = zipfile.ZipFile(apk); n = 0; out = open(os.path.join(mod, 'modfile.txt'), 'a', encoding='utf-8')
for i in z.infolist():
    name = i.filename
    if '/Content/Game/GUI/' not in name or not name.endswith(('.sjson', '.sjson.hx')): continue
    rel = name.split('/Content/')[1]                      # Game/GUI/...
    if rel.lower() in taken: continue
    src = z.read(name).decode('utf-8')
    # telas de letra miuda com espaco sobrando ganham fator proprio (FONTE_TELAS="Tela:fator,...")
    ff = f
    for spec in os.environ.get('FONTE_TELAS', 'MiscSettingsScreen:1.8').split(','):
        if ':' in spec and os.path.basename(rel).split('.')[0] == spec.split(':')[0]: ff = float(spec.split(':')[1])
    new, k = re.subn(r'(\bFontSize\s*=\s*)([0-9.]+)', lambda m: m.group(1) + ('%g' % round(float(m.group(2)) * ff, 1)), src)
    new, k2 = re.subn(r'(\bLangPtBrScaleModifier\s*=\s*)0?\.[0-9]+', r'\g<1>1.0', new)   # sem a reducao do portugues
    if not k and not k2: continue
    sub = rel[len('Game/GUI/'):]
    dst = os.path.join(mod, 'GUI', sub)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    open(dst, 'w', encoding='utf-8').write(new)
    out.write('\nTo "%s"\nReplace "GUI/%s"\n' % (rel, sub))
    n += 1
print('menus:', n, 'arquivos, fonte x', f, '(fora:', len(taken), 'de outros mods)')
PY
echo "FonteMaior: texto x $F, menus x $FM em $MOD"

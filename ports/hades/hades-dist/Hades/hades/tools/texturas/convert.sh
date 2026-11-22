#!/bin/bash
# Hades: gera o mod "TexturasLeves" (texturas em ASTC 8x8, ~metade da memoria de video) a partir do APK
# do proprio jogador. Para consoles com 1 GB de RAM (RG43H, RG43V e parecidos com RK3562).
#
# Le os pacotes de textura Content/iOS/Packages/720p/*.pkg do APK, recomprime cada textura ASTC 5x5/6x6
# como ASTC 8x8 (mesma largura e altura; o motor do jogo ja usa 8x8) e grava os pacotes novos em
# ports/hades/Mods/TexturasLeves/720p, com o modfile.txt para o importador de mods do port.
# Nada do APK e alterado. Leva uns 40 minutos; pode ser interrompido e retomado (pula o que ja fez).
# Um pacote por vez (pico de espaco: o maior pacote, 67 MB, mais o que ja foi gerado); confere o espaco
# livre antes de comecar; o mod so e ligado (modfile.txt) com todos os pacotes prontos.
#
# uso: bash convert.sh            (na pasta tools/texturas do port, com o APK em ports/hades/)
#      bash convert.sh --metade   mod "TexturasMetade": metade da largura e da altura, 1/4 da memoria, para
#                                 telas pequenas (R36S, 640x480); o hd.cfg precisa de texhalf=1
# saida: 0 pronto, 1 erro, 2 falta espaco, 3 incompleto (rodar de novo continua)
set -u
HALF=""; NAME=TexturasLeves
[ "${1:-}" = --metade ] && { HALF=--metade; NAME=TexturasMetade; }
[ "${1:-}" = --6x6 ] && { HALF=--6x6; NAME=TexturasMedias; }   # meio-termo (1 GB, RK3562): so as 5x5 viram 6x6
T="$(cd "$(dirname "$0")" && pwd)"
HADES="$(cd "$T/../.." && pwd)"                 # ports/hades
APK="$(ls "$HADES"/*.apk 2>/dev/null | head -1)"
MOD="$HADES/Mods/$NAME"
WORK="$HADES/tex-work"
TMP="/tmp/hades-tex-$NAME"

[ -n "$APK" ] || { echo "Nao achei o APK do Hades em $HADES"; exit 1; }
command -v python3 >/dev/null || { echo "Falta o python3"; exit 1; }
chmod +x "$T/pkgreduce" "$T/astcenc" 2>/dev/null
"$T/astcenc" -version >/dev/null 2>&1 || { echo "O astcenc nao roda neste sistema (precisa de aarch64)"; exit 1; }

mkdir -p "$WORK" "$MOD/720p" "$TMP"
rm -f "${MOD:?}/modfile.txt" "${MOD:?}/modfile.txt.off"     # ligado so no fim, com todos os pacotes prontos
rm -f "${MOD:?}"/720p/*.part "${WORK:?}"/*.part 2>/dev/null

# os pacotes do APK (tamanho e nome)
python3 - "$APK" > "$WORK/lista.txt" <<'PY'
import sys, zipfile
for i in zipfile.ZipFile(sys.argv[1]).infolist():
    if "/Content/iOS/Packages/720p/" in i.filename and i.filename.endswith(".pkg"):
        print(i.file_size, i.filename)
PY
total=$(wc -l < "$WORK/lista.txt")
[ "$total" -gt 0 ] || { echo "Nao achei os pacotes de textura no APK."; exit 1; }

# espaco: o maior pacote (extraido) + o que falta gerar + folga
case "$HALF" in --metade) PCT=35 ;; --6x6) PCT=95 ;; *) PCT=60 ;; esac
need=$(awk -v pct=$PCT -v mod="$MOD/720p" '
  { n = split($2, a, "/"); b = a[n]; if (system("test -f \"" mod "/" b "\"") != 0) rest += $1; if ($1 > big) big = $1 }
  END { printf "%d", (rest * pct / 100 + big) / 1048576 + 60 }' "$WORK/lista.txt")
free=$(df -Pm "$HADES" | awk 'NR == 2 { print $4 }')
if [ "${free:-0}" -lt "$need" ]; then
  echo "Falta espaco no cartao: precisa de ${need} MB livres, ha ${free} MB."
  echo "Libere $((need - free)) MB (apague algo em roms/ ou ports/) e tente de novo."
  rm -rf "${TMP:?}"
  exit 2
fi

# um pacote por vez: extrai, converte, apaga
i=0; fail=0
while read -r size name; do
  i=$((i + 1)); b=$(basename "$name")
  [ -f "$MOD/720p/$b" ] && continue
  echo "[$i/$total] $b"
  if ! python3 - "$APK" "$name" "$WORK/$b" <<'PY'
import sys, zipfile, shutil, os
with zipfile.ZipFile(sys.argv[1]).open(sys.argv[2]) as s, open(sys.argv[3] + ".part", "wb") as d:
    shutil.copyfileobj(s, d, 1 << 20)
os.replace(sys.argv[3] + ".part", sys.argv[3])
PY
  then
    echo "  nao consegui extrair $b (falta de espaco?)"; rm -f "${WORK:?}/${b:?}.part"; fail=1; break
  fi
  if "$T/pkgreduce" "$T/astcenc" "$WORK/$b" "$MOD/720p/$b.part" "$TMP" -fast $HALF; then
    mv "$MOD/720p/$b.part" "$MOD/720p/$b"
  else
    echo "  falhou: $b"; rm -f "${MOD:?}/720p/${b:?}.part"; fail=1
  fi
  rm -f "${WORK:?}/${b:?}"
done < "$WORK/lista.txt"
rm -rf "${TMP:?}"
if [ $fail = 1 ] || [ "$(ls "$MOD/720p"/*.pkg 2>/dev/null | wc -l)" != "$total" ]; then
  echo "Nem todos os pacotes ficaram prontos. Rode de novo: continua de onde parou."
  exit 3
fi
bash "$T/make-modfile.sh" "$MOD" $HALF >/dev/null
rm -rf "${WORK:?}"
echo "Pronto: $total pacotes em $MOD. Para desfazer, apague essa pasta."

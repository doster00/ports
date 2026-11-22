#!/bin/bash
#
# FIFA14 libzip Fix  v1.1  (12/11/2026)  -  FIFA 14 / EA FC MOD 26 (port por Dani) no RG52 Mini / dArkOS
#
# SINTOMA: o jogo abre a primeira tela (PORT HECHO POR DANI, escolha dos botoes de toque) e fecha logo depois.
# CAUSA:   o jogo (fifa14-host, ARM 32 bits) precisa da biblioteca libzip.so.4. O port so a usa no perfil "r36"
#          (RK3326, kernel 4.4). Em outros aparelhos o launcher escolhe o perfil "firmware" e usa as bibliotecas ARM32
#          do sistema; o dArkOS 1.8 do RG52 Mini (Debian 13) so tem libzip.so.5, entao o jogo morre com
#          "error while loading shared libraries: libzip.so.4: cannot open shared object file"
#          (esta no arquivo fifa14/reports/run-*/game.log).
# CORRECAO: copia a libzip.so.4 que JA VEM no port (fifa14/runtime/lib/libzip.so.4, 46 KB) para uma pasta propria
#          (fifa14-syslibs, FORA de fifa14/, porque o port confere o hash dos arquivos dele) e acrescenta UMA linha ao
#          atalho "FIFA 14.sh" para incluir essa pasta no caminho de bibliotecas. Nao baixa nada, nao leva nenhum
#          arquivo do jogo e nao mexe em nada dentro de fifa14/.
#
# SINTOMA 2 (v1.1): o jogo abre mas o controle nao responde / vem trocado. CAUSA: o EmulationStation inicia o atalho como
#          root e o get_controls do PortMaster procura o mapa do controle em /root/.config/emulationstation, nao acha e grava
#          um /tmp/gamecontrollerdb.txt VAZIO. CORRECAO: o atalho copia o es_input.cfg do console para onde o root procura.
#
# USO:     copie este arquivo para /roms/tools e rode "FIFA14 libzip Fix" no menu Tools
#          (ou: bash "FIFA14 libzip Fix.sh").
# DESFAZER: bash "FIFA14 libzip Fix.sh" --undo   (devolve o "FIFA 14.sh" original e apaga a pasta fifa14-syslibs)
# LOG:     /roms/fifa14-libzip-fix.log
#
# Para o autor do port: a correcao definitiva e incluir <port>/runtime/lib no LD_LIBRARY_PATH do host tambem no perfil
# "firmware" (ou so a libzip.so.4), no launch.sh.

FIXVER="1.1"
LOG=/roms/fifa14-libzip-fix.log
SUFFIX=orig-libzipfix
MODE=install
[ "$1" = "--undo" ] && MODE=undo
if [ "$(id -u)" = 0 ]; then ESUDO=""; else ESUDO="sudo"; fi

if [ -z "$FIFA14FIX_QUIET" ]; then
  $ESUDO chmod 666 /dev/tty1 2>/dev/null
  exec > >(tee -a "$LOG" | tee /dev/tty1) 2>&1
  printf "\033c" > /dev/tty1
else
  exec > >(tee -a "$LOG") 2>&1
fi
echo "=== FIFA14 libzip Fix v$FIXVER ($MODE) - $(date) ==="

finish() { echo; echo "$1"; [ -z "$FIFA14FIX_QUIET" ] && sleep 10; exit "${2:-0}"; }
die() { echo; echo "PAROU: $1"; echo "Nada foi alterado."; [ -z "$FIFA14FIX_QUIET" ] && sleep 12; exit 1; }

# --- onde esta o port --------------------------------------------------------------------------------------------
HERE="$(cd "$(dirname "$0")" && pwd)"
PORTS=""
for root in ${FIFA14FIX_PORTS:-/roms/ports /roms2/ports /roms/PORTS /roms/Ports "$HERE"}; do
  if [ -f "$root/FIFA 14.sh" ] && [ -f "$root/fifa14/launch.sh" ]; then PORTS="$root"; break; fi
done
[ -n "$PORTS" ] || die "o FIFA 14 nao foi encontrado (procurei \"FIFA 14.sh\" + a pasta fifa14 em /roms/ports)."
F="$PORTS/FIFA 14.sh"
echo "Port: $PORTS"

# --- desfazer ---------------------------------------------------------------------------------------------------------------
if [ "$MODE" = undo ]; then
  [ -f "$F.$SUFFIX" ] || die "nao ha backup (FIFA 14.sh.$SUFFIX) ao lado do atalho."
  cat "$F.$SUFFIX" > "$F" || die "nao consegui restaurar o atalho."
  rm -f "$F.$SUFFIX"
  rm -rf "$PORTS/fifa14-syslibs"
  finish "Atalho original restaurado e pasta fifa14-syslibs apagada."
fi

# --- ja instalado? ----------------------------------------------------------------------------------------------------------
CTL='# RG52 Mini (dArkOS): o EmulationStation inicia este atalho como root e o get_controls do PortMaster (chamado pelo launch.sh)
# procura o mapa do controle em /root/.config/emulationstation, nao acha e grava um /tmp/gamecontrollerdb.txt VAZIO: o jogo
# recebe um controle que o SDL nao conhece. Com o arquivo de entrada do console onde o root procura, o mapa sai certo. (FIFA14 libzip Fix)
if [[ $(id -u) == 0 ]];then
 for es_in in /home/ark/.config/emulationstation/es_input.cfg /etc/emulationstation/es_input.cfg;do
  if [[ -r $es_in ]];then mkdir -p "${HOME:-/root}/.config/emulationstation" 2>/dev/null && cp -f "$es_in" "${HOME:-/root}/.config/emulationstation/es_input.cfg" 2>/dev/null || true;break;fi
 done
 rm -f /tmp/gamecontrollerdb.txt 2>/dev/null || true
fi'
# insere um bloco logo depois da linha ports=$( do atalho, valida a sintaxe e grava
insert_block() {
  local TMP2; TMP2="$(mktemp /tmp/fifa14fix.XXXXXX)" || return 1
  while IFS= read -r line || [ -n "$line" ]; do
    printf '%s\n' "$line"
    case "$line" in 'ports=$('*) printf '%s\n' "$1";; esac
  done < "$F" > "$TMP2"
  if bash -n "$TMP2" 2>/dev/null && grep -q "$2" "$TMP2"; then
    [ -f "$F.$SUFFIX" ] || cp -p "$F" "$F.$SUFFIX"
    cat "$TMP2" > "$F"; rm -f "$TMP2"; chmod 755 "$F" 2>/dev/null; return 0
  fi
  rm -f "$TMP2"; return 1
}
if grep -q 'fifa14-syslibs' "$F"; then
  [ -f "$PORTS/fifa14-syslibs/libzip.so.4" ] || cp -f "$PORTS/fifa14/runtime/lib/libzip.so.4" "$PORTS/fifa14-syslibs/libzip.so.4" 2>/dev/null
  if grep -q 'es_input.cfg' "$F"; then
    finish "Ja instalado. Nada a fazer. Para desfazer: bash \"FIFA14 libzip Fix.sh\" --undo"
  fi
  insert_block "$CTL" 'es_input.cfg' || die "nao consegui acrescentar a correcao do controle ao atalho."
  finish "Correcao do controle acrescentada (v$FIXVER). A da libzip ja estava. Abra o FIFA 14 pelo menu Ports."
fi
grep -q 'exec bash "\$root/launch.sh"' "$F" || die "\"FIFA 14.sh\" nao e o atalho original deste port (nao foi alterado)."
grep -q '^ports=' "$F" || die "\"FIFA 14.sh\" tem uma estrutura diferente da esperada (nao foi alterado)."

# --- a biblioteca que vem no port ---------------------------------------------------------------------------------------------
SRC="$PORTS/fifa14/runtime/lib/libzip.so.4"
[ -f "$SRC" ] || die "a libzip.so.4 nao esta no port ($SRC)."
# tem que ser ELF de 32 bits (ARM): byte 5 do arquivo = 01
[ "$(od -An -tx1 -j4 -N1 "$SRC" | tr -d ' ')" = "01" ] || die "a libzip.so.4 do port nao e um binario de 32 bits."

# o sistema ja tem a libzip.so.4 de 32 bits? entao nao ha o que corrigir
if ls /lib/arm-linux-gnueabihf/libzip.so.4 /usr/lib/arm-linux-gnueabihf/libzip.so.4 >/dev/null 2>&1; then
  die "este sistema ja tem a libzip.so.4 de 32 bits; o defeito e outro (veja fifa14/reports/ULTIMO_LANCAMENTO.log)."
fi
LDSO=/lib/ld-linux-armhf.so.3
[ -x "$LDSO" ] || die "este sistema nao tem suporte a programas ARM de 32 bits ($LDSO); o port nao roda aqui."

# --- instala --------------------------------------------------------------------------------------------------------------------
mkdir -p "$PORTS/fifa14-syslibs" || die "nao consegui criar a pasta fifa14-syslibs."
cp -f "$SRC" "$PORTS/fifa14-syslibs/libzip.so.4" || die "nao consegui copiar a libzip.so.4."

ADD='# RG52 Mini (dArkOS): o sistema so tem libzip.so.5 e o fifa14-host precisa da libzip.so.4. Ela (do proprio port) fica em
# fifa14-syslibs, fora de fifa14/ para nao mexer na verificacao de integridade do port. (FIFA14 libzip Fix)
if [[ -d $ports/fifa14-syslibs ]];then export LD_LIBRARY_PATH="$ports/fifa14-syslibs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}";fi'
ADD="$ADD
$CTL"
TMP="$(mktemp /tmp/fifa14fix.XXXXXX)" || die "sem espaco em /tmp."
while IFS= read -r line || [ -n "$line" ]; do
  printf '%s\n' "$line"
  case "$line" in 'ports=$('*) printf '%s\n' "$ADD";; esac
done < "$F" > "$TMP"
bash -n "$TMP" 2>/dev/null || { rm -f "$TMP"; rm -rf "$PORTS/fifa14-syslibs"; die "o atalho novo nao passou na checagem de sintaxe."; }
grep -q 'fifa14-syslibs' "$TMP" || { rm -f "$TMP"; rm -rf "$PORTS/fifa14-syslibs"; die "nao consegui inserir a linha no atalho."; }

# a verificacao que importa: o jogo passa a achar todas as bibliotecas?
MISS="$(LD_LIBRARY_PATH="$PORTS/fifa14-syslibs" "$LDSO" --list "$PORTS/fifa14/fifa14-host" 2>&1 | grep -E 'not found|error while loading')"
if [ -n "$MISS" ]; then
  rm -f "$TMP"; rm -rf "$PORTS/fifa14-syslibs"
  echo "$MISS"
  die "mesmo com a libzip.so.4 ainda faltam bibliotecas ARM de 32 bits no sistema (acima); o problema e outro."
fi

[ -f "$F.$SUFFIX" ] || cp -p "$F" "$F.$SUFFIX" || { rm -f "$TMP"; die "nao consegui fazer o backup."; }
cat "$TMP" > "$F" || { rm -f "$TMP"; die "nao consegui gravar o atalho."; }
rm -f "$TMP"
chmod 755 "$F" 2>/dev/null
echo "libzip.so.4 instalada em fifa14-syslibs. Atalho atualizado (original: FIFA 14.sh.$SUFFIX)."
echo "Conferido: o jogo (fifa14-host) agora acha todas as bibliotecas."
finish "Pronto. Abra o FIFA 14 pelo menu Ports. Se ainda fechar, mande o arquivo fifa14/reports/ULTIMO_LANCAMENTO.log."

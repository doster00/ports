#!/bin/bash
# BioShock Setup Fix - corrige o "Setup failed. Check bioshock/setup.log." e o "Cannot start executable
# (mapping): AddressUnavailable" do port BioShock (PortMaster)
# quando o setup.log termina com "rm: cannot remove 'gamedata/.textures-v1/..': Directory not empty".
#
# O que acontece: as texturas ficam prontas (gamedata/.textures-v1.pack), mas no cartao exFAT o "rm -rf"
# da pasta temporaria as vezes deixa arquivos para tras, e o setup, por ser estrito, desiste.
# Este script:
#   1. apaga as pastas temporarias que sobraram (gamedata/.textures-v1 e .textures-opaque-v1),
#      so quando o .pack correspondente ja existe (o trabalho foi salvo);
#   2. deixa a limpeza do bioshock-setup tolerante (tenta de novo; se ainda sobrar, so avisa);
#      copia de seguranca: bioshock-setup.orig-rmfix
# Depois, abra o BioShock de novo: o setup continua de onde parou.
# Pode ser rodado mais de uma vez. Copie para a pasta ports (ou tools) e rode pelo menu.

LOG=/dev/tty1; [ -w "$LOG" ] || LOG=/dev/stdout
sudo chmod 666 /dev/tty1 2>/dev/null
printf "\033c" > "$LOG" 2>/dev/null
say() { echo "$*" > "$LOG"; }
say "BioShock Setup Fix"
say ""

DIR=""
for d in /roms/ports/bioshock /roms2/ports/bioshock /storage/roms/ports/bioshock /userdata/roms/ports/bioshock; do
  [ -f "$d/bioshock-setup" ] && { DIR=$d; break; }
done
if [ -z "$DIR" ]; then
  say "Nao achei a pasta do BioShock (bioshock/bioshock-setup) em ports."
  sleep 8; exit 1
fi
cd "$DIR" || exit 1
say "Pasta: $DIR"

# 1. sobras das pastas temporarias (so com o .pack pronto)
for t in .textures-v1 .textures-opaque-v1; do
  if [ -d "gamedata/$t" ]; then
    if [ -f "gamedata/$t.pack" ]; then
      rm -rf "gamedata/$t" 2>/dev/null || rm -rf "gamedata/$t" 2>/dev/null
      if [ -d "gamedata/$t" ]; then say "Aviso: ainda sobrou gamedata/$t (nao atrapalha o jogo)."
      else say "Apagadas as sobras de gamedata/$t."; fi
    else
      say "gamedata/$t ainda esta em uso (sem .pack): deixei como esta; o setup continua nela."
    fi
  fi
done

# 2. limpeza tolerante no setup
if grep -q 'rm -rf gamedata/.textures-v1 ||' bioshock-setup; then
  say "O bioshock-setup ja estava corrigido."
else
  [ -f bioshock-setup.orig-rmfix ] || cp bioshock-setup bioshock-setup.orig-rmfix
  sed -i \
    -e 's|^\( *\)rm -rf gamedata/\.textures-v1$|\1rm -rf gamedata/.textures-v1 \|\| rm -rf gamedata/.textures-v1 \|\| echo "aviso: sobras em gamedata/.textures-v1 (temporarias)"|' \
    -e 's|^\( *\)rm -rf gamedata/\.textures-opaque-v1$|\1rm -rf gamedata/.textures-opaque-v1 \|\| rm -rf gamedata/.textures-opaque-v1 \|\| echo "aviso: sobras em gamedata/.textures-opaque-v1 (temporarias)"|' \
    bioshock-setup
  if bash -n bioshock-setup && grep -q 'rm -rf gamedata/.textures-v1 ||' bioshock-setup; then
    say "bioshock-setup corrigido (original em bioshock-setup.orig-rmfix)."
  else
    cp bioshock-setup.orig-rmfix bioshock-setup
    say "Esta versao do bioshock-setup e diferente da esperada: nada foi alterado nele."
  fi
fi
chmod +x bioshock-setup 2>/dev/null

# 3. "Cannot start executable (mapping): AddressUnavailable": o jogo do iOS comeca em 0x4000 e, com
#    vm.mmap_min_addr acima disso (32768 no dArkOS), o kernel muda o endereco mesmo para root.
#    O launcher baixa o limite para 16384 so enquanto o jogo roda e devolve o valor ao sair.
#    Alem disso, aberto direto, o kernel poe o proprio loader em 0x400000, dentro da faixa do jogo;
#    pelo ld-linux-armhf.so.3 ele vai para o alto da memoria (o port ja faz isso no Spruce).
L="$(dirname "$DIR")/BioShock.sh"
if [ ! -f "$L" ]; then
  say "Nao achei o BioShock.sh em $(dirname "$DIR"): correcao do mapeamento nao aplicada."
elif grep -q 'runtime $bsld' "$L"; then
  say "O BioShock.sh ja estava corrigido."
elif grep -q '^# Mapping the game at its iOS base address' "$L" && [ "$(tail -n 1 "$L")" = pm_finish ]; then
  [ -f "$L.orig-mmapfix" ] || cp "$L" "$L.orig-mmapfix"
  sed -i '/^# Mapping the game at its iOS base address/i # mmapfix: the iOS image starts at 0x4000; above that the kernel moves the request even for root\nmmin_old=$(cat /proc/sys/vm/mmap_min_addr)\n[ "$mmin_old" -gt 16384 ] \&\& $ESUDO sh -c "echo 16384 > /proc/sys/vm/mmap_min_addr"' "$L"
  sed -i '/^# Mapping the game at its iOS base address/i # mmapfix: started directly, the loader lands at 0x400000, inside the game; ld.so puts it up high\nbsld=; [ -x /lib/ld-linux-armhf.so.3 ] \&\& bsld=/lib/ld-linux-armhf.so.3' "$L"
  sed -i 's|bioshock-runtime \./bioshock-loader\.armhf --boot|bioshock-runtime $bsld ./bioshock-loader.armhf --boot|' "$L"
  sed -i '$i [ "$mmin_old" -gt 16384 ] \&\& $ESUDO sh -c "echo $mmin_old > /proc/sys/vm/mmap_min_addr"' "$L"
  if bash -n "$L" && [ "$(grep -c 'runtime $bsld' "$L")" = 2 ]; then
    say "BioShock.sh corrigido (original em BioShock.sh.orig-mmapfix)."
  else
    cp "$L.orig-mmapfix" "$L"
    say "Este BioShock.sh e diferente do esperado: nada foi alterado nele."
  fi
else
  say "Este BioShock.sh e diferente do esperado: nada foi alterado nele."
fi

say ""
if [ -f gamedata/.setup-complete ]; then
  say "O setup ja esta completo: e so jogar."
else
  say "Pronto. Abra o BioShock de novo: o setup continua de onde parou."
fi
sleep 8
printf "\033c" > "$LOG" 2>/dev/null
exit 0

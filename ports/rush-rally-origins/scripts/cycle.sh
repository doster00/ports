#!/bin/bash
# Ciclo completo a partir do Git Bash: compila (WSL), envia, testa no console, traz log e capturas.
# uso: scripts/cycle.sh <segundos> <capturas,ex: 15,30> [rótulo]
# HOST=ark@$CONSOLE_IP (R36S, padrão; CAP=req) | HOST=ark@$CONSOLE_IP CAP=kms (RG43H)
# AUTOKEYS="42:96,..." aperta teclas Android sozinho; GDB=1 junta bt de todas as threads no fim; NOBUILD=1 pula compilação;
# EXTRAENV="export X=1" vai para port.env.
set -e
HOST=${HOST:-ark@$CONSOLE_IP}
CAP=${CAP:-req}
P=/d/Projetos/ports/rush-rally-origins
DUR=${1:-40}; SH=${2:-15,30}; TAG=${3:-$(date +%H%M%S)}
[ -z "$NOBUILD" ] && { MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-26.04 bash /mnt/d/Projetos/ports/rush-rally-origins/scripts/build.sh | grep -E 'error|^[0-9a-f]{64}' || true; }
sed -i 's/\r$//' $P/scripts/run-test.sh
cat $P/build/rushrally | ssh $HOST "cat > /roms/ports/rushrally/rushrally.new && mv /roms/ports/rushrally/rushrally.new /roms/ports/rushrally/rushrally"
ENVF=$P/build/port.env; : > $ENVF
[ -n "$AUTOKEYS" ] && echo "export RR_AUTOKEYS=$AUTOKEYS" >> $ENVF
[ -n "$EXTRAENV" ] && echo "$EXTRAENV" >> $ENVF
cat $ENVF | ssh $HOST "cat > /roms/ports/rushrally/port.env"
cat $P/scripts/run-test.sh | ssh $HOST "cat > /tmp/run-test.sh && CAP=$CAP GDB=$GDB bash /tmp/run-test.sh $DUR $SH"
ssh $HOST "rm -f /roms/ports/rushrally/port.env"
D=$P/captures/$TAG; mkdir -p $D
ssh $HOST "cd /tmp/rrtest && tar -cf - ." | tar -xf - -C $D
python "$P/scripts/rgb2png.py" "$D"
ls $D; for f in $D/mem-*.txt; do echo "$(basename $f): $(cat $f)"; done 2>/dev/null; echo

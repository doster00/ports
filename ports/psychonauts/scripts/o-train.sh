#!/bin/bash
# o-train.sh — sessão de treino PGO no R36S (binário v15t): título → CAMA → fecha a lista → anda e gira a câmera.
H=ark@IP-DO-CONSOLE; TAG=${1:-pgo1}
INJ=""
for t in $(seq 165 10 305); do INJ="$INJ $t:a"; done
t=320
while [ $t -lt 580 ]; do INJ="$INJ $t:ABS_Y-/4.0 $((t+5)):ABS_RX+/2.0 $((t+8)):ABS_X+/2.5 $((t+12)):ABS_Y-/3.0 $((t+16)):ABS_RX-/1.5 $((t+19)):ABS_Y+/3.0"; t=$((t+24)); done
ssh $H 'bash /home/ark/psy-cool.sh 66 900'
ssh $H "bash /home/ark/r36s-test.sh 620 $TAG '$INJ' \"PSYNX_LUA_AT=600:LoadNewLevel('CAMA') PSY_BIN=/roms/ports/psychonauts/psychonauts.aarch64.v15t PSYNX_PGO_EVERY_MS=120000\"" | tail -5
D=/d/Projetos/ports/psychonauts/captures/r36s/$TAG; mkdir -p $D; scp -q -r "$H:/home/ark/psytests/psy-$TAG/*" $D/ 2>/dev/null
grep -E "pgo|frame split" $D/psychonauts.log | tail -6
ssh $H 'find /home/ark/psypgo -name "*.gcda" | wc -l; du -sh /home/ark/psypgo'

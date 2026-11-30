#!/bin/bash
# r36perfb.sh BIN [VAR=valor...]: como r36perf.sh, para qualquer binário (vgxrunb.sh) e com o custo inclusivo
# das partes que interessam (vgx, áudio, G3dProc) na thread do jogo
B=${1:-WiiCompiled.vgx}; shift
(
    sleep 55
    pid=$(pidof -s $B) || exit 1
    echo ark | sudo -S perf record -e cycles:u -F 199 --call-graph fp \
        -p "$pid" -o /tmp/perf.data -- sleep 20 >/tmp/perfrec.log 2>&1
) &
recorder=$!
NSMBW_BIN=$B /tmp/vgxrunb.sh 80 NSMBW_NO_REVERB=1 "$@" >/dev/null 2>&1
wait "$recorder" || { cat /tmp/perfrec.log >&2; exit 1; }
echo ark | sudo -S chmod 644 /tmp/perf.data 2>/dev/null || exit 1
# Thread com mais ciclos de CPU no perfil.
T=$(perf script -G -i /tmp/perf.data -F tid,period 2>/dev/null |
    awk '$1~/^[0-9]+$/ && $2~/^[0-9]+$/{cycles[$1]+=$2} END{for (t in cycles) print cycles[t],t}' |
    sort -rn | head -1 | awk '{print $2}')
if [ -z "$T" ]; then
    echo "perf nao encontrou amostras de ciclos" >&2
    exit 1
fi
echo "thread do jogo: $T"
perf script -G -i /tmp/perf.data -F tid,sym,dso 2>/dev/null | awk -v t=$T '$1==t' > /tmp/game.txt
wc -l < /tmp/game.txt
awk '{ $1=""; s=$0;
  if (s ~ /func_[0-9A-F]+/) c="jogo traduzido (func_*)";
  else if (s ~ /vgx::/) c="vgx front end";
  else if (s ~ /GX_HLE|Put|DlWrite|Pump|Dump|_M_range_insert/) c="cola FIFO (Put/insert)";
  else if (s ~ /Invoke|PpcSet|PPC_|Memory|FlatRead|Resolve/) c="runtime (chamadas/memoria)";
  else if (s ~ /Ax|Axfx|audio|Audio/) c="audio";
  else if (s ~ /kernel/) c="kernel";
  else if (s ~ /libc|libm|libstdc/) c="libc/libm";
  else if (s ~ /mali|libGLES|libEGL/) c="driver GL";
  else c="outros";
  n[c]++; tot++ } END { for (k in n) printf "%5.1f%%  %s\n", 100*n[k]/tot, k }' /tmp/game.txt | sort -rn
echo "-- top 15 simbolos da thread do jogo"
awk '{print $2}' /tmp/game.txt | sort | uniq -c | sort -rn | head -15

# Custo inclusivo (funcao e chamadas abaixo dela), sem imprimir a arvore inteira.
perf report -i /tmp/perf.data --stdio --tid "$T" --percentage relative --children --sort symbol -g none \
    > /tmp/perf-inclusive.txt 2>/tmp/perf-unwind.log || exit 1
sed -E 's/[[:space:]]{2,}/ /g' /tmp/perf-inclusive.txt | head -30
echo "-- inclusivo: vgx / audio / g3d"
sed -E 's/[[:space:]]{2,}/ /g' /tmp/perf-inclusive.txt | grep -E 'vgx::|Pump|Audio_HLE_Tick|JoinMix|func_80250E70|func_802821E0|DisplayCopy|FrontPresent' | head -25

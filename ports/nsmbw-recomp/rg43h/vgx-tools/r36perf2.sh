#!/bin/bash
T=31368
perf script -i /tmp/perf.data -F tid,ip,sym,dso 2>/dev/null | awk -v t=$T '$1==t' > /tmp/game.txt
wc -l < /tmp/game.txt; head -3 /tmp/game.txt
awk '{ $1=""; $2=""; s=$0;
  if (s ~ /func_[0-9A-Fa-f]+/) c="jogo traduzido (func_*)";
  else if (s ~ /vgx::/) c="vgx front end";
  else if (s ~ /GX_HLE|Put|DlWrite|Pump|Dump|_M_range_insert|memmove|memcpy/) c="cola FIFO / copias";
  else if (s ~ /Invoke|PpcSet|PPC_|Memory|Flat|Resolve|Cpu/) c="runtime (chamadas/memoria)";
  else if (s ~ /Ax|Axfx|udio/) c="audio";
  else if (s ~ /kernel/) c="kernel";
  else if (s ~ /libc|libm|libstdc/) c="libc/libm";
  else if (s ~ /mali|GLES|EGL/) c="driver GL";
  else c="outros";
  n[c]++; tot++ } END { for (k in n) printf "%5.1f%%  %s\n", 100*n[k]/tot, k }' /tmp/game.txt | sort -rn
echo "-- top 20"
awk '{print $3}' /tmp/game.txt | sort | uniq -c | sort -rn | head -20

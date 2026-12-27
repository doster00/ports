# roda no console: amostra 20 s de CPU por nucleo e por thread do jogo
p=$(pgrep -x terminator2d-ne | head -1); [ -z "$p" ] && { echo sem-jogo; exit 1; }
snap(){ grep '^cpu' /proc/stat > /tmp/s$1.cpu; for t in /proc/$p/task/*; do
  echo "${t##*/} $(sed 's/^.*) //' $t/stat | awk '{print $12,$13,$37}') $(awk '/ctxt/{s+=$2}END{print s}' $t/status) $(tr ' ' _ < $t/comm)"; done > /tmp/s$1.th 2>/dev/null; }
snap 1; sleep 20; snap 2
echo "== nucleos (% ocupado / kernel / iowait)"
paste /tmp/s1.cpu /tmp/s2.cpu | awk '{n=NF/2; t=0; for(i=2;i<=9;i++){d[i]=$(n+i)-$i; t+=d[i]} printf "%s %.0f %.0f %.0f\n",$1,100*(t-d[5]-d[6])/t,100*(d[4]+d[7]+d[8])/t,100*d[6]/t}'
echo "== threads: tid %usr %sys nucleo trocas/s nome"
awk 'NR==FNR{u[$1]=$2;s[$1]=$3;c[$1]=$5;next} ($1 in u){du=($2-u[$1])/20;ds=($3-s[$1])/20; if(du+ds>1) printf "%s %.0f %.0f %s %.0f %s\n",$1,du,ds,$4,($5-c[$1])/20,$6}' /tmp/s1.th /tmp/s2.th | sort -k2 -rn
grep -E "pgmajfault|pswpin|pswpout" /proc/vmstat > /tmp/v1; sleep 5; grep -E "pgmajfault|pswpin|pswpout" /proc/vmstat | paste /tmp/v1 - | awk '{print $1,($4-$2)/5 "/s"}'
echo "temp $(cat /sys/class/thermal/thermal_zone0/temp) gpu $(cat /sys/class/devfreq/*.gpu/load)"
command -v perf

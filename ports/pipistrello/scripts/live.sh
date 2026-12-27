#!/bin/bash
# Sessão interativa no RG43H (volume 0). Uso:
#   live.sh start <tag> [s=1500]   inicia o jogo em segundo plano (run-test, ES parado e religado no fim)
#   live.sh shot <nome>            captura KMS -> captures/live/<nome>.png
#   live.sh press "<botoes>"       ex.: "0:b 1:down" (segundos relativos : botão[/segurar])
#   LIVE_ENV="VAR=1 ..." live.sh start ...  variáveis extras; térmico em reports/therm-<tag>.log
#   live.sh fps [s=20]             quadros apresentados por segundo + temperatura/GPU
#   live.sh state                  processo, RSS, saves, fps recente
IP=IP-DO-CONSOLE; G=/roms/ports/pipistrello; L=/d/Projetos/ports/pipistrello/captures/live; mkdir -p $L
case $1 in
start) ssh -n ark@$IP "amixer -q sset Master 0%; cd $G; export BC_DIAG=0 BC_SHADER_DUMP=1 T2_MEMORY_FLOOR_MIB=0 $LIVE_ENV; rm -f data/nvn-frame-ppm-*; setsid nohup bash run-test.sh $2 $((4000+RANDOM%5000)) 0 ${3:-1500} </dev/null >/dev/null 2>&1 & setsid nohup bash -c 'while sleep 2; do pgrep -x terminator2d-ne >/dev/null || { [ -f /tmp/therm-started ] && break; continue; }; touch /tmp/therm-started; echo \$(date +%s) t=\$(cat /sys/class/thermal/thermal_zone0/temp) gpu=\$(cat /sys/class/devfreq/ff320000.gpu/cur_freq) cpu=\$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq); done >> reports/therm-$2.log; rm -f /tmp/therm-started' </dev/null >/dev/null 2>&1 &" ;;
shot) ssh -n ark@$IP "sudo -n ffmpeg -loglevel error -y -f kmsgrab -i - -vf hwdownload,format=bgr0 -frames:v 1 -f rawvideo -pix_fmt rgb24 /tmp/live.rgb" && scp -q ark@$IP:/tmp/live.rgb $L/$2.rgb && python -I /d/Projetos/claude/tools/device/raw2png.py $L/$2.rgb 1024x768 rgb $L/$2.png >/dev/null && rm $L/$2.rgb && echo $L/$2.png ;;
press) ssh -n ark@$IP "cd $G; sudo -n python3 inject.py '$2'" ;;
state) ssh -n ark@$IP "pgrep -x terminator2d-ne >/dev/null && echo VIVO || echo MORTO; p=\$(pgrep -x terminator2d-ne|head -1); [ -n \"\$p\" ] && grep VmRSS /proc/\$p/status; ls -A $G/saves; T=\$(ls -t $G/reports/test-*.log|head -1); echo \$T; grep -E 'STOP|PORT_EXIT' \$T | tail -2; cat /sys/class/thermal/thermal_zone0/temp" ;;
fps) ssh -n ark@$IP "T=\$(ls -t $G/reports/test-*.log|head -1); p=\$(pgrep -x terminator2d-ne|head -1); f(){ grep -a 'BC_PRESENT_DRAWS frame=' \$T | tail -1 | sed 's/.*frame=\\([0-9]*\\).*/\\1/'; }; c(){ awk '/^ctxt/{print \$2}' /proc/stat; }; u(){ awk '{print \$14+0, \$15+0}' /proc/\$p/stat; }; a=\$(f); ca=\$(c); ua=\$(u); sleep \${2:-20}; b=\$(f); cb=\$(c); ub=\$(u); echo frames=\$a..\$b fps=\$(awk \"BEGIN{print (\$b-\$a)/\${2:-20}}\") cs/s=\$(( (cb-ca)/\${2:-20} )) cpu_usr_sys%=\$(echo \$ua \$ub | awk -v s=\${2:-20} '{printf \"%d/%d\", (\$3-\$1)/s, (\$4-\$2)/s}') t=\$(cat /sys/class/thermal/thermal_zone0/temp) gpu=\$(cat /sys/class/devfreq/ff320000.gpu/cur_freq); grep -a T2P_SLOW_FRAME \$T | tail -3" ;;
esac

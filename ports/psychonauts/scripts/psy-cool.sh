#!/bin/bash
# Espera o R36S esfriar (thermal_zone0 <= ${1:-66} °C, até ${2:-900} s) antes de um A/B. Só leitura.
L=${1:-66}; M=${2:-900}; s=0
while [ $s -lt $M ]; do t=$(($(cat /sys/class/thermal/thermal_zone0/temp)/1000)); [ $t -le $L ] && break; sleep 10; s=$((s+10)); done
echo "temp $(($(cat /sys/class/thermal/thermal_zone0/temp)/1000)) C após $s s; swap usado $(free -m | awk '/Swap/{print $3}') MB"

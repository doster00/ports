#!/bin/bash
L=~/mgv/runs/${1:-q18}/log.txt
grep -a '^MOMO_DESCRIPTOR' $L | grep -a -E 'index=(229[0-9]|230[0-9]) ' | head -40
echo total $(grep -a -c '^MOMO_DESCRIPTOR' $L)
grep -a -E '^NVN_TEXTURE_REAL' $L | grep -a -E '1920x1080|256x240' | head

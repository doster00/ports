#!/bin/bash
# Troca só o binário no R36S (guarda o anterior) e confere o hash. Uso: LF_HOST=ark@IP bash scripts/bin-r36s.sh
H=${LF_HOST:?}; D=/roms/ports/lonefungus/bin; cd "$(dirname "$0")/.."
scp -q build/bin/lonefungus-nx $H:$D/novo && ssh $H "pgrep -x lonefungus-nx && exit 1; cp $D/lonefungus-nx $D/lonefungus-nx.before-last; mv $D/novo $D/lonefungus-nx; sha256sum $D/lonefungus-nx | cut -c1-16"; sha256sum build/bin/lonefungus-nx | cut -c1-16

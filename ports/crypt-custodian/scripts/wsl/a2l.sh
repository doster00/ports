#!/bin/bash
# addr2line no binário do runtime. Uso: a2l.sh <endereço>...
cd /mnt/d/Projetos/ports/crypt-custodian
for a in "$@"; do (command -v aarch64-linux-gnu-addr2line >/dev/null && aarch64-linux-gnu-addr2line -f -i -C -e build/bin/cryptcustodian-nx $a) || llvm-addr2line -f -i -e build/bin/cryptcustodian-nx $a; done

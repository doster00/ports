#!/bin/bash
# f5-clangprobe.sh [N] — recompila N arquivos que falharam (comando gravado no .failure.txt) e resume os erros
set -uo pipefail
D=$HOME/work/psychonauts-nx/build/game-code/sound-dlls/linux/objects; cd "$D"
N=${1:-40}; ok=0; bad=0; : > /tmp/f5probe.err
for f in $(ls *failure.txt | shuf -n $N --random-source=<(yes)); do
  cmd=$(head -1 "$f" | sed -E 's/^command failed \([0-9]+\): //')
  args=$(python3 -c "import ast,sys,shlex;print(shlex.join(ast.literal_eval(sys.argv[1])))" "$cmd")
  if eval "$args" 2>>/tmp/f5probe.err; then ok=$((ok+1)); else bad=$((bad+1)); fi
done
echo "ok=$ok bad=$bad"
grep -E "error:" /tmp/f5probe.err | sed -E 's/^[^ ]+ error: //' | sort | uniq -c | sort -rn | head -20
grep -E "warning:" /tmp/f5probe.err | sed -E 's/.*warning: //' | sed -E 's/\x27[^\x27]*\x27/X/g' | sort | uniq -c | sort -rn | head -10

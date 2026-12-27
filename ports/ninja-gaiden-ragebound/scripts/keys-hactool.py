# Filtra prod.keys para o hactool 1.4 (só valores de 32/64/512 dígitos hex). Não imprime chaves.
import re, sys
src, dst = sys.argv[1], sys.argv[2]
keep = []
for line in open(src, encoding="utf-8", errors="ignore"):
    m = re.match(r"\s*([A-Za-z0-9_]+)\s*=\s*([0-9A-Fa-f]+)\s*$", line)
    if m and len(m.group(2)) in (32, 64, 512):
        keep.append(f"{m.group(1)} = {m.group(2)}\n")
open(dst, "w", newline="\n").writelines(keep)
print("linhas mantidas:", len(keep))

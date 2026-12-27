#!/usr/bin/env python3
"""psy-fpmix.py PROF BINARY [n] — nas n funções traduzidas mais quentes do perfil (thread do jogo), conta no
código as instruções de ponto flutuante: double (d-reg), float (s-reg), conversões fcvt, divisões/raízes double.
Peso = amostras da função. Estima quanto do tempo poderia mudar com x87 em float (só div/sqrt/fcvt mudam de custo no A35)."""
import bisect, collections, re, subprocess, sys
prof, binary = sys.argv[1], sys.argv[2]; n = int(sys.argv[3]) if len(sys.argv) > 3 else 40
syms = []
for line in subprocess.run(["aarch64-linux-gnu-nm", "-n", "--defined-only", binary], capture_output=True, text=True).stdout.splitlines():
    f = line.split()
    if len(f) == 3 and f[1] in "tT": syms.append((int(f[0], 16), f[2]))
addrs = [a for a, _ in syms]; main = dict((s, a) for a, s in syms)["main"]
base = None; cnt = collections.Counter(); total = 0
for line in open(prof):
    f = line.split()
    if f[0] == "base": base = int(f[1], 16); continue
    if len(f) != 1: continue
    pc = int(f[0], 16) - (base - main); i = bisect.bisect_right(addrs, pc) - 1
    total += 1
    if i >= 0 and syms[i][1].startswith("sub_"): cnt[syms[i][1]] += 1
agg = collections.Counter(); covered = 0
for name, w in cnt.most_common(n):
    dis = subprocess.run(["aarch64-linux-gnu-objdump", "-d", "--no-show-raw-insn", "--disassemble=" + name, binary], capture_output=True, text=True).stdout
    ins = [l.split("\t")[1:] for l in dis.splitlines() if re.match(r"^\s+[0-9a-f]+:\t", l)]
    c = collections.Counter()
    for parts in ins:
        op = parts[0].strip() if parts else ""; args = parts[1] if len(parts) > 1 else ""
        c["all"] += 1
        if op.startswith("fcvt") or op in ("scvtf", "ucvtf"): c["cvt"] += 1
        elif op.startswith("f"):
            if re.search(r"\bd\d+", args): c["fd"] += 1
            if re.search(r"\bs\d+", args): c["fs"] += 1
            if op in ("fdiv", "fsqrt") and re.search(r"\bd\d+", args): c["divsqrt_d"] += 1
    for k, v in c.items(): agg[k] += w * v / max(c["all"], 1)
    covered += w
    print("%-14s %5.2f%%  insns %5d  fp-double %4d  fp-float %4d  fcvt %4d  fdiv/fsqrt(d) %3d" % (name, 100.0 * w / total, c["all"], c["fd"], c["fs"], c["cvt"], c["divsqrt_d"]))
print("cobertura: %.1f%% das amostras da thread do jogo; nessas, por amostra ponderada: fp-double %.1f%%, fp-float %.1f%%, fcvt %.1f%%, fdiv/fsqrt double %.2f%% das instruções estáticas"
      % (100.0 * covered / total, 100 * agg["fd"] / covered, 100 * agg["fs"] / covered, 100 * agg["cvt"] / covered, 100 * agg["divsqrt_d"] / covered))

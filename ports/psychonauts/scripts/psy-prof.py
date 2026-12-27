#!/usr/bin/env python3
"""psy-prof.py PROF BINARY [top] [LIBDIR] — symboliza o perfil do cpu_sampler (v12+) do R36S.
PROF: arquivo do PSYNX_CPU_PROFILE (linhas 'ADDR' = thread do jogo, 'TAG ADDR' = outra thread; 'base X'),
PROF.maps ao lado. BINARY: o psychonauts.aarch64 não strippado da mesma versão (nm). LIBDIR: cópias das
bibliotecas do console (símbolos dinâmicos mais próximos; em libs sem símbolos internos, o nome é só indicativo)."""
import bisect, collections, os, subprocess, sys
prof, binary = sys.argv[1], sys.argv[2]
top = int(sys.argv[3]) if len(sys.argv) > 3 else 40
libdir = sys.argv[4] if len(sys.argv) > 4 else None
maps = []
for line in open(prof + ".maps"):
    f = line.split()
    a, b = (int(x, 16) for x in f[0].split("-"))
    maps.append((a, b, int(f[2], 16), f[5] if len(f) > 5 else "[anon]"))
def symtab(path, dynamic):
    out = subprocess.run(["aarch64-linux-gnu-nm", "-n", "--defined-only"] + (["-D"] if dynamic else []) + [path],
                         capture_output=True, text=True).stdout
    syms = []
    for line in out.splitlines():
        f = line.split()
        if len(f) >= 3 and f[1] in "tTwWiI":
            syms.append((int(f[0], 16), f[2]))
    return [s[0] for s in syms], syms
def loads(path):
    out = subprocess.run(["aarch64-linux-gnu-readelf", "-lW", path], capture_output=True, text=True).stdout
    r = []
    for line in out.splitlines():
        f = line.split()
        if f and f[0] == "LOAD": r.append((int(f[1], 16), int(f[2], 16), int(f[4], 16)))
    return r
addrs, syms = symtab(binary, False)
main_nm = dict((n, a) for a, n in syms).get("main")
libs = {}
def libsym(name, fileoff):
    if not libdir: return name
    if name not in libs:
        p = os.path.join(libdir, name)
        libs[name] = None
        if os.path.exists(p):
            a, s = symtab(p, False)
            if not s: a, s = symtab(p, True)
            libs[name] = (a, s, loads(p))
    t = libs[name]
    if not t: return name
    a, s, ld = t
    va = fileoff
    for off, vaddr, size in ld:
        if off <= fileoff < off + size: va = fileoff - off + vaddr
    i = bisect.bisect_right(a, va) - 1
    return "%s:%s" % (name, s[i][1] if i >= 0 else hex(va))
base = None; samples = collections.defaultdict(list)
for line in open(prof):
    f = line.split()
    if f[0] == "base": base = int(f[1], 16); continue
    if f[0] == "present": continue
    if len(f) == 1: samples[0].append(int(f[0], 16))
    else: samples[int(f[0])].append(int(f[1], 16))
bias = base - main_nm
def where(pc):
    for a, b, off, name in maps:
        if a <= pc < b:
            if "psychonauts.aarch64" in name:
                i = bisect.bisect_right(addrs, pc - bias) - 1
                return ("bin", syms[i][1] if i >= 0 else "?")
            short = name.rsplit("/", 1)[-1]
            return ("lib", libsym(short, pc - a + off) if short.startswith("lib") else short)
    return ("?", "?")
def cat(kind, name):
    if kind == "lib": return name.split(":")[0]
    if name.startswith("sub_"): return "jogo traduzido (sub_*)"
    return "runtime/host"
for tag in sorted(samples):
    s = samples[tag]; n = len(s)
    fn = collections.Counter(); cats = collections.Counter()
    for pc in s:
        k, name = where(pc); fn[(k, name)] += 1; cats[cat(k, name)] += 1
    print("== thread %s: %d amostras" % ({0: "jogo", 1: "render"}.get(tag, tag), n))
    for c, v in cats.most_common(12): print("  %6.2f%%  %s" % (100.0 * v / n, c))
    print("  -- funções")
    for (k, name), v in fn.most_common(top): print("  %6.2f%%  %s" % (100.0 * v / n, name))

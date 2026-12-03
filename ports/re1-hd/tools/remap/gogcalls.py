# usage: gogcalls.py EXE OUT_PREFIX  (cwd = RE1-Remake-Recomp)
# linear-disassembles the GOG exe code, finds function starts from gen/*.c (void F_xxxx), and dumps every
# "call dword ptr [reg+off]" (D3D9 vtable candidates) and direct calls, grouped by function.
import sys, re, glob, bisect
sys.path.insert(0, "framework/win32/tools")
import pe32, capstone as cs
exe, out = sys.argv[1], sys.argv[2]
pe = pe32.PE32(exe)
md = cs.Cs(cs.CS_ARCH_X86, cs.CS_MODE_32); md.skipdata = True
fns = []
for f in glob.glob(sys.argv[3] + "/code_*.c"):
    for m in re.finditer(r"^void F_([0-9a-f]+)\(", open(f).read(), re.M): fns.append(int(m.group(1), 16))
fns.sort()
lst = open(out + ".lst", "w")
calls = []
for _, va, vs, fo, fs, ch in pe.code:
    data = pe.read(va, vs)
    for i in md.disasm(data, va):
        lst.write("%x: %s %s\n" % (i.address, i.mnemonic, i.op_str))
        if i.mnemonic == "call":
            m = re.match(r"dword ptr \[(e..) \+ (0x[0-9a-f]+|\d+)\]$", i.op_str)
            if m: calls.append((i.address, "vt", int(m.group(2), 16 if m.group(2).startswith("0x") else 10), m.group(1), i.size))
            elif i.op_str.startswith("0x"): calls.append((i.address, "dir", int(i.op_str, 16), "", i.size))
            else: calls.append((i.address, "ind", 0, i.op_str, i.size))
lst.close()
with open(out + ".calls", "w") as o:
    for a, k, v, r, sz in calls:
        k2 = bisect.bisect_right(fns, a) - 1
        o.write("%x %s %x %s %d F_%x\n" % (a, k, v, r, sz, fns[k2] if k2 >= 0 else 0))
print(len(fns), "functions", len(calls), "calls")

# usage: imports.py EXE gog.lst  (cwd = RE1-Remake-Recomp): call/jmp sites through d3d9 / steam_api IAT slots
import sys, re
sys.path.insert(0, "framework/win32/tools")
import pe32
pe = pe32.PE32(sys.argv[1])
want = {s: n for s, n in pe.iat.items() if n.lower().startswith(("d3d9", "steam_api", "d3dx9"))}
for s, n in sorted(want.items()): print("slot %x %s" % (s, n))
for ln in open(sys.argv[2]):
    m = re.search(r"(call|jmp) dword ptr \[0x([0-9a-f]+)\]", ln)
    if m and int(m.group(2), 16) in want and m.group(1) == "call" or (m and int(m.group(2), 16) in want):
        print(ln.split(":")[0], m.group(1), want[int(m.group(2), 16)])

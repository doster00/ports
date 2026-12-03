# usage: final.py sites.json assign.json gog.calls exe outdir   (cwd = RE1-Remake-Recomp)
# builds patches-gog.txt, native-gog.txt and tabela-steam-gog.md from the DP assignment + manual resolutions
import sys, json, re, collections, bisect
sys.path.insert(0, "framework/win32/tools")
import pe32
sites = json.load(open(sys.argv[1])); assign = json.load(open(sys.argv[2])); exe = sys.argv[4]; out = sys.argv[5]
pe = pe32.PE32(exe)
fnstarts = sorted({int(l.split()[-1][2:], 16) for l in open(sys.argv[3])})
def fn_of(a): return fnstarts[bisect.bisect_right(fnstarts, a) - 1]
def insn(a):
    b = pe.read(a, 6)
    if b[0] == 0xFF and (b[1] & 0xF8) == 0x90: return b[:6]     # call [reg+disp32]
    if b[0] == 0xFF and (b[1] & 0xF8) == 0x50: return b[:3]     # call [reg+disp8]
    if b[0] == 0xFF and (b[1] & 0xF8) == 0x10: return b[:2]     # call [reg]
    if b[0] == 0xE8: return b[:5]
    if b[0] == 0x0F and b[1] == 0x85: return b[:6]
    return b[:6]
# per-site resolutions that the DP cannot make: addr -> (gog addr, conf, evidence)
M = {
 0x7bdb5b: (0x766d8b, "A", "call thunk 0xbdc446 = jmp [d3d9!D3DPERF_SetOptions]; offset relativo +0xb igual ao do Steam (F_7bdb50 -> F_766d80)"),
 0x7bdb60: (0x766d90, "A", "call thunk 0xbdc44c = jmp [d3d9!D3DPERF_GetStatus]; +5 do anterior, igual ao Steam"),
 0x7bdce8: (0x766f2c, "A", "único call ao thunk 0xbdc440 = jmp [d3d9!Direct3DCreate9] em todo o exe, dentro de F_766d80"),
 0x7baa0f: (0x763b7f, "A", "jne rel8 (75 72) depois de `test dl,7` (largura multipla de 8) em F_763af0; 7baa0f-7ba9e1 = 0x2e = 763b7f-763b51 (EnumAdapterModes)"),
 0x891164: (0x85ae31, "A", "único `call [steam_api!SteamAPI_RunCallbacks]` do laço de mensagens F_85adc0, seguido de call F_85c4c0 (o CreateDevice/Reset mapeado)"),
 0x7b9654: (0x76276c, "A", "call [reg+0x9c] SetDepthStencilSurface em F_762650 (função de desligamento: depois vêm 2 Release a +0x1a, como no Steam)"),
 0x7b972c: (0x762815, "A", "call [reg+8] Release; par 762815/76282f separado por 0x1a = 7b972c/7b9746"),
 0x7b9746: (0x76282f, "A", "call [reg+8] Release; par separado por 0x1a como no Steam"),
 0x9de5d3: (0x9c34d3, "B", "destrutor de wrapper (Release de [this+0x14], +0x13 da função); F_9c34c0 e F_9c3510 são gêmeos: a ordem entre os dois é só inferida (a mesma nativa N_s_release vale para ambos)"),
 0x9de633: (0x9c3523, "B", "idem: gêmeo F_9c3510 (+0x13); troca de ordem com 9de5d3 não muda o efeito"),
 0x9de745: (0x9c344b, "A", "Release de [this+0x34] no fim do destrutor grande de textura F_9c3380 (+0xcb; Steam +0xc5), único com esse tamanho"),
 0x9e0104: (0x9c4e84, "A", "Release (call [reg+8]) em F_9c4dd0 a 0x1c do início de F_9c4ea0, igual a 9e0104 -> 9e0120"),
 0xb778e8: (0xb596c4, "A", "Release (call [reg+8]) 1/3 em F_b59680, a 0x3cc antes de F_b59af0 (carga do pacote); 3 Release espaçados 0x30/0x30 (Steam 0x2f/0x30)"),
 0xb77917: (0xb596f4, "A", "Release 2/3 de F_b59680"),
 0xb77947: (0xb59724, "A", "Release 3/3 de F_b59680 (PixelShader9::Release no Steam)"),
 0xa057c3: (0x9eb733, "A", "Release +0x13 do destrutor F_9eb720, 0x50 antes de F_9eb770 (Steam 0x60: padding)"),
 0xa05b53: (0x9eba83, "A", "Release +0x13 do destrutor F_9eba70, 0x50 antes de F_9ebac0 (CreateIB+Lock+Unlock)"),
 0xa059fd: (0x9ebd4d, "B", "Release +0xd de F_9ebd40 (função de 0x20 B, mesmo corpo/offset do Steam F_a059f0); o Steam a coloca entre CreateVB e Unlock, a GOG entre CreateIB e Unlock (provável ICF do linker)"),
}
sites.append([0x7baa0f, ';', 'F_7ba960', None, None, None, 'F_7ba960: the engine drops display modes whose width is not a multiple of 8 (1710x1112 ...): keep them'])
sites.sort(key=lambda x: x[0])
rows = []; native = []
ok = 0
for s in sites:
    a, nat, fn, iface, meth, off, cm = s
    note = ""
    if a in M:
        g, conf, ev = M[a]
    elif nat is None: continue
    else:
        g = conf = None; ev = ""
        if fn in assign and assign[fn]:
            top = assign[fn][0]
            for sa, ga in top[2]:
                if sa == a: g = ga; gf = top[1]
            if g is not None:
                rel_s = a - int(fn[2:], 16); rel_g = g - int(gf[2:], 16)
                conf = "A"
                ev = "vt+0x%x %s::%s; %s -> %s; rel Steam +0x%x / GOG +0x%x (%+d)" % (off, iface, meth, fn, gf, rel_s, rel_g, rel_g - rel_s)
    if g is None:
        rows.append((a, nat, None, "F", "sem equivalente", cm)); continue
    ok += 1
    rows.append((a, nat, g, conf, ev, cm))
extras = [(0x9eb963, "N_s_create_vb", "CreateVertexBuffer na função 'construtor' F_9eb8e0 (sem par patchado no Steam); mesma assinatura, patch preventivo"),
          (0x9ebcba, "N_s_create_ib", "CreateIndexBuffer na função 'construtor' F_9ebc30 (sem par patchado no Steam); patch preventivo")]
with open(out + "/patches-gog.txt", "w") as f:
    f.write("# GOG bhd.exe (sha256 eaa30a27...): sites @call remapeados do patches.txt do Steam. Formato: ADDR @call N_nome   # steam ADDR [A=achado B=ambíguo] detalhe\n")
    f.write("# Gerado por tools/remap/final.py; evidência por linha em tabela-steam-gog.md\n")
    for a, nat, g, conf, ev, cm in rows:
        if g is None: f.write("# FALTANDO steam %x %s   # %s\n" % (a, nat, cm)); continue
        directive = ";" if nat == ";" else "@call %s" % nat
        f.write("%x %s   # steam %x [%s] %s\n" % (g, directive, a, conf, cm[:70]))
    f.write("# --- extras (o Steam não os patcheou; ver tabela) ---\n")
    for g, nat, ev in extras: f.write("%x @call %s   # EXTRA [B] %s\n" % (g, nat, ev[:60]))
with open(out + "/tabela-steam-gog.md", "w") as f:
    f.write("| Steam | GOG | nativa | achado | bytes GOG | evidência |\n|---|---|---|---|---|---|\n")
    for a, nat, g, conf, ev, cm in rows:
        if g is None: f.write("| %x | — | %s | faltando | | %s |\n" % (a, nat, cm)); continue
        f.write("| %x | %x | %s | %s | `%s` | %s |\n" % (a, g, nat, {"A": "achado", "B": "ambíguo"}[conf], pe.read(g, 6).hex(" ") if False else insn(g).hex(" "), ev))
    for g, nat, ev in extras:
        f.write("| — | %x | %s | extra | `%s` | %s |\n" % (g, nat, insn(g).hex(" "), ev))
cnt = collections.Counter(r[3] for r in rows)
print("sites", len(rows), dict(cnt))

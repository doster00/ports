# resume a rodada do sm3gles: status.txt, val.txt e *.val de um diretório de saída
import sys, os, re, collections
out = sys.argv[1]
st = open(os.path.join(out, "status.txt")).read().split("\n")
ok = [l for l in st if l.startswith("OK ")]
f_sm3 = [l for l in st if l.startswith("FAIL_SM3")]
f_spvc = [l for l in st if l.startswith("FAIL_SPVC")]
crash = [l for l in st if l.startswith("CRASH")]
val = [l.split(" ", 1) for l in open(os.path.join(out, "val.txt")).read().split("\n") if l.strip()]
vbad = [n for rc, n in val if rc != "0"]
def kind(l): return "vs" if "/vs_" in l or " vs_" in l else "ps"
print("convertidos (SPIRV-Cross ok): %d  [vs %d, ps %d]" % (len(ok), sum(kind(l)=="vs" for l in ok), len(ok)-sum(kind(l)=="vs" for l in ok)))
print("falha sm3->SPIR-V: %d   falha SPIRV-Cross/ajustes: %d   processo morto: %d" % (len(f_sm3), len(f_spvc), len(crash)))
print("glslang: %d validados, %d com erro, %d ok" % (len(val), len(vbad), len(val) - len(vbad)))
def norm(m): return re.sub(r"0x[0-9a-f]+|\b\d+\b|_[0-9a-f]{8}\b|'[^']*'", "#", m).strip()
for title, lines in (("sm3->SPIR-V", f_sm3), ("SPIRV-Cross", f_spvc), ("morto", crash)):
    c = collections.Counter(norm(l.split(" ", 2)[2]) if l.count(" ") >= 2 else l for l in lines)
    for m, n in c.most_common(15): print("  [%s] %d x %s" % (title, n, m))
c = collections.Counter(); ex = {}
for n in vbad:
    txt = open(os.path.join(out, n + ".val")).read()
    errs = [l for l in txt.split("\n") if l.startswith("ERROR: 0:")]
    key = norm(re.sub(r"^ERROR: 0:\d+: ", "", errs[0])) if errs else txt.strip()[:100]
    c[key] += 1; ex.setdefault(key, n)
for m, k in c.most_common(25): print("  [glslang] %d x %s   (ex. %s)" % (k, m, ex[m]))
flags = collections.Counter(); nsamp = collections.Counter(); dropped = 0
for l in ok:
    m = re.search(r"flags=(\d+) dropped=(\d+)", l); flags[int(m.group(1))] += 1; dropped += int(m.group(2))
for r in open(os.path.join(out, "sm3_gles_shaders.inc")):
    m = re.search(r"\}, \d+, (\d+), \{[^}]*\}\},$", r.strip())
    if m: nsamp[int(m.group(1))] += 1
print("flags (1 teste alfa, 2 clip distance): %s; instruções descartadas após demote: %d" % (dict(flags), dropped))
print("samplers GLSL por shader (com variantes shadow): %s" % dict(sorted(nsamp.items())))
print("shaders com > 16 samplers: %d" % sum(v for k, v in nsamp.items() if k > 16))

#!/usr/bin/env bash
set -euo pipefail
work="$HOME/re1-hd-work"
exec > /mnt/d/Projetos/ports/re1-hd/experiments/phase1-unsupported-audit.log 2>&1
source "$work/venv/bin/activate"
python - "$HOME/re1-hd-gog/bhd.exe" "$work/gog/gen" <<'PY'
import collections, glob, importlib.util, re, sys
import lief
exe, gen = sys.argv[1:]
pe = lief.parse(exe)
sections = [(s.name, pe.optional_header.imagebase + s.virtual_address,
             pe.optional_header.imagebase + s.virtual_address + max(s.virtual_size, s.sizeof_raw_data)) for s in pe.sections]
fn = None
hits = []
all_text = ''
for path in glob.glob(gen + '/*.c'):
    text = open(path, encoding='utf-8').read()
    all_text += text
    for line_no, line in enumerate(text.splitlines(), 1):
        m = re.match(r'void (F_[0-9a-f]+)\(CPU \*c\)', line)
        if m: fn = m.group(1)
        if 'bad_insn(c,' in line:
            m = re.search(r'bad_insn\(c, 0x([0-9a-f]+)u', line)
            addr = int(m.group(1), 16) if m else None
            sec = next((name for name, lo, hi in sections if lo <= addr < hi), 'outside image')
            hits.append((fn, addr, sec, path.rsplit('/', 1)[-1], line_no, line.strip()))
print('BAD_INSN_COUNT=%d' % len(hits))
non_int3 = [h for h in hits if '"int3"' not in h[-1]]
print('UNSUPPORTED_NON_INT3_COUNT=%d' % len(non_int3))
spec = importlib.util.spec_from_file_location('recomp_w32', '/home/usuario/re1-hd-work/RE1-Remake-Recomp/framework/win32/tools/recomp_w32.py')
mod = importlib.util.module_from_spec(spec); spec.loader.exec_module(mod)
tr = mod.Translator(exe)
counts = collections.Counter()
direct_calls = collections.Counter(re.findall(r'(?<!void )\bF_([0-9a-f]+)\(c\)', all_text))
for fn, addr, sec, path, line_no, line in non_int3:
    faddr = int(fn[2:], 16)
    strength = 'strong' if faddr in tr.strong else 'weak'
    mnemonic = re.search(r'"([a-z0-9]+)', line).group(1)
    counts[(mnemonic, strength)] += 1
    print('%s start=%s instruction=0x%08x section=%s class=%s direct_calls=%d generated=%s:%d' % (fn, fn[2:], addr, sec, strength, direct_calls[fn[2:]], path, line_no))
print('UNSUPPORTED_BY_MNEMONIC_AND_DISCOVERY=%s' % dict(sorted(counts.items())))
PY

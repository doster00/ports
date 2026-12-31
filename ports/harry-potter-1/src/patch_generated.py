#!/usr/bin/env python3
# patch_generated.py <generated/game> <saida> <binario ja ligado>: prepara o codigo traduzido para o compilador render mais.
# 1. chamada direta (__imp__sub_X) quando ninguem substitui a funcao (no binario ligado, sub_X e __imp__sub_X no mesmo endereco): assim pode ser embutida
# 2. tira X86_BARRIER() de lacos com contador proprio; fica nos que podem esperar memoria escrita por outra thread e nos que chamam funcoes
import sys, re, os, glob, subprocess
src, dst, binary = sys.argv[1:4]
addr = {}
for l in subprocess.run(['nm', '--defined-only', binary], capture_output=True, text=True, check=True).stdout.splitlines():
    a, _, n = l.split(' ', 2)
    if 'sub_' in n: addr[n] = a
free = {n[7:] for n in addr if n.startswith('__imp__sub_') and addr.get(n[7:]) == addr[n]}
hooked = {n[7:] for n in addr if n.startswith('__imp__sub_') and addr.get(n[7:]) != addr[n]}
print(len(free), 'livres;', len(hooked), 'substituidas')
if len(free) < 5000 or not hooked: sys.exit('binario sem os simbolos esperados')
R = {'eax', 'ebx', 'ecx', 'edx', 'esi', 'edi', 'ebp'}
INS = re.compile(r'^\s*// [0-9A-F]{8} (\S+)\s*(.*)$')
def counted(body):
    ins = [m.groups() for m in map(INS.match, body) if m]
    if not ins or not ins[-1][0].startswith('j') or ins[-1][0] == 'jmp': return False
    if any(o in ('call', 'int', 'pause', 'xchg', 'lock', 'cmpxchg', 'xadd') or o.startswith('lock') or o.startswith('rep') for o, _ in ins): return False
    setter = None
    for op, a in ins[:-1]:
        if op in ('cmp', 'test', 'add', 'sub', 'inc', 'dec', 'and', 'or', 'xor', 'shl', 'shr', 'sar', 'neg', 'comiss', 'ucomiss', 'sahf', 'sbb', 'adc', 'imul', 'bt', 'fcomi', 'fcomip'): setter = (op, a)
    if not setter or setter[0] not in ('cmp', 'test', 'add', 'sub', 'inc', 'dec') or '[' in setter[1]: return False
    regs = [x.strip() for x in setter[1].split(',') if x.strip() in R]
    if not regs or any(x.strip() not in R and not re.match(r'^-?(0x)?[0-9A-F]+$', x.strip()) for x in setter[1].split(',')): return False
    steps = False
    for r in regs:
        for op, a in ins[:-1]:
            p = [x.strip() for x in a.split(',')]
            if not p or p[0] != r or op in ('cmp', 'test', 'push'): continue
            if op in ('inc', 'dec') or (op in ('add', 'sub') and len(p) > 1 and '[' not in p[1]): steps = True
            elif op == 'mov' and len(p) > 1 and re.match(r'^(dword ptr )?\[' + r + r'\b', p[1]): steps = True   # lista: o proprio endereco anda
            else: return False
    return steps
os.makedirs(dst, exist_ok=True); kept = dropped = calls = 0
CALL = re.compile(r'(?<![A-Za-z0-9_])(sub_[0-9A-F]{8})\(ctx, base\)')
for f in glob.glob(src + '/*'):
    o = os.path.join(dst, os.path.basename(f)); t = open(f, encoding='utf-8', errors='surrogateescape').read(); was = t
    if f.endswith('.cpp') and 'x86_recomp.' in f:
        def direct(m):
            global calls
            if m[1] in free: calls += 1; return '__imp__' + m[0]
            return m[0]
        t = CALL.sub(direct, t); lines = t.split('\n'); label = {}
        for i, l in enumerate(lines):
            if l.startswith('X86_FUNC('): label = {}
            elif l.startswith('loc_') and l.endswith(':'): label[l[:-1]] = i
            elif 'X86_BARRIER(); goto ' in l:
                g = re.search(r'X86_BARRIER\(\); goto (loc_\w+);', l)
                if g and g[1] in label and i - label[g[1]] < 400 and counted(lines[label[g[1]]:i]): lines[i] = l.replace('X86_BARRIER(); ', ''); dropped += 1
                else: kept += 1
        t = '\n'.join(lines)
    if os.path.basename(f) == 'x86_recomp_shared.h': t += '\n' + '\n'.join(f'X86_EXTERN_FUNC(__imp__{n});' for n in sorted(free)) + '\n'
    if not os.path.exists(o) or open(o, encoding='utf-8', errors='surrogateescape').read() != t: open(o, 'w', encoding='utf-8', errors='surrogateescape', newline='\n').write(t)
print(calls, 'chamadas diretas;', dropped, 'barreiras tiradas,', kept, 'mantidas')

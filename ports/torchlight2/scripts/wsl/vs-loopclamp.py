#!/usr/bin/env python3
"""Experimento: limita a 8 voltas os laços de um VS traduzido (sai quando i >= contagem OU i >= 8). Uso: vs-loopclamp.py <entrada.spvasm> <saida.spvasm>
Acha cada 'OpSGreaterThanEqual %bool %i %n' cujo resultado é gravado na variável testada no bloco de continue de um OpLoopMerge."""
import re, sys
src = open(sys.argv[1]).read().split('\n')
out = []; n = 0; added = False
for l in src:
    m = re.match(r'^(\s*)(%\w+) = OpSGreaterThanEqual %bool (%\w+) (%\w+)$', l)
    if m:
        ind, res, a, b = m.groups(); n += 1
        out.append(f'{ind}{res}_o = OpSGreaterThanEqual %bool {a} {b}')
        out.append(f'{ind}{res}_c = OpSGreaterThanEqual %bool {a} %int_8_tl')
        out.append(f'{ind}{res} = OpLogicalOr %bool {res}_o {res}_c')
        continue
    out.append(l)
    if not added and re.match(r'^\s*%int_1 = OpConstant %int 1$', l):
        out.append('  %int_8_tl = OpConstant %int 8'); added = True
assert added, 'sem %int_1'
open(sys.argv[2], 'w').write('\n'.join(out))
print('comparações trocadas:', n)

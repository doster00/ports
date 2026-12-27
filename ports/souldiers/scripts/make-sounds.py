"""Gera src/sounds.json: efeitos DecompressOnLoad passam a CompressedInMemory (o passo audio do pmunity nao le bundles). Le experiments/assets.tsv."""
import json, collections
by = collections.defaultdict(lambda: [set(), set()])
for l in open('experiments/assets.tsv', encoding='utf8'):
    r = l.rstrip('\n').split('\t')
    if r[1] == 'AudioClip': by[r[0]][0 if r[4] == '0' else 1].add(r[2])
esc = lambda n: ''.join('[' + c + ']' if c in '[]*?' else c for c in n)
edits = []
for b, (d, s) in sorted(by.items()):
    f = 'StreamingAssets/aa/*/' + b + '*.bundle'
    if d & s: raise SystemExit('mesmo nome em streaming e descomprimido: %s %s' % (b, d & s))
    if d and not s: edits.append({'file': f, 'class': 'AudioClip', 'set': {'m_LoadType': 1}})
    else: edits += [{'file': f, 'class': 'AudioClip', 'name': esc(n), 'set': {'m_LoadType': 1}} for n in sorted(d)]
json.dump({'about': 'sound effects stay compressed in memory (92 MB of PCM otherwise); streamed music untouched', 'steps': {'sounds': edits}},
          open('src/sounds.json', 'w', encoding='utf8', newline='\n'), ensure_ascii=True, indent=0)
print(len(edits), 'edicoes')

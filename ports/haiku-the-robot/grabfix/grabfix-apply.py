#!/usr/bin/env python3
"""Haiku the Robot: aplica grabfix.json nos arquivos que o setup converteu (gancho post_convert).

Uso: grabfix-apply.py <grabfix.json> <pasta de dados do jogo convertida>

Dois shaders que leem a cópia da tela (Custom/Scanlines, Blendmodes/Subtract) foram convertidos do Direct3D
11 com a inversão vertical do Direct3D: no OpenGL ES a parte de cima aparece espelhada embaixo. O patch troca
só esses bytes. Cada arquivo só é mudado se o md5 for o do arquivo que o patch espera (o mesmo jogo e o
mesmo conversor); senão fica como está e o motivo vai para o log. Só usa a biblioteca padrão do Python.
"""
import sys, os, json, hashlib, base64


def md5(path):
    h = hashlib.md5()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


patch = json.load(open(sys.argv[1]))
data = sys.argv[2]
for fname, p in patch.items():
    path = os.path.join(data, fname)
    if not os.path.isfile(path):
        print('grabfix: %s não encontrado: nada feito' % fname)
        continue
    if os.path.getsize(path) != p['size']:
        print('grabfix: %s tem outro tamanho (outra versão do jogo ou do conversor): nada feito' % fname)
        continue
    m = md5(path)
    if m == p['md5_after']:
        print('grabfix: %s (%s) já corrigido' % (fname, p['shader']))
        continue
    if m != p['md5_before']:
        print('grabfix: %s não é o arquivo esperado (md5 %s): nada feito' % (fname, m))
        continue
    with open(path, 'r+b') as f:
        for off, old, new in p['ranges']:
            old, new = base64.b64decode(old), base64.b64decode(new)
            f.seek(off)
            if f.read(len(old)) != old:
                sys.exit('grabfix: %s mudou durante o patch' % fname)
            f.seek(off)
            f.write(new)
        f.flush()
        os.fsync(f.fileno())
    ok = md5(path) == p['md5_after']
    print('grabfix: %s (%s): %s' % (fname, p['shader'], 'corrigido' if ok else 'ERRO: md5 final não confere'))
    if not ok:
        sys.exit(1)

"""Gera level0 com GameManager.preloadScenes = 0 (Minishoot Switch 1.0.6). O jogo passa a carregar o mundo por região
(GameManager.LoadLocation) em vez de pré-carregar tudo (não cabe em 1 GB). Confere o original por SHA-256 e os bytes vizinhos.
Uso: python nopreload.py <level0 original> <saída>"""
import hashlib, sys
src, dst = sys.argv[1], sys.argv[2]
d = bytearray(open(src, 'rb').read())
OFF = 0x2338 + 0x28   # MonoBehaviour pathID 59 (GameManager) + campo preloadScenes
assert d[0x2338:0x2338 + 12] == bytes.fromhex('000000000100000000000000'), 'm_GameObject não é o GameManager (pathID 1)'
assert d[OFF:OFF + 4] in (b'\x01\0\0\0', b'\0\0\0\0'), d[OFF:OFF + 4].hex()
print('original sha256', hashlib.sha256(d).hexdigest(), 'preloadScenes =', d[OFF])
d[OFF] = 0
open(dst, 'wb').write(d)
print('saída    sha256', hashlib.sha256(d).hexdigest(), 'preloadScenes = 0')

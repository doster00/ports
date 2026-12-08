#!/usr/bin/env python3
"""Tails of Iron: textura de luz do URP 2D a 0,15 da tela, como nas versões de console.

O build de PC traz os pipelines de todas as plataformas e o GameLauncher sempre aplica o de Windows. Entre
Windows2DRendererData e NintendoSwitch2DRendererData (e PS4/XboxOne) a única diferença é o renderTextureScale
do estilo de luz "Default": 1,0 no PC, 0,15 nos consoles. No R36S (Mali-G31) as 8 texturas de luz de um quadro
custavam ~30 de ~73 ms de GPU (UA_GL_TRACE_GPU, 08/12/2026).

Troca esses 4 bytes no globalgamemanagers.assets que está DENTRO do APK do port (entrada sem compressão) e
corrige o CRC da entrada (cabeçalho local e diretório central). Só biblioteca padrão. Idempotente.
uso: lightscale.py <TailsofIron.apk> [escala]   (escala padrão 0.15; 1.0 desfaz)
"""
import struct
import sys
import zlib

ENTRY = 'assets/bin/Data/globalgamemanagers.assets'
NAME = b'Windows2DRendererData'


def main():
    apk = sys.argv[1]
    scale = float(sys.argv[2]) if len(sys.argv) > 2 else 0.15
    f = open(apk, 'r+b')
    d = f.read()
    # diretório central: acha a entrada
    eocd = d.rfind(b'PK\x05\x06')
    cd_size, cd_off = struct.unpack_from('<II', d, eocd + 12)
    p = cd_off
    cen = None
    while p < cd_off + cd_size:
        if d[p:p + 4] != b'PK\x01\x02':
            sys.exit('diretório central inválido')
        method, = struct.unpack_from('<H', d, p + 10)
        csize, usize = struct.unpack_from('<II', d, p + 20)
        nlen, xlen, clen = struct.unpack_from('<HHH', d, p + 28)
        loc, = struct.unpack_from('<I', d, p + 42)
        name = d[p + 46:p + 46 + nlen].decode()
        if name == ENTRY:
            cen = (p, method, csize, loc)
            break
        p += 46 + nlen + xlen + clen
    if not cen:
        sys.exit('%s não está no APK' % ENTRY)
    cp, method, size, loc = cen
    if method != 0:
        sys.exit('%s comprimido no APK (método %d)' % (ENTRY, method))
    nlen, xlen = struct.unpack_from('<HH', d, loc + 26)
    start = loc + 30 + nlen + xlen
    data = d[start:start + size]
    # assinatura: m_Name "Windows2DRendererData" e, logo depois, o 1º estilo de luz "Default"
    n = data.find(struct.pack('<i', len(NAME)) + NAME)
    if n < 0 or data.find(NAME, n + 1) >= 0 and data.find(struct.pack('<i', len(NAME)) + NAME, n + 1) >= 0:
        sys.exit('Windows2DRendererData não encontrado (ou repetido): outro build do jogo?')
    anchor = b'\x04\x00\x00\x00\x07\x00\x00\x00Default\x00\x00\x00\x00\x00'
    a = data.find(anchor, n, n + 160)
    if a < 0:
        sys.exit('estilo "Default" não encontrado onde esperado: outro build do jogo?')
    off = a + len(anchor)
    cur, = struct.unpack_from('<f', data, off)
    if abs(cur - scale) < 1e-6:
        print('lightscale: já %.2f' % scale)
        return 0
    if not (0.0 < cur <= 1.0):
        sys.exit('valor inesperado %r no renderTextureScale' % cur)
    new = bytearray(data)
    struct.pack_into('<f', new, off, scale)
    crc = zlib.crc32(new) & 0xffffffff
    f.seek(start + off); f.write(struct.pack('<f', scale))
    f.seek(loc + 14); f.write(struct.pack('<I', crc))
    f.seek(cp + 16); f.write(struct.pack('<I', crc))
    f.close()
    print('lightscale: renderTextureScale da luz Default %.2f -> %.2f (CRC %08x)' % (cur, scale, crc))
    return 0


if __name__ == '__main__':
    sys.exit(main())

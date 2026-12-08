#!/usr/bin/env python3
"""Tails of Iron: o pipeline URP de PC ajustado para a Mali-G31 (R36S). Edita o globalgamemanagers.assets que
está DENTRO do APK do port (entrada sem compressão), sem mudar tamanhos, e corrige o CRC da entrada.

O build de PC traz os pipelines de todas as plataformas e o GameLauncher sempre aplica o de Windows
(WindowsURPAsset -> Windows2DRendererData). Medido com UA_GL_TRACE_GPU no R36S (08/12/2026, quarto do Redgi):
GPU 73 ms/quadro, das quais ~30 nas 8 texturas de luz em 576x324, 4 na LUT de color grading (1024x32), ~28 nos
passes de sprites.

Campos (valores do jogo -> padrão aqui):
  light  Windows2DRendererData, estilo de luz "Default": renderTextureScale 1,0 -> 0,15 (o valor das versões
         Switch/PS4/XboxOne do mesmo build; a única diferença entre os renderers de Windows e Switch)
  lut    WindowsURPAsset m_ColorGradingLutSize 32 -> 16 (LUT 256x16; color grading LDR)
  scale  WindowsURPAsset m_RenderScale 1,0 -> TI_RENDER_SCALE (o mundo é desenhado menor e ampliado; a HUD não)
Só biblioteca padrão. Idempotente (sempre escreve os valores pedidos; 1.0/32/1.0 desfaz tudo).
uso: urptweak.py <TailsofIron.apk> [light=0.15] [lut=16] [scale=1.0]
"""
import struct
import sys
import zlib

ENTRY = 'assets/bin/Data/globalgamemanagers.assets'


def args():
    o = {'light': 0.15, 'lut': 16, 'scale': 1.0}
    for a in sys.argv[2:]:
        k, v = a.split('=')
        o[k] = int(v) if k == 'lut' else float(v)
    if not (0.01 <= o['light'] <= 1 and 16 <= o['lut'] <= 65 and 0.1 <= o['scale'] <= 2):
        sys.exit('valores fora da faixa: %r' % o)
    return o


def entry(d):
    eocd = d.rfind(b'PK\x05\x06')
    cd_size, cd_off = struct.unpack_from('<II', d, eocd + 12)
    p = cd_off
    while p < cd_off + cd_size:
        method, = struct.unpack_from('<H', d, p + 10)
        csize, = struct.unpack_from('<I', d, p + 20)
        nlen, xlen, clen = struct.unpack_from('<HHH', d, p + 28)
        loc, = struct.unpack_from('<I', d, p + 42)
        if d[p + 46:p + 46 + nlen].decode() == ENTRY:
            if method != 0:
                sys.exit('%s comprimido no APK' % ENTRY)
            ln, lx = struct.unpack_from('<HH', d, loc + 26)
            return p, loc, loc + 30 + ln + lx, csize
        p += 46 + nlen + xlen + clen
    sys.exit('%s não está no APK' % ENTRY)


def body_of(data, name):
    """posição do corpo (logo após m_Name alinhado) do objeto de nome único `name`."""
    key = struct.pack('<i', len(name)) + name
    n = data.find(key)
    if n < 0 or data.find(key, n + 1) >= 0:
        sys.exit('%s não encontrado (ou repetido): outro build do jogo?' % name.decode())
    return (n + 4 + len(name) + 3) & ~3


def main():
    o = args()
    apk = sys.argv[1]
    f = open(apk, 'r+b')
    d = f.read()
    cp, loc, start, size = entry(d)
    data = bytearray(d[start:start + size])
    # Renderer2DData: estilo "Default" logo depois do cabeçalho do corpo
    r = body_of(data, b'Windows2DRendererData')
    anchor = b'\x04\x00\x00\x00\x07\x00\x00\x00Default\x00\x00\x00\x00\x00'
    a = data.find(anchor, r, r + 120)
    if a < 0:
        sys.exit('estilo "Default" não encontrado: outro build do jogo?')
    lo = a + len(anchor)
    # URP asset: corpo do URP 10 deste jogo; confere campos vizinhos antes de escrever
    u = body_of(data, b'WindowsURPAsset')
    ver, prev = struct.unpack_from('<ii', data, u)
    dist, = struct.unpack_from('<f', data, u + 100)
    mode, = struct.unpack_from('<i', data, u + 164)
    if (ver, prev) != (6, 5) or abs(dist - 50.0) > 1e-3 or mode != 0:
        sys.exit('WindowsURPAsset com outro layout (versão %d/%d, sombra %.1f, modo %d)' % (ver, prev, dist, mode))
    so, lu = u + 68, u + 168
    old = (struct.unpack_from('<f', data, lo)[0], struct.unpack_from('<i', data, lu)[0], struct.unpack_from('<f', data, so)[0])
    struct.pack_into('<f', data, lo, o['light'])
    struct.pack_into('<i', data, lu, o['lut'])
    struct.pack_into('<f', data, so, o['scale'])
    crc = zlib.crc32(data) & 0xffffffff
    f.seek(start); f.write(data)
    f.seek(loc + 14); f.write(struct.pack('<I', crc))
    f.seek(cp + 16); f.write(struct.pack('<I', crc))
    f.close()
    print('urptweak: light %.2f -> %.2f, lut %d -> %d, render scale %.2f -> %.2f' %
          (old[0], o['light'], old[1], o['lut'], old[2], o['scale']))
    return 0


if __name__ == '__main__':
    sys.exit(main())

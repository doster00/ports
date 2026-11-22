#!/usr/bin/env python3
"""Gera uma copia do runner do GameMaker (libyoyo.so) que informa ao jogo o tamanho REAL da tela.

O runner devolve ao jogo (display_get_width/height) as variaveis g_DeviceWidth/g_DeviceHeight, que o GMLoader-Next nao
atualiza: ficam no valor inicial gravado no .data da biblioteca (1024x768 neste jogo, ou seja, 4:3). Este script le o
libyoyo.so original de dentro do ditto.port e grava uma copia com a resolucao pedida (o launch.sh passa a do console).

Uso: python3 patch-yoyo.py ditto.port <largura> <altura> <saida>
So mexe se achar exatamente o par original 1024x768 em g_DeviceWidth/g_DeviceHeight; senao sai com erro (o launch.sh
entao usa o runner original).
"""
import struct, sys, zipfile

RUNNER = 'lib/arm64-v8a/libyoyo.so'
OLD = struct.pack('<ii', 1024, 768)
DATA_OFF, DATA_SIZE = 0x2795000, 0x2d9840      # secao .data do libyoyo.so deste jogo
KNOWN = 0x27e1d78                              # g_DeviceWidth (simbolo exportado): offset no arquivo


def patch(blob, w, h):
    if blob[KNOWN:KNOWN + 8] == OLD:
        at = KNOWN
    else:                                      # outra versao do runner: procura o par (unico) dentro do .data
        at = blob.find(OLD, DATA_OFF, DATA_OFF + DATA_SIZE)
        if at < 0 or blob.find(OLD, at + 8, DATA_OFF + DATA_SIZE) >= 0:
            return None
    return blob[:at] + struct.pack('<ii', w, h) + blob[at + 8:]


if __name__ == '__main__':
    if len(sys.argv) != 5:
        sys.exit(2)
    port, w, h, out = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    if not (160 <= w <= 8192 and 120 <= h <= 8192):
        sys.exit('resolucao invalida: %dx%d' % (w, h))
    blob = zipfile.ZipFile(port).read(RUNNER)
    new = patch(blob, w, h)
    if new is None:
        sys.exit('nao achei g_DeviceWidth/g_DeviceHeight (1024x768) neste libyoyo.so')
    import os
    os.makedirs(os.path.dirname(out), exist_ok=True)
    tmp = out + '.new'
    open(tmp, 'wb').write(new)
    os.replace(tmp, out)
    print('libyoyo.so ajustado para %dx%d -> %s' % (w, h, out))

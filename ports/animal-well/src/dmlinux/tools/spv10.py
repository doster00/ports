#!/usr/bin/env python3
"""spv10: rebaixa um módulo SPIR-V 1.3 (saída do dmsh_xlate) para SPIR-V 1.0, para drivers Vulkan 1.0 (Mali-G31 r13 do R36S).
Troca a palavra de versão e declara as extensões que o 1.0 exige para o que o 1.3 tem no núcleo:
  StorageBuffer (classe 12)  -> SPV_KHR_storage_buffer_storage_class
  DrawParameters (cap 4427)  -> SPV_KHR_shader_draw_parameters
Recusa (código 3) instruções OpGroupNonUniform*; remove as capabilities GroupNonUniform* (declaradas sem uso pelo dmsh_xlate) e OpModuleProcessed.
Uso: spv10.py entrada.spv saída.spv"""
import struct, sys

def words(b): return list(struct.unpack('<%dI' % (len(b) // 4), b))
def strw(s):
    b = s.encode() + b'\0'; b += b'\0' * (-len(b) % 4)
    return list(struct.unpack('<%dI' % (len(b) // 4), b))

def convert(w):
    if w[0] != 0x07230203: raise SystemExit('não é SPIR-V')
    w[1] = 0x00010000
    out, i, exts, need = w[:5], 5, set(), set()
    insts = []
    while i < len(w):
        op, n = w[i] & 0xffff, w[i] >> 16
        if n == 0: raise SystemExit('instrução de tamanho 0')
        insts.append(w[i:i + n]); i += n
    for ins in insts:
        op = ins[0] & 0xffff
        if op == 10: exts.add(bytes(struct.pack('<%dI' % (len(ins) - 1), *ins[1:])).split(b'\0')[0].decode())
        if op == 17 and ins[1] == 4427: need.add('SPV_KHR_shader_draw_parameters')
        if op == 32 and ins[2] == 12: need.add('SPV_KHR_storage_buffer_storage_class')   # OpTypePointer StorageBuffer
        if op == 59 and ins[3] == 12: need.add('SPV_KHR_storage_buffer_storage_class')   # OpVariable StorageBuffer
        if 333 <= op <= 366: raise SystemExit(3)   # OpGroupNonUniform*: só 1.3
    w[1] = 0x00010000
    added = False
    for ins in insts:
        op = ins[0] & 0xffff
        if op == 330: continue   # OpModuleProcessed (1.1+)
        if op == 17 and 61 <= ins[1] <= 68: continue   # capabilities GroupNonUniform* declaradas sem uso (instruções já recusadas acima)
        if not added and op in (10, 11, 14):   # extensões antes do primeiro OpExtension/OpExtInstImport/OpMemoryModel
            for e in sorted(need - exts):
                s = strw(e); out += [((1 + len(s)) << 16) | 10] + s
            added = True
        out += ins
    return out

if __name__ == '__main__':
    w = convert(words(open(sys.argv[1], 'rb').read()))
    open(sys.argv[2], 'wb').write(struct.pack('<%dI' % len(w), *w))

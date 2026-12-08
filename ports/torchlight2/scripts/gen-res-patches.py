#!/usr/bin/env python3
"""Gera profiles/010090400D366000/patches.py: resolução do modo portátil 1280x720 -> W x H (padrão 640x360).
Uso: gen-res-patches.py <main.text.bin> <saída patches.py> [W H]. Confere cada palavra original (MOVZ do registrador certo)."""
import struct, sys
T = open(sys.argv[1], 'rb').read(); out = sys.argv[2]
W, H = (int(sys.argv[3]), int(sys.argv[4])) if len(sys.argv) > 4 else (640, 360)
def movz(rd, imm): return 0x52800000 | (imm << 5) | rd
sites = [  # (offset, registrador, valor original, novo, motivo)
    (0x131720, 21, 0x500, W, 'troca de modo (notificação): largura portátil'),
    (0x131724, 22, 0x2d0, H, 'troca de modo (notificação): altura portátil'),
    (0x7264c8, 21, 0x2d0, H, 'janela: altura portátil'),
    (0x7264cc, 20, 0x500, W, 'janela: largura portátil'),
    (0x199418c, 27, 0x500, W, 'renderizador: largura portátil'),
    (0x1994190, 8, 0x2d0, H, 'renderizador: altura portátil'),
]
rows = []
for off, rd, ov, nv, why in sites:
    w = struct.unpack_from('<I', T, off)[0]
    assert w == movz(rd, ov), f'{off:#x}: {w:#x} != mov w{rd},#{ov:#x}'
    rows.append(f"    ({off:#x}, '{struct.pack('<I', w).hex()}', '{struct.pack('<I', movz(rd, nv)).hex()}', '{why}: {ov} -> {nv}'),")
src = f'''# Torchlight II (010090400D366000) 1.0.5: resolução do modo portátil reduzida para {W}x{H} (gerado por scripts/gen-res-patches.py).
# O jogo não pede GetDefaultDisplayResolution: escolhe 1920x1080 / 1280x720 por oe::GetOperationMode em três lugares. Usar com DM_OPMODE=0.
CUTS = {{
  'a0c6c2d22dea7933bccce074c54e1b0f': [
{chr(10).join(rows)}
  ],
}}
BINDING = [{{'what': 'resolução portátil {W}x{H}', 'now': 'build', 'goal': 'unreviewed', 'purpose': 'desempenho no R36S (Mali-G31)', 'why': 'constantes MOVZ no código do jogo'}}]
'''
open(out, 'w', encoding='utf-8').write(src); print(src)

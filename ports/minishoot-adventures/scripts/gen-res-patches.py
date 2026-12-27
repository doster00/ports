#!/usr/bin/env python3
"""Gera profiles/010039F01FF3A000/patches.py: resolução do MODO DOCK 1920x1080 -> W x H (padrão 960x540).
O down res só vale em modo dock: o Unity (função 0x9d3300 do main 1.0.6) chama GetOperationMode e, se 1 (dock),
devolve 1920x1080 fixo; no portátil usa outro caminho. O jogo NÃO importa oe::GetDefaultDisplayResolution, então
DM_DISPLAY_W/H do host não tem efeito (medido 09/12/2026). Usar SEMPRE com DM_OPMODE=1.
Uso: gen-res-patches.py <ExeFS/main> <main.text.bin> <saída patches.py> [W H]. Confere cada palavra original."""
import struct, sys
main = open(sys.argv[1], 'rb').read(); T = open(sys.argv[2], 'rb').read(); out = sys.argv[3]
W, H = (int(sys.argv[4]), int(sys.argv[5])) if len(sys.argv) > 5 else (960, 540)
assert main[:4] == b'NSO0', 'main não é NSO'
BID = main[0x40:0x50].hex()
def movz(rd, imm): return 0x52800000 | (imm << 5) | rd
sites = [  # (offset no .text, registrador, original, novo, motivo)
    (0x9d3388, 8, 0x780, W, 'resolução de tela, ramo dock (2.º serviço): largura'),
    (0x9d338c, 9, 0x438, H, 'resolução de tela, ramo dock (2.º serviço): altura'),
    (0x9d33a0, 8, 0x780, W, 'resolução de tela, GetOperationMode==1 (dock): largura'),
    (0x9d33a8, 8, 0x438, H, 'resolução de tela, GetOperationMode==1 (dock): altura'),
]
rows = []
for off, rd, ov, nv, why in sites:
    w = struct.unpack_from('<I', T, off)[0]
    assert w == movz(rd, ov), f'{off:#x}: {w:#x} != mov w{rd},#{ov:#x}'
    rows.append(f"    ({off:#x}, '{struct.pack('<I', w).hex()}', '{struct.pack('<I', movz(rd, nv)).hex()}', '{why}: {ov} -> {nv}'),")
src = f'''# Minishoot' Adventures (010039F01FF3A000) 1.0.6: resolução do MODO DOCK reduzida para {W}x{H} (gerado por scripts/gen-res-patches.py).
# Só vale em modo dock: usar com DM_OPMODE=1. O portátil (DM_OPMODE=0) segue no caminho original.
CUTS = {{
  '{BID}': [
{chr(10).join(rows)}
  ],
}}
BINDING = [{{'what': 'resolução dock {W}x{H}', 'now': 'build', 'goal': 'unreviewed', 'purpose': 'desempenho no RG43H (Mali-G52)', 'why': 'constantes MOVZ no código do jogo'}}]
'''
open(out, 'w', encoding='utf-8').write(src); print(src)

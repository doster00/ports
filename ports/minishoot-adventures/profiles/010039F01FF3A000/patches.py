# Minishoot' Adventures (010039F01FF3A000) 1.0.6: resolução do MODO DOCK reduzida para 960x540 (gerado por scripts/gen-res-patches.py).
# Só vale em modo dock: usar com DM_OPMODE=1. O portátil (DM_OPMODE=0) segue no caminho original.
CUTS = {
  '063ba77add53fc93fc057acf28b3a1bc': [
    (0x9d3388, '08f08052', '08788052', 'resolução de tela, ramo dock (2.º serviço): largura: 1920 -> 960'),
    (0x9d338c, '09878052', '89438052', 'resolução de tela, ramo dock (2.º serviço): altura: 1080 -> 540'),
    (0x9d33a0, '08f08052', '08788052', 'resolução de tela, GetOperationMode==1 (dock): largura: 1920 -> 960'),
    (0x9d33a8, '08878052', '88438052', 'resolução de tela, GetOperationMode==1 (dock): altura: 1080 -> 540'),
  ],
}
BINDING = [{'what': 'resolução dock 960x540', 'now': 'build', 'goal': 'unreviewed', 'purpose': 'desempenho no RG43H (Mali-G52)', 'why': 'constantes MOVZ no código do jogo'}]

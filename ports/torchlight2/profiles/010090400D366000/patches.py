# Torchlight II (010090400D366000) 1.0.5: resolução do modo portátil reduzida para 640x360 (gerado por scripts/gen-res-patches.py).
# O jogo não pede GetDefaultDisplayResolution: escolhe 1920x1080 / 1280x720 por oe::GetOperationMode em três lugares. Usar com DM_OPMODE=0.
CUTS = {
  'a0c6c2d22dea7933bccce074c54e1b0f': [
    (0x131720, '15a08052', '15508052', 'troca de modo (notificação): largura portátil: 1280 -> 640'),
    (0x131724, '165a8052', '162d8052', 'troca de modo (notificação): altura portátil: 720 -> 360'),
    (0x7264c8, '155a8052', '152d8052', 'janela: altura portátil: 720 -> 360'),
    (0x7264cc, '14a08052', '14508052', 'janela: largura portátil: 1280 -> 640'),
    (0x199418c, '1ba08052', '1b508052', 'renderizador: largura portátil: 1280 -> 640'),
    (0x1994190, '085a8052', '082d8052', 'renderizador: altura portátil: 720 -> 360'),
  ],
}
BINDING = [{'what': 'resolução portátil 640x360', 'now': 'build', 'goal': 'unreviewed', 'purpose': 'desempenho no R36S (Mali-G31)', 'why': 'constantes MOVZ no código do jogo'}]

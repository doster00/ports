# Queda do `_CIpow` e corte de coisas pequenas (madrugada de 25/12/2026)

## Queda na sessão do usuário (22/12, 19:07 a 19:12)
`launcher.2.log`: `_CIpow refused: ST(1) 0 to the power ST(0) 1.7272785902023315 … stopped, reason 8`. O runtime parava em qualquer conta
fora do domínio medido no Windows. Agora, só em Linux aarch64, a libm do C responde (`runtime/guest/crt_math_anyway.h`): pow, exp, tan, sin, cos,
atan2, acos, asin, log, sqrt e a matemática das DLLs de som; as 24 primeiras saem no log ("maths outside the measured domain").
Conferido por programa de teste em qemu: 0^1,727 = 0, log 0 = -inf, acos(1,0000001) = NaN; outro control word ainda recusa.
**Não reproduzida no console** (não se sabe a cena); nenhuma conta dessas apareceu nas rodadas desta noite.

## Corte por tamanho na tela (cena padrão, CPU 1008 MHz, 80-84 °C, plano 6000)
O desenho da malha (0x437CA0) pergunta à câmera se cada peça está à vista (0x4CDB70 / 0x4CDC60); as duas funções são embrulhadas no link.
| rodada | regra | ms/quadro | imagem |
|---|---|---|---|
| sa v21b | peças < 0 / 6 / 12 / 20 / 32 / 48 px | 99 / 95 / 90 / 85,5 / 75 / 71 | **errada**: some a mochila do Raz |
| sb2 v22 | peças < 64 / 96 / 128 px | 68 / 63 / 62 | **errada**: Raz sem cabeça, depois some |
| sc v24 | só cenário (entidade em [ebp-8] = 0) < 48 / 64 / 80 | 97 / 96 / 94 | certa, quase sem ganho |
| **sd2 v25** | cenário < 32 + **entidade inteira** < 0 / 16 / 24 / 32 / 48 | 99 / 91 / **84** / 82 / 81 | certa |
- Parte dos 71 ms do v21b era o próprio Raz (25 peças) sumindo: número bom com imagem errada.
- O custo são ~20 entidades de 1 peça a 2500-5000 de distância (20-40 px), atrás do morro: ~1 ms cada uma.
- A entidade é decidida inteira, pela caixa de todas as peças no quadro anterior; histerese de 15%; nada a menos de 600 é cortado.
- Plano 8000 + corte 48 (v22, com o defeito acima) = 81 ms.

**se (v25, 24/24), outras fases, sem corte → com corte:** CARE 92 → 90; CABH 105 → 102; CAKC 172 → **135**; BBA1 113 → 113; SACU 67 → 65; MMI1 113 → 110.
CAGP 157 → 97 não vale como comparação (a câmera mudou). LOMA carregou mas o tempo acabou. Imagem certa nas 7, por captura; sem queda.

## Erros meus desta noite
- `sa` rodou sem forçar o volume, que estava em 40% no fim (o ES o devolve ao religar). `r36s-test.sh` agora zera antes, durante e depois.
- `sa` e `sb` (interrompida) usaram os dados do usuário, e o warp grava autosave: `Profile 1/SavedGame0` ficou com um save de teste (camp, 14 s). Se a
  sessão de 5 min de 22/12 tinha salvo ali, perdeu-se. Agora o teste usa uma cópia e devolve a original (`userdata.user`).

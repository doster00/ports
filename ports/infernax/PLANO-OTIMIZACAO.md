# Plano de otimização — Infernax no R36S (06/12/2026)

Meta: jogável no R36S (RK3326, Mali-G31, ~1 GB, 640x480). Alvo 30 q/s em jogo, mínimo aceitável 20.
O que der certo aqui volta para o RG43H Pro (mesma pilha DroidPlay NVN→Vulkan).

## Ponto de partida
- Host `infernax-nvn` (a89c3d5e) já compilado com `DM_LINUX_VK10`, `MAP_NORESERVE`, `spv10.c` e front DRM
  (receita do Absolum → `animal-well/src/dmlinux`). Em tese abre no R36S sem recompilar. **Nunca rodou lá.**
- RG43H: URP `m_RenderScale=0.75`, swapchain do jogo 1920x1080; título ~40 apresentações/s; gameplay não medido.
- Referência no mesmo R36S: Animal Well (mesma pilha) — GPU ~120 ms/quadro, gargalo GPU; GPU 400→600 MHz deu ~20%;
  malisx2 não acelerou; passe final em tamanho reduzido cortou 38→10 ms (`animal-well/STATUS.md`, seção R36S).

## Regras
- Uma variável por rodada; ABBA em cena fixa de gameplay (mesmo save clonado), 120 s, registrar q/s p50/p95, GPU,
  RSS/swap, temperatura e frequências. Runner: adaptar `animal-well/scripts/r36s-perf-run.sh`.
- Original guardado (`.before-*`) antes de trocar bundle/binário. Volume `Playback` 30% ao religar o ES.
- Não usar swap em arquivo no exFAT (já travou este R36S).

## Fases
0. **Pré-requisitos (usuário):** R36S na rede (IP), permissão para parar o ES, pasta `infernax` copiada no cartão pelo PC.
1. **Boot e linha de base.** Rodar como está (libmali do sistema, GPU 400 MHz). Marcos: abre? memória cabe em ~895 MB?
   imagem certa (captura do front, `DM_FRONT_SHOT`)? Medir título e uma sala de gameplay. Se cair por memória: medir RSS
   por fase antes de mexer.
2. **Resolução de render (maior alavanca esperada).** A tela é 640x480; o jogo desenha 1920x1080×0,75.
   a) URP `m_RenderScale` 0,75 → 0,5 → 0,35 (mesmo método do bundle já editado).
   b) Swapchain/alvo final do jogo em ~640x360 em vez de 1920x1080 (onde o host cria/escala; equivalente ao
      `DM_AW_FINAL_DIV` do Animal Well). Conferir pixel art: nearest, sem borrar HUD/texto.
3. **Relógios.** GPU 400 → 600 MHz (reverter depois do teste, decidir com o usuário se entra no launcher); CPU 1,3 vs 1,37 GHz;
   anotar temperatura (cai a 1008 MHz acima de 80 °C).
4. **Driver.** libmali r13 vs malisx2 0.6.1 (`~/malisx2pkg`, só por `VK_ICD_FILENAMES`). Com malisx2 há timestamps:
   **perfil por passe** de um quadro de gameplay → lista dos passes mais caros.
5. **Cortes de passes caros** (só com aprovação do usuário, mostrando captura antes/depois): pós-processo URP (bloom,
   color grading, vinheta), MSAA/HDR do asset URP, passes só de clear, sombras/luzes 2D se houver.
6. **CPU/memória** (se a GPU deixar de ser o gargalo): perfil da thread principal (perf), `DM_VK_POOL`, threads de job do Unity,
   áudio em taxa menor.
7. **Fechamento:** launcher com detecção do aparelho (R36S x RG43H) e os padrões aprovados; repetir as escolhas boas no RG43H;
   usuário confirma imagem/som/controle/saves; STATUS.md, PORTS.md e entrada na base (`port-knowledge/entries/`).

## Riscos
- 1 GB pode não bastar para Unity 2020 IL2CPP + URP (Animal Well usou ~705 MB sem URP).
- O custo fixo por passe do G31 (~60 passes no AW) pode limitar mesmo com resolução baixa → fase 5 vira obrigatória.

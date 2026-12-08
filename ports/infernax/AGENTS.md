# infernax — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão: Infernax para Nintendo Switch, title ID `010039A016792000`, atualização `v327680`.
- Engine e build: Unity 2020.3.36f1 IL2CPP; `main` build-id `587befd84a0b0dac9359b61f47f0bd95`.
- Rota: DroidPlay NVN→Vulkan em Linux AArch64.
- Console alvo: RG43H Pro (RK3562, Mali-G52, 2 GB); firmware desta unidade não confirmado. Confirme IP e chave do host em `D:/Projetos/claude/port-knowledge/DEVICES.md` antes de conectar.
- O asset URP ativo usa `m_RenderScale=0.75`. O bundle original fica preservado como `data.unity3d.before-urp075` no pacote local e em `captures/urp-scale-075-20261206/` no console. Não altere a extração original nem distribua dados do jogo.
- O launcher usa `DM_OPMODE=0` por padrão (modo portátil); o log registra o valor aplicado. O teste confirmou crop 1280×720, embora a swapchain do jogo continue em 1920×1080.
- O A/B mediu apenas aviso inicial/tela-título; não trate como resultado de gameplay. Evidências e limitações em `experiments/2026-12-06-urp-scale-075.md`.

## Retomar
1. Leia `STATUS.md` (estado, evidência, próximo teste).
2. Sintoma conhecido? `D:/Projetos/claude/port-knowledge/INDEX.md`.
3. Teste no console: `D:/Projetos/claude/port-knowledge/TESTE-NO-CONSOLE.md`.
4. Antes de concluir ganho de desempenho, faça A/B/ABBA na mesma cena e registre também frequência da GPU e temperatura.

## Arquivos desta pasta
| Caminho | Conteúdo |
|---|---|
| `STATUS.md` | estado atual curto |
| `experiments/` | um registro por experimento relevante |
| `src/`, `scripts/` | código e scripts do port |
| `captures/`, `gamedata/`, `build/`, `dist/` | locais, fora do Git |

## Ao terminar
Atualize `STATUS.md`, a linha do port em `D:/Projetos/claude/port-knowledge/PORTS.md` e, se a lição servir a outro jogo,
uma entrada em `D:/Projetos/claude/port-knowledge/entries/`.

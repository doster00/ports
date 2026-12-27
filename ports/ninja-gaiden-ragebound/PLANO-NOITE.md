# Plano de trabalho autônomo — Ninja Gaiden (Switch → RG43H)

Leia antes: `AGENTS.md` (pasta), `STATUS.md`, a triagem em `experiments/`, e no Pipistrello
`muse-handoff/pipistrello/analise-pipistrello.md` + `STATUS.md` (correções 1–9 do tradutor e do host).
O usuário está ausente: decida, registre e siga (memória `feedback-autonomo-ausente`). Uma variável por experimento,
original guardado (`.before-*`), cada teste com timeout e ES restaurado (volume 0 nos testes, ver `DEVICE-TESTING.md`).

## Fase A — guest (no PC/WSL, sem console)
1. Adaptar `src/ng-nx/prepare-bc.py` (hoje aponta para Crypt Custodian e para `~/workspace/...` que **não existe** mais
   no WSL): importar `swpkg` de `D:/Projetos/claude/tools/switch`, ORDER `rtld, main, subsdk0, sdk`, GFX = NVN (não opengl).
2. Gerar a imagem do RomFS mesclado (`gamedata/romfs/` → `romfs.section`). Não há `mkromfs.py` no Graveyard Keeper:
   escrever um gerador RomFS (formato padrão: cabeçalho 0x50, tabelas de diretório/arquivo com hash) ou adaptar
   `src/ng-nx/romfs_extract.py` às avessas. Conferir lendo de volta 423 arquivos com SHA-256.
3. Saída em `build/guest/` (fora do Git).

## Fase B — contrato SDK 19
1. Achar no `sdk` (19.3.15) o equivalente de bootstrap (Pipistrello: sdk+0x4a87b0) e `nv::InitializeGraphics`
   (sdk+0x40c690) por assinatura/strings, não por offset.
2. Comparar layouts NVN SDK18 do `native-pipi` (Window, TextureView 16 B, sampler builder, controle 2176 B) com o SDK 19;
   o host deve abortar com mensagem clara se um tamanho não bater.
3. `build-local.py` → `build/bin/ng-nx` (trocar caminhos `pipistrello` e o `OUT`; ainda depende de `ports/unmetal/src/nextos`).

## Fase C — primeiro quadro no RG43H
1. Confirmar IP/SSH e console livre (pode parar o ES sem perguntar; religar ao fim).
2. Instalar em `/roms/ports/ninjagaiden/` com launcher derivado do Pipistrello (`T2_MEMORY_FLOOR_MIB=0`, zram).
3. Rodar com timeout, coletar log + capturas (`tools/device/raw2png.py`). Fases: relocações → construtores → NVN device →
   primeiro shader coletado → primeiro quadro. Shaders novos: coletar, traduzir, catálogo.
4. Defeito visual: reproduzir a mesma categoria no Pipistrello antes de mexer no tradutor (correção vale para os dois).

## Fase D — se der tempo
Título por captura → injeção A/START → primeira fase; medir q/s e RSS; Wwise (som) e vídeo (multimedia) só registrar.

## Ao parar
Atualizar `STATUS.md` (evidência, binário/hash, próximo teste), linha do PORTS.md, e lição geral em
`port-knowledge/entries/` (ex.: diferenças de layout NVN SDK18→19, gerador de RomFS).

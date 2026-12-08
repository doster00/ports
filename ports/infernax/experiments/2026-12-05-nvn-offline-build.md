# Infernax Switch: análise NVN e build local

- Data: 2026-12-05
- Objetivo: preparar um host Linux ARM64 para testar a cópia extraída pelo usuário no RG43H Pro.
- Origem: `<Downloads>\inf_out`; extração existente fornecida pelo usuário. Título `010039A016792000`, atualização `v327680`.
- Identificação: Unity `2020.3.36f1`, IL2CPP. `main` build-id `587befd84a0b0dac9359b61f47f0bd95`, SHA-256 `3aa443378523c8ef8a47956368ce0e03e28dea90b50c032347852d0aedca85e7`. `subsdk0` é multimídia; `main` importa `nvnBootstrapLoader`. Rota NVN → Vulkan pelo DroidPlay.
- Ferramentas: DroidPlay `f9c4792d9a86ba67381562739c069f40d037943f`; hashes dos scripts de análise em `build/nvn/tool-hashes.txt`.
- Shaders: `shader_split.py` identificou 3.551 shaders (3.540 de RomFS, 11 de `main`); `spv_build.py` traduziu todos, sem falhas, e gerou 5.296 módulos incluindo variantes de profundidade. Os 5.296 passaram `spirv-val --target-env vulkan1.1`.
- NSOs: `main`, `subsdk0` e `sdk` passaram por `patch_nso.py` para o host Linux; os arquivos gerados permanecem em `build/nvn/patched/`, fora de qualquer pacote.
- Host: compilação AArch64 concluída, sem falhas de C ou símbolos indefinidos. SHA-256 `68a9c55b69a16485ece4dd70c31db222cc4102cee92141bb40ec8a1de47ae00b`; Build ID `a89c3d5ed6821ec27862b8b098efaa1f69f34fb6`. Requer símbolos até GLIBC 2.38; não é compatível com ArkOS genérico de glibc ≤2.30.
- Scripts reproduzíveis: `scripts/scan-shaders.sh`, `scripts/translate-shaders.sh`, `scripts/validate-shaders.sh`, `scripts/prepare-nvn.sh`, `scripts/build-nvn.sh` e `scripts/verify-host.sh`. Launcher em `port/Infernax.sh` espera os dados do usuário em `gamedata/romfs`; nenhum dado foi copiado para distribuição.
- Aparelho: alvo alterado para RG43H Pro (RK3562/Mali-G52, 2 GB); firmware desta unidade não confirmado. Ping e TCP/22 em `<IP do console>` falharam; não foi possível confirmar identidade/conexão nem se o aparelho está livre. EmulationStation não foi parado.
- Resultado: validação local de shaders e compilação do host; **nenhuma execução no RG43H**. Imagem, áudio, controle, saves, RSS, temperatura e desempenho seguem sem teste.
- Próximo teste: usuário confirmar IP acessível e disponibilidade do console; então transferir runtime e dados da cópia do usuário, pedir confirmação antes de parar EmulationStation e fazer boot controlado com captura KMS.

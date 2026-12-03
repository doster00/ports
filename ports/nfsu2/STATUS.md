# Need for Speed Underground 2 no RG52 Mini

- 02/12/2026 · Análise do log de um RG52 Mini de terceiro. NFSU2 Recompiled em 1280×720, limite de 60 FPS, idioma espanhol. Firmware e hash do binário não informados.
- Evidência: `C:/Users/usuario/Downloads/log.txt`, SHA256 `24a80d2d334b64ed039b8dfc5c59233f53a3c154fed5179e5184ee95ad8b297c`. Controle RK3562 detectado. Renderização registrada até o quadro 29.400, a 59,8 FPS. O final não registra a causa da interrupção do log.
- O jogador relata carregamento infinito ao sair para a rua na carreira, após escolher o perfil. O log registra tentativas de acesso aos arquivos Free Roam (linhas 2294–2357), depois renderização quase constante (~372–373 chamadas de desenho por quadro) entre os quadros 2.400 e 29.400, cerca de 7min30s. Isso não confirma que a rua apareceu. O underrun isolado do ALSA aparece bem depois da transição.
- Próximo teste: criar um segundo perfil, preservar o original e repetir a saída para a rua com a mesma instalação. Se passar, investigar o estado do perfil antigo. Se repetir, coletar novo log, vídeo da transição e identificação do build para investigar a instalação ou o port.
- Histórico de validação visual do patch 16:9 e de travamento raro no menu no diário indicado em `AGENTS.md`. A sessão do amigo foi analisada apenas pelo log, sem validação visual, auditiva ou funcional dos comandos.

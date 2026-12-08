# 07/12/2026 — triagem, extração e primeira compilação

## Entrada
- `UnMetal [01008F4014A74000][v0].nsp` (555.424.021 bytes) + `UnMetal [01008F4014A74800][v262144].nsp` (36.119.376 bytes).
- Extração: `scripts/wsl/preparar-switch.sh` (nx_extract + chaves do console do usuário em `~/sw/keys/prod.keys`).
  Resultado: display version 1.2.0; ExeFS 5 arquivos (19,1 MB); RomFS 12.260 arquivos (511 MB): `data dictio image movies sound voices`.

## ExeFS
| Módulo | build-id | Observação |
|---|---|---|
| rtld | 8e405c8a… | nnrtld |
| main | fbc3278f… | `C:\develop\unepic_switch\unmetal\GhostSwitch\NX64\Release\bwin.nss`; text 0,76 MiB, `.bss` 164,51 MiB; imports nn::audio(23) os fs hid egl(12) oe mem vi account nv::{Initialize,Finalize}Graphics |
| subsdk0 | ec3b393c… | `opengl` (17,2 MiB text); 34 exports egl/gl, os gl* básicos não exportados (pedidos por eglGetProcAddress) |
| sdk | 2aef2cff… | nnSdk |

NPDM: 47 serviços, pilha principal 1 MiB, prio 44, núcleo 0.

## Preparação e build
- `scripts/wsl/preparar.sh` → `romfs.section` 536.863.984 bytes; 12 segmentos; 26 ganchos; traps: rtld 4, main 0, subsdk0 0, sdk 236; memset do SDK com zero preguiçoso.
- Bases: rtld 0x8000000, main 0x8004000 (0xa59c000), subsdk0 0x125a0000, sdk 0x13f76000.
- `scripts/wsl/build.sh` → `build/bin/unmetal-nx` 3.389.144 bytes, sha256 `ec61b97fa74234cac248f3a87e073059cb4fc95cf7f12a085b2b97b75371810f`,
  DT_NEEDED só libs do sistema.

## Aparelho
Não testado: R36S sem SSH na rede (IPs conhecidos e varredura <IP do console>–60, porta 22).

## 07/12 noite — primeiro teste no R36S (<IP do console>)
- install-r36s.sh ok (552 MB de dados; binário ec61b97f… conferido no aparelho).
- Run 1: STOP AUDREN_REVISION_UNSUPPORTED detail=0x3b564552 (REV11). Correção: REV11 = layouts da REV12 (build.py). Binário fc69ac34….
- Run 2: áudio ok (AUDREN_RENDER sem underrun); STOP UNIMPLEMENTED_IPC_COMMAND EP_APP_FUNCTIONS cmd 0x43 (SetGamePlayRecordingState). Stub ok. Binário a86a656e….
- Run 3: 50 s sem STOP, XX_FPS 59,9–60, RSS 295 MB; kmsgrab não captura no R36S (conhecido).
- Run 4/5: captura GL só com XX_CAPTURE=1 e após esvaziar glGetError; binário 211c2a97…: capturas 10/25/40 s **todas pretas** (extremos 0).
  Saves lidos/gravados, 15 vozes do audren usadas. Próximo: tela preta.

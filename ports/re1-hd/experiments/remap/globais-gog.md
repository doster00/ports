# Endereços globais e offsets: Steam → GOG (bhd.exe eaa30a27…)

| Steam | uso | GOG | situação | evidência |
|---|---|---|---|---|
| `0xd5a048` | `sRender::mpInstance` (`SRENDER` em `rn.h`) | **`0xde4a90`** | achado | é a única global (8 ocorrências) lida logo antes de acessos a `[r+0x33df0]`/`[r+0x433e08/10]`/`[r+0x447ddc]`; `F_762ca0` (SetGammaRamp) faz `mov eax,[0xde4a90]` e `mov edi,[eax+0x98]` e chama o device por `[edi]`, e `F_9ebcd0`/`F_9ebc30` usam `[0xde4a90]+0x98` como device de CreateIndexBuffer |
| `0xc853a8` | tabela alpha func (`apply_shader`, 4 B × índice `(flags>>3)&0xFF`) | **`0xcd7238`** | achado | `76a7de: shr eax,3 / and eax,0xff / push [eax*4+0xcd7238] / push 0x19 (D3DRS_ALPHAFUNC) / call [ecx+0xe4]`; logo depois `shr 0xb / and 0xff / push 0x18` (ALPHAREF) = mesmo layout de flags do Steam (ref bits 11–18); conteúdo (1..8, permutação D3DCMP) confere; há uma 2ª tabela igual em `0xcebe30` (usada em `b58f47..` e `b59135..`, não é a do alpha test do sRender) |
| `0x433e08` / `0x433e10` | offsets em sRender: início e contagem da lista de pacotes (`+4*i`) | iguais | achado (sem mudança) | `767290: mov ecx,[esi+eax*4+0x433e08]`, `7672bb: mov eax,[esi+eax*4+0x433e10]` em `F_767260`, com `[esi+0x33df0]` (índice) e `cmp byte [esi+0x25],0` (inversão) — a mesma conta de `replay()` em `rn_draw.c:300` |
| `0x887608` | não é endereço: pedaço de `0x8876086A` (`D3DERR_NOTAVAILABLE`/`D3DERR_INVALIDCALL`, retorno de `N_s_check_format`) | — | não precisa remapear | `rn_sites.c:117,124,150` |
| `0x425632` | não é endereço: pedaço do FOURCC `0x42563252` ("R2VB", `CheckDeviceFormat`) | — | não precisa remapear | `rn_sites.c:117` |
| `F_891100` | laço de mensagens (`game.c`) | `F_85adc0` | achado | único `call [steam_api!SteamAPI_RunCallbacks]` do exe (`85ae31`) |
| `F_7bd640`, `F_7c17d0`, `F_9dfb50` | referências em comentários de `src/` | `F_766910`, `F_76b600`, `F_9c4780` | achado | ver `tabela-steam-gog.md` |

Offsets de struct conferidos no GOG: sRender `+0x98` (device), `+0x25`, `+0x33df0`, `+0x433e08/10`; pacote de shaders `this+0x8c` (pkg), `pkg+0x401c` com passo `0x24`.
**Não conferidos** (ficam para a etapa c, onde cada campo aparece no log): sRender `+0x31` (sRGB), objetos de estado/pacote lidos em `rn_draw.c`
(`pk+4..0x1c`, `M+8/+0xc`, `P+0x10..0x18`), e o contador de programas `this+0x72` (o laço de `F_b59af0` usa o cabeçalho local `[esp+0x2e]`;
a região `[this+0x68..0x88]` é zerada por 5 `movq`, mas nenhuma escrita direta em `+0x72` apareceu na função).

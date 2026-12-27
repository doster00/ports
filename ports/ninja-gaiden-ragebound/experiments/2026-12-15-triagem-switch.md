# 15/12/2026 — triagem da edição Switch

## Entrada
`<pasta-do-jogo>`
- `[0100781020710000][v0] (1.36 GB).nsz` — 630.119.036 B
- `[0100781020710800][v458752] (0.98 GB).nsz` — 439.677.138 B

## Passos (reproduzíveis)
1. `python tools/switch/nsz2nsp.py <nsz> gamedata/nsp/<nome>.nsp` (sem `-I`: precisa do `cryptography` do usuário).
   NCA de programa: base 1.464.549.376 B, update 1.057.702.400 B.
2. `hactool -k hk.keys -t pfs0 --outdir=gamedata/nca-{base,upd} <nsp>` (hk.keys = `scripts/keys-hactool.py` sobre o
   `prod.keys` do usuário; chaves ficam fora do projeto).
3. `python -I scripts/02-extract.py <hactool> <hk.keys> gamedata` → `romfs-base.img`, `exefs-base/`, `exefs/` (update).
4. `python -I scripts/03-romfs-merge.py <hactool> <hk.keys> gamedata <tmp>` → `romfs/` mesclado (1011 MB, 423 arquivos).
   Filtro do script corrigido nesta sessão para não ecoar valores de chave (`.before-keyfilter` no Graveyard Keeper).

## Resultado (ExeFS do update)
| Módulo | build-id | Imagem |
|---|---|---|
| main (`D:\Dotemu\Omusubi\project_n.git\...\GameAssembly.nss`) | 5cbaf9e303664284bdc3310889dde23e | 97,8 MiB (bss 3,36) |
| subsdk0 (multimedia) | 9c8b2c03854ffda4e33614d6f42d4a648aa53c8e | 6,5 MiB |
| sdk (nnSdk 19.3.15) | 0cc95d4d30133833d7df439a890414de87026609 | 12,4 MiB |
| rtld | 232335b2f5212e30d90415810cbdd276fade2fe1 | — |

- NPDM: 49 serviços, **lista idêntica à do Pipistrello**. `main` importa `nvnBootstrapLoader`; 3 imports sem dono.
- Unity **2022.3.62f3** (25 ocorrências no main). SDK `NintendoSDK_NVN-19_3_15`.
- Áudio: `romfs/Data/StreamingAssets/aa/Switch/wwisedata_switch_assets_all_*.bundle` (206 MB) + strings Wwise no main.
- RomFS: `sharedassets0.assets.resS` 398 MB, Addressables (`aa/catalog.json` 12 MB), `global-metadata.dat` 15,7 MB,
  bundle `shopitemsvideos` (vídeo → `subsdk0` multimedia).

## Comparação com Pipistrello (referência)
| | Pipistrello | Ninja Gaiden |
|---|---|---|
| Unity | 2022.3.44f1 | 2022.3.62f3 |
| NintendoSDK | 18.3.3 | **19.3.15** (layouts NVN/Window/TextureView podem mudar) |
| Imagem dos módulos | 77,4 MiB | 116,7 MiB |
| RomFS | 583 MB | 1011 MB |
| Áudio | audren do Unity | **Wwise** (sobre audren/audout; conferir) |

## Riscos
1. SDK 19: contrato gráfico manual (offsets de bootstrap e `nv::InitializeGraphics` no sdk) tem de ser achado de novo;
   estruturas SDK18 do `native-pipi` podem não bater.
2. Memória: o Pipistrello já chegava a ~1,65 GB de RSS com zram; aqui há +40 MiB de código e quase o dobro de dados.
3. Wwise e vídeo (multimedia) são caminhos que o Pipistrello não exercitou.

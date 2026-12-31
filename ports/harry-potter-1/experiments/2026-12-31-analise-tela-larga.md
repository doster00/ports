# Análise estática: tela larga e pulo de desenho (31/12/2026)

`default.xbe` SHA-1 `82ecf164…`. Só leitura do XBE e do código traduzido; nada compilado nem rodado.
"Certo" = lido no assembly; "Hipótese" = falta ver rodando.

## Resumo

- Hor+ se faz em **um ponto: `0x16A4F0`** (grava o campo de visão x/y na câmera). O descarte na CPU lê os mesmos campos.
- Todo 2D imediato passa por **`0x1655F0`** (desenho do lote); 2D de tela = modo >= 5.
- Não há 16:9 nativo: o jogo lê `XGetVideoFlags` e só testa 0x40 (PAL 60).
- `[0x36D95C]` não tem nenhum escritor: o host pode usá-la à vontade.
- O quadro já separa desenho (1 vez, com interpolação) de lógica em passo fixo de **25 Hz**.

## 1. Projeção (certo)

Campos da câmera: `+E0` flags (bit 0 = ortográfica), `+E4` escala x (cot fov/2), `+E8` escala y, `+EC` perto, `+F0` longe,
`+F4/+F8` alvo, `+108/+10C` deslocamento do centro. Câmera principal: ponteiro em `[0x356CEC]` (criada em `0x148D00`).

```
0016A4F0  mov eax,[esp+4] ; movss xmm0,[esp+8]  ; movss [eax+0xE4],xmm0
0016A502                    movss xmm0,[esp+0xC]; movss [eax+0xE8],xmm0 ; ret      ; cdecl (cam, x, y)
```

Onde entra a proporção (sempre y = x * 4/3):

| Origem | Valores |
|---|---|
| `0x11DA0` / `0x4CD40` | `[0x210FE4]`=87.0 (graus); `[0x31FA3C]` = 1/tan(87/2) = 1,054; `[0x31FA98]` = isso * `[0x1FAB48]` (1,3333) |
| `0xD86C0` (D8829) | `[0x31F5F8]`=`[0x1FAC80]`=2,4; `[0x31F604]`=`[0x1FACF8]`=3,2 (FOV estreito, provavelmente o da partida) |
| `0x184C0` (187F3) | zoom animado * 2,4 / * 3,2 |
| `0x12110` (chamado pelo quadro se `[0x3566E0]`==2) | `16A4F0(cam, [31F600]*[31F5F8], [31F608]*[31F604])` |
| `0x180F60`, `0x181660` (câmeras animadas) | `16A4F0(cam, v, v*[0x1FAB48])` |
| telas 37C70, 380A0, 39AD0, 3A630, 3AE30, 3B1A0, 3D1A0, EFAA0, F0460 | `16A4F0(cam, 2.4, 3.2)` |

`0x1FAB48` tem só 5 leitores (11E18, 4CD8A, 124094, 1810B9, 18168A): trocar a constante NÃO basta (2,4/3,2 são literais).

**Cópias** (não escalar de novo): `0xEFEB0` e `0xF08A0` leem a câmera principal com `0x16A4D0` e gravam em outra
(chamadas F0052 e F0A6A, retornos `0xF0057` e `0xF0A6F`).

Matriz final: `0x15A2A0(esq, dir, baixo, cima)` (cdecl, floats em NDC; sub-retângulo, usada também para recortes parciais) monta
m00 = `cam[E4]` * largura/largura do recorte, m11 = `cam[E8]` * …, e faz `SetTransform(1, m)`:

```
0015A8F1  push 1 ; call 0x191EF0          ; D3DTS_PROJECTION
0015A8FD  push 0x35A450 ; call 0x12800    ; cópia global da projeção
```

`0x165700` repõe view=`0x35A630`, world=`0x35A960`, proj=`0x35A450` depois de um lote imediato. `0x15A210` = view, `0x15A260` = world.
`0x161300` é um PerspectiveFovLH (tan em `0x159790`), usado só por `0x17A910` (9AF): parece luz/sombra, não mexer.
`0x16A410` (cria câmera) já dá um padrão y = x*largura/altura (`[36EA4C]`/`[36EA50]`); todos os usos principais sobrescrevem com `16A4F0`.

## 2. Descarte por campo de visão (certo que usa os mesmos campos)

`0x178440(cam)` (desenho do mundo) monta os vetores do volume de visão a partir de `cam[E4]`/`cam[E8]`:
```
00178469  movaps xmm0,[-1.0] ; divss xmm0,[esi+0xE4]     ; -1/e4
00178478  divss xmm0,[esi+0xE8]                          ; -1/e8  (e +1/e4, +1/e8)
001784EE  call 0x15F750                                  ; normaliza os planos
```
Mudando os campos em `16A4F0`, o descarte acompanha. Hipótese: não há outro descarte com ângulo fixo (`[0x210FE4]` só é lido por 11DA0/4CD40).

### Gancho proposto
```cpp
extern "C" void __imp__sub_0016A4F0(X86Context& __restrict, uint8_t*);
X86_FUNC(sub_0016A4F0) {                       // cdecl (cam, x, y)
    uint32_t ret = R32(ctx.esp);
    if (ret != 0xF0057 && ret != 0xF0A6F) {    // cópias da câmera principal
        float a = g_aspect;                    // largura/altura da saída
        if (a > 4.f/3)      G<float>(ctx.esp + 8)  *= (4.f/3) / a;   // Hor+: x menor
        else if (a < 4.f/3) G<float>(ctx.esp + 12) *= a / (4.f/3);   // 1:1: Ver+
    }
    __imp__sub_0016A4F0(ctx, base);
}
```
Os argumentos são cópias na pilha; os globais do jogo ficam intactos. 640x480 e 1024x768: identidade. 1280x720: k=0,75. 720x720: y*0,75.

## 3. 2D (certo)

`0x1654E0(modo, …)` começa um lote imediato; `0x165750` avança um vértice (o chamador escreve em `[0x35CDF0]`: xyz +0, cor +0xC,
uv +0x10; 32 bytes); `0x165700` termina; **`0x1655F0` desenha** (também no estouro do buffer, de dentro de 165750).

Modo → primitiva pela tabela `0x20F454` = {1,2,4,5,6, 1,2,4,5,6}: 0–4 em 3D, **5–9 as mesmas em tela**:
```
00165507  cmp eax,5 ; mov [0x35CE0C],eax ; jl 0x1655D6     ; 3D: não troca matriz
          ortho: [0]=2/640 ([0x20F480]), [5]=-2/480 ([0x20F47C]), [12]=-1, [13]=1 ; world = view = identidade
```
98 chamadas de `1654E0`; os 2D usam modo 8 (CC610, E8A90, EDC00, F1890, 13E120, 13FD50, 153080, 15A080, 15B310, 169707, 169859, 169FC0).

Fora desse caminho: `0x193D50` (DrawVerticesUP) em `0xE84D0` (quadro de filme XMV, FVF 0x104 = já transformado; 0x1925E0 etc.) e em
`0x139280` (13A06E, FVF 0x204, passe de efeito de tela). Não passam pela ortho.

### Gancho proposto (um só, nos vértices; não muda a matriz)
```cpp
X86_FUNC(sub_001655F0) {
    uint32_t first = R32(0x35CE00), end = R32(0x35CE10), n = end - first;
    if (g_wide43_delta && n && R32(0x35CE0C) >= 5 && !g_frame43) {
        uint32_t v0 = R32(0x35CDF0) - (n - 1) * 32;          // [35CDF0] = último vértice do lote (conferir no 1º teste)
        // caixa x0..x1; se cobre a tela (x0<=1 && x1>=639): deixa (fade, faixa, fundo)
        // senão: x = 320 + (x-320)*k        (tela larga, k=(4/3)/a)
        //        y = 240 + (y-240)*a/(4/3)  (a < 4/3)
    }
    __imp__sub_001655F0(ctx, base);
}
```
No estouro do buffer, o `165750` copia os vértices a repetir ANTES de chamar `1655F0`, então não há escala dupla.
Atenção: `[35CE10]-[35CE00]` e o ponteiro foram deduzidos de `165390`/`165750`; conferir com um log (first, end, v0, x de cada vértice).

Apresentação: o quadro lógico continua 640x480 e o host o estica para a janela (anamórfico). Para filme (marcar no gancho de
`0xE84D0`) e telas de carga/menus 4:3, apresentar com faixas e não tocar no 2D.

Hipóteses a ver rodando: fundos de menu em tiras (não passam no teste "cobre a tela"); quais retornos de `1654E0` são HUD que deve
ir para as laterais; marcadores que projetam 3D→2D lendo a câmera (ficariam espremidos duas vezes); câmeras 3D de menu dentro de telas 4:3.

## 4. XGetVideoFlags (certo)

`0x18DD0B` = XGetVideoFlags (ExQueryNonVolatileSetting índice 8). Único chamador: `0x159C40` (159C60), que faz só
`cmp eax,3 ; test bl,0x40` (região PAL + PAL60 → força 640x480 a 60 Hz). Bit 0x1 (WIDESCREEN) nunca testado, `Flags` do
CreateDevice sem 0x10, nenhum texto "widescreen"/"16:9" no XBE. Sem suporte nativo.

## 5. `0x16FB00` e `[0x36D95C]`

```
0016FB0C  mov al,[0x36D95C] ; test al,al ; jne 0x16FFF0     ; epílogo; args cdecl (malha, matriz, flag)
```
- É o **único acesso** à chave no XBE; nenhum ponteiro/base o alcança (conferidos os `rep stosd`/índices vizinhos). Valor inicial 0. Flag de depuração morta.
- É método de classe (registrado em `0x170250`, ao lado de `0x16F790` e `0x170020`); o host já o engancha.
- Chave != 0 pula tudo: nenhum desenho da malha, nem o skinning `0x18FAA0` (só 2 chamadas, ambas aqui dentro). Retorna al = valor da chave.

O que o caminho normal grava e quem depende:

| Escrita | Leitores | Veredito |
|---|---|---|
| refcount `+0x2A` (via `0x1686B0` com arg 0: não carrega nada) | equilibrado na mesma chamada | certo: sem efeito |
| `[0x36EACC]`++ | só incrementado/zerado (16A38B, 16FB58, 177D5A) | certo: contador morto |
| `malha+0xFE`/`+0xFC` (lista de luzes, `0x17CAA0`) | `16FB00`, `16F8D0` | certo (acessos diretos) |
| `[0x374BF4]`/`[0x374E60]` (cache de efeito, `0x18F9E0`) | só `18F9E0` | certo |
| `[0x36D948]`, `[0x374680]` | temporários do desenho | `374680`: hipótese |
| fila adiada `0x177E10` (`[0x36EB10]`) | `0x177C60` consome e zera no mesmo quadro | certo |
| callbacks de efeito `0x17C110` (tabela `0x370EF4`) | despacho indireto | **hipótese** de serem só visuais |
| animação de textura/UV | usa tempo `[0x36EABC]`, não conta quadros | certo |

Colisão usa outros métodos (`0x170020`, `0x170140`), não pulados. Há um segundo desenhista (`0x16A270`) que não olha a chave.

### Gancho proposto
```cpp
X86_FUNC(sub_00141770) { G<uint8_t>(0x36D95C) = gpu::g_skip ? 1 : 0; __imp__sub_00141770(ctx, base); }
```
(remover o retorno antecipado de `HP_NOMESH` ou fazê-lo escrever a chave).

## 6. Quadro `0x141770`

Ordem (estado `[0x3566E0]`):
1. `141825–141ABE` **desenho**: `12110` (FOV), `16AF30`/`16F820`, `177D00` (→`159DC0`, clear/viewport), `EFEB0`, `F08A0`, `DEBE0`, `DF5A0`,
   `145380`, **`178440(cam)`** (mundo), `1456D0`, `29A00`, `177C60` (fila adiada), `1A2D0`, `11420`, `52400`, `1401E0`, `145890`,
   `151D50`, `11A00`, `1A630`, `14FB70`, `153080`, `2A610`, por estado `30F10`/`45A20`+`509E0`/`28E10`/`2FC60`/`47D90`,
   `15E2F0`, `13FD50`, `177D20` (→`15A0D0` → `Swap` 0x19E3B0, ou só restaura se o alvo for textura).
2. `141AD2–141EAB` **lógica em passo fixo**: relógio `162BE0` a 250 unidades/s (`[0x21BB88]`), 25 passos/s (`[0x21B7D8]`),
   laço enquanto `250*passo <= 25*tempo` (no máximo 10 de atraso); cada passo: entrada `148CA0`, `D9420`, `151CB0`, estado, `DC460`, …
3. `141EBD–141F06`: `14BB70` e `177650(fração)` = interpolação para o próximo desenho (`[0x36EABC]`).

Consequência: o jogo já tolera desenho mais lento que a lógica. Os "60 passos/s" do STATUS devem ser voltas/apresentações
(`g_paces`), não passos de lógica (25 Hz) — **conferir** contando entradas em `141B50`.
Não há uma função única "só desenho" além de `178440` (mundo) e do par `177D00`…`177D20`; as demais da lista não foram
auditadas quanto a efeitos de lógica, então pular só pela chave.

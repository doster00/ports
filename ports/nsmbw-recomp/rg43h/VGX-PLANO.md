# NSMBW: troca do Dawn/aurora pelo vgx (plano, 27/11/2026)

> Estado atual, o que foi feito e o que falta: **`ESTADO-VGX.md`** (este arquivo é só o plano inicial).

## Etapa 1 (feita)

vgx (galaxy-vita `platform/vgx`, Unlicense) compila sozinho para aarch64 com o clang do sysroot trixie:
`~/nsmbw/vgx-a64/libvgx.a` (13 fontes de `vgx/src` sem `vgx_backend_null.cpp` + `vgx/host/vgx_host_egl.cpp`,
`-std=c++20 -O2 -fno-exceptions -fno-rtti -fPIC`). Só avisos.

## O que se descobriu

- O vgx é um "GPU do Wii": consome o fluxo de comandos do FIFO (`vgx::ProcessStream` em `vgx_state.h`: BP/XF/CP,
  primitivas). O Super Mario Galaxy roda o código GX do SDK (decomp) escrevendo no FIFO e o vgx consome.
- O runtime do NSMBW já leva toda escrita no gather pipe para `GX_HLE_FIFO_Write*`
  (`runtime/src/hle/gx/gx_fifo.cpp`), que hoje decodifica e chama o aurora.
- O runtime substitui 142 funções GX (mais 3 do EGG: `AsyncDisplay::endRender`, `DrawGX::SetVtxState`,
  `LightTexture::SetupTevFinish`) com `PPC_NATIVE_OVERRIDE*` em `runtime/src/hle/gx/*.cpp`.
- VI fica em `runtime/src/hle/vi.cpp` (VIFlush, VISetNextFrameBuffer, VIWaitForRetrace substituídos);
  interrupções em `runtime/src/hle/os/os_interrupt.cpp`.

## Caminho escolhido (etapa 2)

Em vez de reescrever as 142 funções sobre o vgx:

1. Build separado (`-DNSMBW_VGX=ON`, diretório `build-a64-vgx`; o build Dawn fica intacto):
   - sem as substituições GX/EGG de `hle/gx` (roda o GX original traduzido), exceto as de FIFO
     (`GXInitFifoBase`, `GXSetCPUFifo`, `GXSetGPFifo`, `GXGetCPUFifo`...), que viram as do Galaxy
     (`platform/src/gx/gx_fifo.cpp`);
   - `emit-build-shards` rerodado para esse conjunto de fontes.
2. Cola própria `runtime/src/hle/gx_vgx/` inspirada em `platform/src/gx/vgx_galaxy.cpp` (Unlicense):
   - bytes do gather pipe → segmento → thread "player" (`ProcessStream`) → thread de render (`backend::Execute`);
   - `RegisterGuestRam` (MEM1/MEM2) e `NotifyGuestWrite` a partir de `os_cache.cpp` (DCFlush/DCStore) e leituras de disco;
   - PE finish/token → interrupções do runtime (`GXDrawDone`, `GXSetDrawSync`);
   - cópia para a tela (CopyDisp) → `SetPresentHook` → blit para a janela do SDL3 (GLES, KMSDRM) no VI.
3. aurora fica só para janela/áudio/controle (`AURORA_ENABLE_GX=OFF`); ImGui (menu Settings) a resolver.

Depois: 1ª imagem no RG43H, fases e efeitos, desempenho (`vgx::hle` fast paths, GXV_PACE), R36S.

Não copiar nada de CBOC-Vita-Lab/strikers-charged-vita (sem licença): só leitura.

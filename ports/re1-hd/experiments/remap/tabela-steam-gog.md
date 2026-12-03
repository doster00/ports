| Steam | GOG | nativa | achado | bytes GOG | evidência |
|---|---|---|---|---|---|
| 7b9654 | 76276c | N_s_set_depth_ignored | achado | `ff 91 9c 00 00 00` | call [reg+0x9c] SetDepthStencilSurface em F_762650 (função de desligamento: depois vêm 2 Release a +0x1a, como no Steam) |
| 7b972c | 762815 | N_s_release | achado | `ff 50 08` | call [reg+8] Release; par 762815/76282f separado por 0x1a = 7b972c/7b9746 |
| 7b9746 | 76282f | N_s_release | achado | `ff 50 08` | call [reg+8] Release; par separado por 0x1a como no Steam |
| 7b9c0d | 762d50 | N_s_gamma | achado | `ff 50 54` | vt+0x54 device::SetGammaRamp; F_7b9b80 -> F_762ca0; rel Steam +0x8d / GOG +0xb0 (+35) |
| 7ba41e | 76358f | N_s_adapter_identifier | achado | `ff 50 14` | vt+0x14 d3d9::GetAdapterIdentifier; F_7ba3b0 -> F_763520; rel Steam +0x6e / GOG +0x6f (+1) |
| 7ba462 | 7635d7 | N_s_device_caps | achado | `ff 50 38` | vt+0x38 d3d9::GetDeviceCaps; F_7ba3b0 -> F_763520; rel Steam +0xb2 / GOG +0xb7 (+5) |
| 7ba4d4 | 76364d | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x124 / GOG +0x12d (+9) |
| 7ba4f8 | 763671 | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x148 / GOG +0x151 (+9) |
| 7ba577 | 763717 | N_s_check_msaa | achado | `ff 50 2c` | vt+0x2c d3d9::CheckDeviceMultiSampleType; F_7ba3b0 -> F_763520; rel Steam +0x1c7 / GOG +0x1f7 (+48) |
| 7ba59c | 76373c | N_s_check_msaa | achado | `ff 51 2c` | vt+0x2c d3d9::CheckDeviceMultiSampleType; F_7ba3b0 -> F_763520; rel Steam +0x1ec / GOG +0x21c (+48) |
| 7ba5ce | 763764 | N_s_check_msaa | achado | `ff 51 2c` | vt+0x2c d3d9::CheckDeviceMultiSampleType; F_7ba3b0 -> F_763520; rel Steam +0x21e / GOG +0x244 (+38) |
| 7ba600 | 76378b | N_s_check_msaa | achado | `ff 51 2c` | vt+0x2c d3d9::CheckDeviceMultiSampleType; F_7ba3b0 -> F_763520; rel Steam +0x250 / GOG +0x26b (+27) |
| 7ba81e | 7639a9 | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x46e / GOG +0x489 (+27) |
| 7ba842 | 7639cd | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x492 / GOG +0x4ad (+27) |
| 7ba866 | 7639f1 | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x4b6 / GOG +0x4d1 (+27) |
| 7ba88a | 763a15 | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x4da / GOG +0x4f5 (+27) |
| 7ba8ab | 763a36 | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x4fb / GOG +0x516 (+27) |
| 7ba8c8 | 763a53 | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x518 / GOG +0x533 (+27) |
| 7ba8e9 | 763a74 | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x539 / GOG +0x554 (+27) |
| 7ba906 | 763a91 | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x556 / GOG +0x571 (+27) |
| 7ba927 | 763ab2 | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x577 / GOG +0x592 (+27) |
| 7ba944 | 763acf | N_s_check_format | achado | `ff 51 28` | vt+0x28 d3d9::CheckDeviceFormat; F_7ba3b0 -> F_763520; rel Steam +0x594 / GOG +0x5af (+27) |
| 7ba98f | 763b1f | N_s_mode_count | achado | `ff 52 18` | vt+0x18 d3d9::GetAdapterModeCount; F_7ba960 -> F_763af0; rel Steam +0x2f / GOG +0x2f (+0) |
| 7ba9e1 | 763b51 | N_s_enum_mode | achado | `ff 50 1c` | vt+0x1c d3d9::EnumAdapterModes; F_7ba960 -> F_763af0; rel Steam +0x81 / GOG +0x61 (-32) |
| 7baa0f | 763b7f | ; | achado | `75 72 81 fa 80 02` | jne rel8 (75 72) depois de `test dl,7` (largura multipla de 8) em F_763af0; 7baa0f-7ba9e1 = 0x2e = 763b7f-763b51 (EnumAdapterModes) |
| 7bc5a9 | 765848 | N_s_present | achado | `ff 51 44` | vt+0x44 device::Present; F_7bc4b0 -> F_765750; rel Steam +0xf9 / GOG +0xf8 (-1) |
| 7bd664 | 766935 | N_s_create_query | achado | `ff 90 d8 01 00 00` | vt+0x1d8 device::CreateQuery; F_7bd640 -> F_766910; rel Steam +0x24 / GOG +0x25 (+1) |
| 7bd67f | 766950 | N_s_query_issue | achado | `ff 50 18` | vt+0x18 query::Issue; F_7bd640 -> F_766910; rel Steam +0x3f / GOG +0x40 (+1) |
| 7bd68f | 766960 | N_s_query_data | achado | `ff 51 1c` | vt+0x1c query::GetData; F_7bd640 -> F_766910; rel Steam +0x4f / GOG +0x50 (+1) |
| 7bd6b1 | 766981 | N_s_query_data | achado | `ff 51 1c` | vt+0x1c query::GetData; F_7bd640 -> F_766910; rel Steam +0x71 / GOG +0x71 (+0) |
| 7bd6c0 | 766990 | N_s_release | achado | `ff 51 08` | vt+0x8 query::Release; F_7bd640 -> F_766910; rel Steam +0x80 / GOG +0x80 (+0) |
| 7bdb5b | 766d8b | N_s_perf_set_options | achado | `e8 b6 56 47 00` | call thunk 0xbdc446 = jmp [d3d9!D3DPERF_SetOptions]; offset relativo +0xb igual ao do Steam (F_7bdb50 -> F_766d80) |
| 7bdb60 | 766d90 | N_s_perf_zero | achado | `e8 b7 56 47 00` | call thunk 0xbdc44c = jmp [d3d9!D3DPERF_GetStatus]; +5 do anterior, igual ao Steam |
| 7bdce8 | 766f2c | N_s_create_d3d | achado | `e8 0f 55 47 00` | único call ao thunk 0xbdc440 = jmp [d3d9!Direct3DCreate9] em todo o exe, dentro de F_766d80 |
| 7bdd40 | 766f8b | N_s_display_mode | achado | `ff 50 20` | vt+0x20 d3d9::GetAdapterDisplayMode; F_7bdb50 -> F_766d80; rel Steam +0x1f0 / GOG +0x20b (+27) |
| 7bdf5d | 7671b7 | N_s_texture_mem | achado | `ff 51 10` | vt+0x10 device::GetAvailableTextureMem; F_7bdb50 -> F_766d80; rel Steam +0x40d / GOG +0x437 (+42) |
| 7bf438 | 768a0f | N_s_back_buffer | achado | `ff 50 48` | vt+0x48 device::GetBackBuffer; F_7bf2f0 -> F_7688e0; rel Steam +0x148 / GOG +0x12f (-25) |
| 7bf48c | 768a63 | N_s_release | achado | `ff 50 08` | vt+0x8 surface::Release; F_7bf2f0 -> F_7688e0; rel Steam +0x19c / GOG +0x183 (-25) |
| 7c1824 | 76b644 | N_s_set_rt | achado | `ff 91 94 00 00 00` | vt+0x94 device::SetRenderTarget; F_7c17d0 -> F_76b600; rel Steam +0x54 / GOG +0x44 (-16) |
| 7c1845 | 76b665 | N_s_clear | achado | `ff 91 ac 00 00 00` | vt+0xac device::Clear; F_7c17d0 -> F_76b600; rel Steam +0x75 / GOG +0x65 (-16) |
| 7c185c | 76b67c | N_s_present | achado | `ff 51 44` | vt+0x44 device::Present; F_7c17d0 -> F_76b600; rel Steam +0x8c / GOG +0x7c (-16) |
| 7c18f9 | 76b6fc | N_s_release | achado | `ff 50 08` | vt+0x8 surface::Release; F_7c17d0 -> F_76b600; rel Steam +0x129 / GOG +0xfc (-45) |
| 7c19f1 | 76b7e1 | N_s_present | achado | `ff 51 44` | vt+0x44 device::Present; F_7c17d0 -> F_76b600; rel Steam +0x221 / GOG +0x1e1 (-64) |
| 891164 | 85ae31 | N_msgloop_idle | achado | `ff 15` | único `call [steam_api!SteamAPI_RunCallbacks]` do laço de mensagens F_85adc0, seguido de call F_85c4c0 (o CreateDevice/Reset mapeado) |
| 892949 | 85c530 | N_s_create_device | achado | `ff 52 40` | vt+0x40 d3d9::CreateDevice; F_8927b0 -> F_85c4c0; rel Steam +0x199 / GOG +0x70 (-297) |
| 892971 | 85c558 | N_s_reset | achado | `ff 50 40` | vt+0x40 device::Reset; F_8927b0 -> F_85c4c0; rel Steam +0x1c1 / GOG +0x98 (-297) |
| 892987 | 85c56e | N_s_test_coop | achado | `ff 51 0c` | vt+0xc device::TestCooperativeLevel; F_8927b0 -> F_85c4c0; rel Steam +0x1d7 / GOG +0xae (-297) |
| 8a61bf | 87058d | N_s_create_decl | achado | `ff 90 58 01 00 00` | vt+0x158 device::CreateVertexDeclaration; F_8a60e0 -> F_8704b0; rel Steam +0xdf / GOG +0xdd (-2) |
| 8a6bfc | 870f5c | N_s_create_ps | achado | `ff 91 a8 01 00 00` | vt+0x1a8 device::CreatePixelShader; F_8a6bd0 -> F_870f30; rel Steam +0x2c / GOG +0x2c (+0) |
| 8a792c | 871acc | N_s_create_vs | achado | `ff 91 6c 01 00 00` | vt+0x16c device::CreateVertexShader; F_8a7900 -> F_871aa0; rel Steam +0x2c / GOG +0x2c (+0) |
| 9de07c | 9c2e8b | N_s_create_depth | achado | `ff 52 74` | vt+0x74 device::CreateDepthStencilSurface; F_9ddf90 -> F_9c2d80; rel Steam +0xec / GOG +0x10b (+31) |
| 9de0b8 | 9c2ec8 | N_s_addref | achado | `ff 50 04` | vt+0x4 surface::AddRef; F_9de0a0 -> F_9c2eb0; rel Steam +0x18 / GOG +0x18 (+0) |
| 9de20b | 9c3031 | N_s_cube_surface | achado | `ff 50 48` | vt+0x48 cube::GetCubeMapSurface; F_9de120 -> F_9c2f30; rel Steam +0xeb / GOG +0x101 (+22) |
| 9de21f | 9c3045 | N_s_surface_level | achado | `ff 50 48` | vt+0x48 texture::GetSurfaceLevel; F_9de120 -> F_9c2f30; rel Steam +0xff / GOG +0x115 (+22) |
| 9de2aa | 9c30d5 | N_s_create_rt | achado | `ff 56 70` | vt+0x70 device::CreateRenderTarget; F_9de120 -> F_9c2f30; rel Steam +0x18a / GOG +0x1a5 (+27) |
| 9de5d3 | 9c34d3 | N_s_release | ambíguo | `ff 50 08` | destrutor de wrapper (Release de [this+0x14], +0x13 da função); F_9c34c0 e F_9c3510 são gêmeos: a ordem entre os dois é só inferida (a mesma nativa N_s_release vale para ambos) |
| 9de633 | 9c3523 | N_s_release | ambíguo | `ff 50 08` | idem: gêmeo F_9c3510 (+0x13); troca de ordem com 9de5d3 não muda o efeito |
| 9de745 | 9c344b | N_s_release | achado | `ff 50 08` | Release de [this+0x34] no fim do destrutor grande de textura F_9c3380 (+0xcb; Steam +0xc5), único com esse tamanho |
| 9ded82 | 9c3a3f | N_s_create_texture | achado | `ff 56 5c` | vt+0x5c device::CreateTexture; F_9dea80 -> F_9c3850; rel Steam +0x302 / GOG +0x1ef (-275) |
| 9dedde | 9c3aaf | N_s_create_texture | achado | `ff 56 5c` | vt+0x5c device::CreateTexture; F_9dea80 -> F_9c3850; rel Steam +0x35e / GOG +0x25f (-255) |
| 9dee3b | 9c3b0b | N_s_lock | achado | `ff 51 4c` | vt+0x4c texture::LockRect; F_9dea80 -> F_9c3850; rel Steam +0x3bb / GOG +0x2bb (-256) |
| 9dee78 | 9c3b44 | N_s_unlock | achado | `ff 51 50` | vt+0x50 texture::UnlockRect; F_9dea80 -> F_9c3850; rel Steam +0x3f8 / GOG +0x2f4 (-260) |
| 9deed5 | 9c3b97 | N_s_create_cube | achado | `ff 52 64` | vt+0x64 device::CreateCubeTexture; F_9dea80 -> F_9c3850; rel Steam +0x455 / GOG +0x347 (-270) |
| 9def47 | 9c3c07 | N_s_lock_cube | achado | `ff 51 4c` | vt+0x4c cube::LockRect; F_9dea80 -> F_9c3850; rel Steam +0x4c7 / GOG +0x3b7 (-272) |
| 9def8d | 9c3c49 | N_s_unlock_cube | achado | `ff 51 50` | vt+0x50 cube::UnlockRect; F_9dea80 -> F_9c3850; rel Steam +0x50d / GOG +0x3f9 (-276) |
| 9df012 | 9c3cc5 | N_s_create_volume | achado | `ff 56 60` | vt+0x60 device::CreateVolumeTexture; F_9dea80 -> F_9c3850; rel Steam +0x592 / GOG +0x475 (-285) |
| 9df079 | 9c3d29 | N_s_lock_box | achado | `ff 51 4c` | vt+0x4c volume_tex::LockBox; F_9dea80 -> F_9c3850; rel Steam +0x5f9 / GOG +0x4d9 (-288) |
| 9df100 | 9c3dba | N_s_unlock | achado | `ff 51 50` | vt+0x50 volume_tex::UnlockBox; F_9dea80 -> F_9c3850; rel Steam +0x680 / GOG +0x56a (-278) |
| 9dfbdd | 9c47ff | N_s_surface_desc | achado | `ff 50 30` | vt+0x30 surface::GetDesc; F_9dfb50 -> F_9c4780; rel Steam +0x8d / GOG +0x7f (-14) |
| 9dfc0f | 9c4831 | N_s_create_texture | achado | `ff 51 5c` | vt+0x5c device::CreateTexture; F_9dfb50 -> F_9c4780; rel Steam +0xbf / GOG +0xb1 (-14) |
| 9dfc28 | 9c484a | N_s_surface_level | achado | `ff 51 48` | vt+0x48 texture::GetSurfaceLevel; F_9dfb50 -> F_9c4780; rel Steam +0xd8 / GOG +0xca (-14) |
| 9dfc3e | 9c4860 | N_s_rt_data | achado | `ff 91 80 00 00 00` | vt+0x80 device::GetRenderTargetData; F_9dfb50 -> F_9c4780; rel Steam +0xee / GOG +0xe0 (-14) |
| 9dfc6c | 9c488e | N_s_lock | achado | `ff 51 4c` | vt+0x4c texture::LockRect; F_9dfb50 -> F_9c4780; rel Steam +0x11c / GOG +0x10e (-14) |
| 9dfcab | 9c48cd | N_s_unlock | achado | `ff 51 50` | vt+0x50 texture::UnlockRect; F_9dfb50 -> F_9c4780; rel Steam +0x15b / GOG +0x14d (-14) |
| 9dfcf0 | 9c4930 | N_s_lock | achado | `ff 51 4c` | vt+0x4c texture::LockRect; F_9dfb50 -> F_9c4780; rel Steam +0x1a0 / GOG +0x1b0 (+16) |
| 9dfd3a | 9c497d | N_s_lock_cube | achado | `ff 56 4c` | vt+0x4c cube::LockRect; F_9dfb50 -> F_9c4780; rel Steam +0x1ea / GOG +0x1fd (+19) |
| 9dfd4b | 9c49ab | N_s_lock_cube | achado | `ff 51 4c` | vt+0x4c cube::LockRect; F_9dfb50 -> F_9c4780; rel Steam +0x1fb / GOG +0x22b (+48) |
| 9dfd79 | 9c49dc | N_s_lock_box | achado | `ff 51 4c` | vt+0x4c volume_tex::LockBox; F_9dfb50 -> F_9c4780; rel Steam +0x229 / GOG +0x25c (+51) |
| 9e0104 | 9c4e84 | N_s_release | achado | `ff 50 08` | Release (call [reg+8]) em F_9c4dd0 a 0x1c do início de F_9c4ea0, igual a 9e0104 -> 9e0120 |
| 9e0172 | 9c4eec | N_s_unlock_cube | achado | `ff 51 50` | vt+0x50 cube::UnlockRect; F_9e0120 -> F_9c4ea0; rel Steam +0x52 / GOG +0x4c (-6) |
| 9e0180 | 9c4efe | N_s_unlock | achado | `ff 51 50` | vt+0x50 texture::UnlockRect; F_9e0120 -> F_9c4ea0; rel Steam +0x60 / GOG +0x5e (-2) |
| a057c3 | 9eb733 | N_s_release | achado | `ff 50 08` | Release +0x13 do destrutor F_9eb720, 0x50 antes de F_9eb770 (Steam 0x60: padding) |
| a0586b | 9eb7c9 | N_s_create_vb | achado | `ff 50 68` | vt+0x68 device::CreateVertexBuffer; F_a05810 -> F_9eb770; rel Steam +0x5b / GOG +0x59 (-2) |
| a058b0 | 9eb80e | N_s_buf_lock | achado | `ff 52 2c` | vt+0x2c vbuffer::Lock; F_a05810 -> F_9eb770; rel Steam +0xa0 / GOG +0x9e (-2) |
| a058e0 | 9eb83e | N_s_buf_unlock | achado | `ff 50 30` | vt+0x30 vbuffer::Unlock; F_a05810 -> F_9eb770; rel Steam +0xd0 / GOG +0xce (-2) |
| a05960 | 9eb8bc | N_s_buf_lock | achado | `ff 50 2c` | vt+0x2c vbuffer::Lock; F_a05910 -> F_9eb870; rel Steam +0x50 / GOG +0x4c (-4) |
| a059d4 | 9eb9d2 | N_s_create_vb | achado | `ff 50 68` | vt+0x68 device::CreateVertexBuffer; F_a05980 -> F_9eb980; rel Steam +0x54 / GOG +0x52 (-2) |
| a059fd | 9ebd4d | N_s_release | ambíguo | `ff 50 08` | Release +0xd de F_9ebd40 (função de 0x20 B, mesmo corpo/offset do Steam F_a059f0); o Steam a coloca entre CreateVB e Unlock, a GOG entre CreateIB e Unlock (provável ICF do linker) |
| a05a22 | 9eba02 | N_s_buf_unlock | achado | `ff 50 30` | vt+0x30 vbuffer::Unlock; F_a05a10 -> F_9eb9f0; rel Steam +0x12 / GOG +0x12 (+0) |
| a05b53 | 9eba83 | N_s_release | achado | `ff 50 08` | Release +0x13 do destrutor F_9eba70, 0x50 antes de F_9ebac0 (CreateIB+Lock+Unlock) |
| a05bfd | 9ebb1b | N_s_create_ib | achado | `ff 50 6c` | vt+0x6c device::CreateIndexBuffer; F_a05ba0 -> F_9ebac0; rel Steam +0x5d / GOG +0x5b (-2) |
| a05c45 | 9ebb63 | N_s_buf_lock | achado | `ff 52 2c` | vt+0x2c ibuffer::Lock; F_a05ba0 -> F_9ebac0; rel Steam +0xa5 / GOG +0xa3 (-2) |
| a05c75 | 9ebb93 | N_s_buf_unlock | achado | `ff 50 30` | vt+0x30 ibuffer::Unlock; F_a05ba0 -> F_9ebac0; rel Steam +0xd5 / GOG +0xd3 (-2) |
| a05cf0 | 9ebc0c | N_s_buf_lock | achado | `ff 50 2c` | vt+0x2c ibuffer::Lock; F_a05ca0 -> F_9ebbe6; rel Steam +0x50 / GOG +0x26 (-42) |
| a05d6a | 9ebd28 | N_s_create_ib | achado | `ff 50 6c` | vt+0x6c device::CreateIndexBuffer; F_a05d10 -> F_9ebcd0; rel Steam +0x5a / GOG +0x58 (-2) |
| a05d92 | 9ebd72 | N_s_buf_unlock | achado | `ff 50 30` | vt+0x30 ibuffer::Unlock; F_a05d80 -> F_9ebd60; rel Steam +0x12 / GOG +0x12 (+0) |
| b778e8 | b596c4 | N_s_release | achado | `ff 50 08` | Release (call [reg+8]) 1/3 em F_b59680, a 0x3cc antes de F_b59af0 (carga do pacote); 3 Release espaçados 0x30/0x30 (Steam 0x2f/0x30) |
| b77917 | b596f4 | N_s_release | achado | `ff 50 08` | Release 2/3 de F_b59680 |
| b77947 | b59724 | N_s_release | achado | `ff 50 08` | Release 3/3 de F_b59680 (PixelShader9::Release no Steam) |
| — | 9eb963 | N_s_create_vb | extra | `ff 52 68` | CreateVertexBuffer na função 'construtor' F_9eb8e0 (sem par patchado no Steam); mesma assinatura, patch preventivo |
| — | 9ebcba | N_s_create_ib | extra | `ff 52 6c` | CreateIndexBuffer na função 'construtor' F_9ebc30 (sem par patchado no Steam); patch preventivo |

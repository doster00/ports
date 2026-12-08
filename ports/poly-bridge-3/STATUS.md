# Poly Bridge 3 — RG43H

## 03/12/2026

- Origem: `Downloads/Poly-Bridge-3-v1.1.8-full-apkvision.apk`. SHA-256 `96a21a0fc723e10295e288d1a520ac3aedff5ac62b879b534768237e51d2f16c`.
- Pacote `com.drycactus.polybridge3`, versão 1.1.8 (135), Unity 2022.3.62f2 IL2CPP (metadata 31), arm64-v8a e armeabi-v7a.
- `apkport analyze` e `plan --device rk3562`: rota Unity marcada `ready` pelo planejador. A análise detectou `libpairipcore.so`, `CHECK_LICENSE`, `libstub.so` (indício de repack) e uso de Play Asset Delivery. Relatórios em `experiments/`.
- Rota com este APK encerrada pela regra de proteção do hub. Somente análise local. Sem build, ZIP, instalação ou teste do Poly Bridge 3.
- Alternativa: avaliar uma cópia Linux legítima quando disponível. A Steam lista 4 GB e Vulkan para Linux, então a viabilidade no RG43H de 2 GB segue aberta.

### Estudo sem alterar a proteção

- A análise detectou dependências Java pairip e pairip-licensecheck. A rota Unity direta não executa o Java/DEX do APK.
- SSH confirmou aarch64 no RG43H e não encontrou Waydroid, Anbox ou dispositivos binder expostos. A consulta foi somente leitura.

### Edição PC 1.5.10 em Downloads

- ISO `tenoke-poly.bridge.3.v1.5.10.iso`. SHA-256 `f0ddb92eeecaba8918134a828039b453c2fdd06d3be87c99e7c61931d61a463a`.
- Inspeção local somente leitura: o NFO identifica proteção Steam e manda aplicar um crack. A listagem da ISO confirmou uma DLL `steam_api64.dll` substituta na pasta `Crack/`. O instalador e os binários ficaram sem execução. Backend Unity da edição 1.5.10 não verificado.
- O arquivo `Downloads/PolyBridge/PolyBridge.tar.xz` contém a edição Linux do primeiro Poly Bridge. O manifesto Steam 1850160 está ausente na biblioteca configurada neste PC.
- Rota para esta ISO encerrada pela regra de proteção do hub. Sem build, pacote ou teste no RG43H. Próximo teste com uma cópia oficial para PC: identificar o backend e avaliar a rota correspondente em `ROUTES.md`. A build oficial de Linux informa Vulkan e 4 GB de RAM, contra 2 GB no RG43H alvo. Fonte: https://store.steampowered.com/app/1850160/Poly_Bridge_3/

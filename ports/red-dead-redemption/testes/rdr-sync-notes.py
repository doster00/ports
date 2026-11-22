from pathlib import Path
import shutil
root=Path(r'D:\Projetos\claude')
project=Path(r'D:\Projetos\ports\rdr-port')
memory=Path.home() / '.claude' / 'projects' / 'd--Projetos-claude' / 'memory'
shutil.copy2(root/'RDR-RETOMADA.md',project/'docs'/'RETOMADA-CODEX.md')
for name in ('rdr-validation.log','rdr-gpu.txt','rdr-pipelines.log'):
    shutil.copy2(root/name,project/'docs'/name)
p=memory/'rdr-port.md'
if not Path(str(p)+'.before-codex').exists(): shutil.copy2(p,Path(str(p)+'.before-codex'))
p.write_text('''---
name: rdr-port
description: "RDR RG52: tela preta; diagnóstico Codex confirmou pipelines rejeitados por descriptor indexing ausente. Trabalho em andamento."
type: project
---

# Estado atualizado pelo Codex em 16/11/2026

Leia primeiro `D:\\Projetos\\ports\\rdr-port\\docs\\RETOMADA-CODEX.md` e os logs na mesma pasta.
O relato antigo está em `rdr-port.md.before-codex` e contém conclusões superadas.

- res_scale=1.0 já foi compilado/testado, swapchain 1280x720, captura preta.
- wsi=fake também entregou captura preta diretamente da GPU.
- Diagnóstico: 2583 chamadas de criação de pipelines falharam com -3; contadores de desenho direto/indexado zero.
- Validação Khronos: shaders requerem RuntimeDescriptorArray/SPV_EXT_descriptor_indexing; recursos de descritores não habilitados.
- vulkaninfo real: Mali-G52 Vulkan 1.3.303, descriptorIndexing/runtimeDescriptorArray/updateAfterBind/partiallyBound falsos. Anúncio artificial de extensão no loader não implementa recursos.
- Não afirmar jogo rodando: inicialização e apresentações não comprovam vídeo. Bink também falha em OpenSL.
- Binário instalado preservado. Fonte diagnóstico em rdr-port/src/vk_bridge.cpp, backup .before-diag; compilado em /home/ark/rd-build.
- Builds nativos exigem GLIBC_2.38, não distribuir para ArkOS <=2.30.
- Usuário pediu persistir até imagem real na tela e registrar tudo para Claude. Investigar tradução real de shaders/descritores ou renderer/driver compatível; sem sucesso inventado.
''',encoding='utf-8')
p=memory/'MEMORY.md'
s=p.read_text(encoding='utf-8')
s='\n'.join('- [Port Red Dead Redemption](rdr-port.md) — 16/11: Codex confirmou pipelines Vulkan rejeitados; descriptor indexing ausente no driver. Ver docs/RETOMADA-CODEX.md; investigação em andamento, sem imagem.' if '[Port Red Dead Redemption]' in line else line for line in s.splitlines())+'\n'
p.write_text(s,encoding='utf-8')

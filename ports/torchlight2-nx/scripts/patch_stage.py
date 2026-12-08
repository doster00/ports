#!/usr/bin/env python3
"""Ajustes do torchlight2-nx sobre a cópia de trabalho (build/stage) do fonte GPL3 NextOS/T2.
Regra: só o que impede o Torchlight de compilar/rodar. Cada troca exige a âncora exata (falha se o fonte mudar).
Uso: patch_stage.py <stage>"""
import sys
from pathlib import Path

stage = Path(sys.argv[1])


def sub(fname, old, new, count=1):
    p = stage / fname
    s = p.read_text(encoding="utf-8")
    if s.count(old) != count:
        raise SystemExit(f"patch_stage: âncora {old[:60]!r} aparece {s.count(old)}x em {fname} (esperado {count})")
    p.write_text(s.replace(old, new), encoding="utf-8", newline="\n")


# 1. Sem catálogo real de shaders o fonte não recebe ZERO_ZX_GAME; o código do T2 só fecha com 1
#    (o catálogo de produção do T2 define 1: clear de textura, ids de registro, vibração).
sub("loader.c", "#define _GNU_SOURCE\n",
    "#ifndef _GNU_SOURCE\n#define _GNU_SOURCE\n#endif\n#ifndef ZERO_ZX_GAME\n#define ZERO_ZX_GAME 1\n#endif\n")

# 3. SamplerBuilder do SDK 8.2 = layout desempacotado de struct nvn_sampler_builder (medido nos setters do sdk:
#    SetMinMagFilter stp w1,w2,[x0,#8]; SetWrapMode +0x10/+0x14/+0x18; SetLodClamp +0x1c/+0x20; SetLodBias +0x24;
#    SetCompare +0x28/+0x2c; border +0x30; SetDefaults grava aniso 1.0 em +0x40, reduction +0x44, lodSnap +0x48).
sub("nvn_samplers.h",
    "static void aw_sampler_builder_translate(const uint8_t *raw,struct nvn_sampler_builder *b) {\n",
    "static void aw_sampler_builder_translate(const uint8_t *raw,struct nvn_sampler_builder *b) {\n"
    "#if TL2_SDK8\n    memcpy(b,raw,sizeof(*b));return;\n#endif\n")

# 4. O Torchlight põe rótulo de depuração numa textura cuja criação ele próprio abandonou (SPLASH.XTX com tamanho
#    block-linear do Tegra != tamanho linear do host). No NVN real é inofensivo: aqui vira no-op registrado.
sub("nvn_textures.h",
    "    case NI_nvnTextureGetDebugID:case NI_nvnTextureSetDebugLabel:case NI_nvnTextureFinalize:break;\n"
    "    default:return 0;\n    }\n    struct nvn_texture *t=nvn_texture_find(a[0]);\n",
    "    case NI_nvnTextureGetDebugID:case NI_nvnTextureSetDebugLabel:case NI_nvnTextureFinalize:break;\n"
    "    default:return 0;\n    }\n"
    "    if(id==NI_nvnTextureSetDebugLabel){unsigned k=0;for(;k<4096;k++)if(nvn_textures[k].live&&nvn_textures[k].object==a[0])break;\n"
    "        if(k==4096){printf(\"TL2_DEBUG_LABEL_UNINITIALIZED_TEXTURE object=0x%\"PRIx64\" ignored=1\\n\",a[0]);*result=0;return 1;}}\n"
    "    struct nvn_texture *t=nvn_texture_find(a[0]);\n")

# 5. Registro (fase A): cada nome NVN pedido e o endereço original no sdk 8.2 (uma linha por nome).
sub("nvn_bridge.h",
    "        nvn_pointer(nvn_original[id],4,PROT_EXEC);\n    }\n",
    "        nvn_pointer(nvn_original[id],4,PROT_EXEC);\n"
    "        {struct line tl={0};text(&tl,\"TL2_NVN_RESOLVED name=\");text(&tl,name);text(&tl,\" original=\");location(&tl,nvn_original[id]);emit(&tl);}\n"
    "    }\n")

# 6. TextureBuilder do SDK 8.2 (medido nos setters: flags +32, target +36, w/h/d +40..48, levels +52, format +56,
#    samples +60, swizzle +64, dsmode +80, packaged +88, layout(u16) +96, stride +100, glname +104) = layout normalizado
#    lido a partir de +8. O remapeamento do SDK 17.5.3 não vale aqui.
#    Textura não linear no Tegra é block-linear; o SPLASH.XTX traz os bytes nesse layout e confere GetStorageSize.
#    RGBA8 2D, 1 nível, sem LINEAR(0x10)/LINEAR_RT(0x40)/COMPRESSIBLE(0x8)/DISPLAY(0x1): layout padrão 1|(4<<4)
#    (GOB 16, reduzido pela altura como no SDK), servido pelo caminho packaged + decodificador já existentes.
sub("nvn_textures.h",
    "    b->stride=(uint32_t)b->packaged;b->packaged=0;b->packaged_layout=0;b->gl_name=0;\n",
    "#if TL2_SDK8\n"
    "    if(!b->packaged_layout && b->format==0x25 && b->levels==1 && b->depth==1 && b->target==1 && !(b->flags&0x59) && !b->stride)\n"
    "        b->packaged_layout=1|(4<<4);\n"
    "#else\n"
    "    b->stride=(uint32_t)b->packaged;b->packaged=0;b->packaged_layout=0;b->gl_name=0;\n"
    "#endif\n")

# 7. GetStorageAlignment no SDK 8.2 (0x4278b0): LINEAR_RT(0x40) -> 0x80, LINEAR(0x10) -> 0x20, block-linear comum -> 0x200.
#    O jogo compara com o alinhamento gravado no XTX. Block-linear (packaged_layout) responde 0x200.
sub("nvn_textures.h",
    "        if(id!=NI_nvnTextureInitialize){*result=id==NI_nvnTextureBuilderGetStorageSize?size:4096;return 1;}\n",
    "        if(id!=NI_nvnTextureInitialize){*result=id==NI_nvnTextureBuilderGetStorageSize?size:(TL2_SDK8&&b.packaged_layout?0x200:4096);return 1;}\n")

# 8. CounterType 0x10 = TIMESTAMP_TOP (NVN): mesmo tratamento do TIMESTAMP (0).
sub("nvn_replay.h", '        if(a[0])stop("NVN_COUNTER_TYPE_REQUIRED"', '        if(a[0]&&a[0]!=0x10)stop("NVN_COUNTER_TYPE_REQUIRED"')
sub("nvn_async_frame.h", '                if(a[0])stop("NVN_COUNTER_TYPE_REQUIRED"', '                if(a[0]&&a[0]!=0x10)stop("NVN_COUNTER_TYPE_REQUIRED"')

# 9. Fase B (clear+present antes do catálogo de shaders): programa sem GLSL vira "pendente" (compute_only=2, sem estágios),
#    registrado com a assinatura do controle; ligar um pendente desliga os estágios; desenho sem os dois estágios é omitido
#    e contado (clear, cópias e present seguem reais).
#    Fase C: antes de virar pendente, cada estágio é procurado no catálogo gerado (src/tl2/tl2_shaders.h, sha256 de
#    código+controle). Par VS+FS achado = programa real; o pendente registra os hashes para entrar no catálogo depois.
sub("nvn_shaders.h", "static void nvn_megaman_uniforms(struct nvn_program *p,unsigned source) {\n",
    "#if TL2_SDK8\n#include \"tl2_shaders.h\"\n#endif\nstatic void nvn_megaman_uniforms(struct nvn_program *p,unsigned source) {\n")
sub("nvn_shaders.h",
    "        unsigned matched=0,sources[2]={0};\n#ifdef MOMO_SHADERS\n",
    "        unsigned matched=0,sources[2]={0};\n"
    "#if TL2_SDK8\n"
    "        {   unsigned tl2_sources[2]={0},tl2_mask=0,tl2_all=1;\n"
    "            for(unsigned i=0;i<a[1];i++) {\n"
    "                uint8_t ch[32],kh[32];unsigned cs,ks,hashed;\n"
    "                unsigned idx=tl2_shader_match(inputs[i*2],inputs[i*2+1],ch,kh,&cs,&ks,&hashed);\n"
    "                if(idx!=TL2_SHADER_NONE && !(tl2_mask&(1u<<nvn_shader_sources[idx].stage))) {\n"
    "                    unsigned st=nvn_shader_sources[idx].stage;tl2_mask|=1u<<st;tl2_sources[st]=idx;\n"
    "                    printf(\"TL2_SHADER_MATCH object=0x%\"PRIx64\" id=%\"PRIu64\" stage-index=%u source=%u name=%s\\n\",p->object,p->id,i,idx,nvn_shader_sources[idx].original);\n"
    "                    continue;\n"
    "                }\n"
    "                tl2_all=0;\n"
    "                const uint8_t *h=nvn_pointer(inputs[i*2+1],0x40,PROT_READ);\n"
    "                printf(\"TL2_SHADER_PENDING object=0x%\"PRIx64\" id=%\"PRIu64\" stage-index=%u code=0x%\"PRIx64\" control=0x%\"PRIx64\" control-bytes=0x%x code-bytes=0x%x head=\",p->object,p->id,i,inputs[i*2],inputs[i*2+1],ks,cs);\n"
    "                for(unsigned k=0;k<0x40;k+=4)printf(\"%08x\",read32(h+k));\n"
    "                if(hashed){printf(\" code-hash=\");for(unsigned k=0;k<32;k++)printf(\"%02x\",ch[k]);printf(\" control-hash=\");for(unsigned k=0;k<32;k++)printf(\"%02x\",kh[k]);}\n"
    "                putchar('\\n');\n"
    "            }\n"
    "            if(tl2_all && tl2_mask==3) {\n"
    "                memcpy(p->sources,tl2_sources,sizeof(tl2_sources));p->stage_mask=3;*result=1;return 1;\n"
    "            }\n"
    "        }\n"
    "        p->stage_mask=0;p->sources[0]=p->sources[1]=0;p->compute_only=2;*result=1;return 1;\n"
    "#endif\n"
    "#ifdef MOMO_SHADERS\n")
sub("nvn_shaders.h",
    "    if(p && p->compute_only)return;\n",
    "    if(p && p->compute_only==2){memset(bound,0,2*sizeof(*bound));return;}\n"
    "    if(p && p->compute_only)return;\n")
sub("nvn_render.h",
    "    if(nvn_skip.active){nvn_skip.draws_skipped++;return;}\n#ifdef ANIMAL_WELL_SHADERS\n",
    "    if(nvn_skip.active){nvn_skip.draws_skipped++;return;}\n"
    "#if TL2_SDK8\n"
    "    if(!nvn_render.program_stages[0].object || !nvn_render.program_stages[1].object) {\n"
    "        static uint64_t tl2_pending_draws;tl2_pending_draws++;\n"
    "        if(tl2_pending_draws<=4 || !(tl2_pending_draws&(tl2_pending_draws-1)))printf(\"TL2_DRAW_PENDING_SHADER count=%\"PRIu64\" primitive=%\"PRIu64\"\\n\",tl2_pending_draws,r->args[0]);\n"
    "        return;\n"
    "    }\n"
    "#endif\n"
    "#ifdef ANIMAL_WELL_SHADERS\n")

# 10. WindowBuilder do SDK 8.2 (setters 0x4298d0..0x429920): +8 device, +0x10 count, +0x14 active, +0x18 textures,
#     +0x20 native window, +0x28 interval-1.
sub("nvn_window.h",
    "        memcpy(&b.interval_minus_one,raw+0x20,4);memcpy(&b.textures,raw+0x28,8);\n",
    "        memcpy(&b.interval_minus_one,raw+0x20,4);memcpy(&b.textures,raw+0x28,8);\n"
    "#if TL2_SDK8\n"
    "        memcpy(&b.textures,raw+0x18,8);memcpy(&b.native,raw+0x20,8);memcpy(&b.interval_minus_one,raw+0x28,4);\n"
    "#endif\n")

# 11. nvnCommandBufferDrawTexture(cmd, handle, dstRegion*, srcRegion*): o splash vai à janela por ele. Gravado com as duas
#     regiões (4 floats cada) no payload; no replay, desenhado por tl2_draw_texture (src/tl2/tl2_draw_texture.h).
sub("nvn_commands.h",
    "    case NI_nvnCommandBufferBindMultisampleState:*payload=24;break;\n",
    "    case NI_nvnCommandBufferBindMultisampleState:*payload=24;break;\n"
    "    case NI_nvnCommandBufferDrawTexture:*payload=32;break;\n")
sub("nvn_commands.h",
    "    case NI_nvnCommandBufferClearColor:source=f->args[2];break;\n",
    "    case NI_nvnCommandBufferClearColor:source=f->args[2];break;\n"
    "    case NI_nvnCommandBufferDrawTexture:\n"
    "        memcpy(snapshot.payload,nvn_pointer(f->args[2],16,PROT_READ),16);\n"
    "        memcpy(snapshot.payload+16,nvn_pointer(f->args[3],16,PROT_READ),16);break;\n")
sub("nvn_commands.h",
    "    if(bytes && id!=NI_nvnCommandBufferSetRenderTargets && ",
    "    if(bytes && id!=NI_nvnCommandBufferDrawTexture && id!=NI_nvnCommandBufferSetRenderTargets && ")
sub("nvn_commands.h",
    "    case NI_nvnCommandBufferSetLineWidth:case NI_nvnCommandBufferSetPointSize:\n"
    "    case NI_nvnCommandBufferSetSamplerPool:",
    "    case NI_nvnCommandBufferSetLineWidth:case NI_nvnCommandBufferSetPointSize:case NI_nvnCommandBufferDrawTexture:\n"
    "    case NI_nvnCommandBufferSetSamplerPool:")
sub("nvn_render.h",
    "    case NI_nvnCommandBufferSetLineWidth:case NI_nvnCommandBufferSetPointSize: {\n        float size;",
    "    case NI_nvnCommandBufferDrawTexture:tl2_draw_texture(r);return 1;\n"
    "    case NI_nvnCommandBufferSetLineWidth:case NI_nvnCommandBufferSetPointSize: {\n        float size;")
sub("nvn_render.h", "static void nvn_render_draw_inner(struct nvn_record *r) {\n",
    "#include \"tl2_draw_texture.h\"\nstatic void nvn_render_draw_inner(struct nvn_record *r) {\n")

# 12. IApplicationFunctions 50 = GetPseudoDeviceId (UUID de 16 bytes; fixo e sem relação com o aparelho).
#     GetDesiredLanguage (21) lê TL2_LANGUAGE (ex.: pt-BR); padrão en-US como no fonte.
sub("ipc.h",
    "    if(endpoint==EP_APP_FUNCTIONS && req.command==130) {\n",
    "    if(endpoint==EP_APP_FUNCTIONS && req.command==50) {\n"
    "        static const uint8_t tl2_pseudo_id[16]={0x74,0x6c,0x32,0x2d,0x6e,0x78,0x2d,0x70,0x73,0x65,0x75,0x64,0x6f,0x2d,0x69,0x64};\n"
    "        ipc_reply(buffer,req.token,0,tl2_pseudo_id,16,0,req.domain);return;\n"
    "    }\n"
    "    if(endpoint==EP_APP_FUNCTIONS && req.command==130) {\n")
sub("ipc.h",
    "        const char language[8]={'e','n','-','U','S',0,0,0};\n",
    "        char language[8]={'e','n','-','U','S',0,0,0};\n"
    "        {const char *l=getenv(\"TL2_LANGUAGE\");if(l&&*l&&strlen(l)<8){memset(language,0,8);memcpy(language,l,strlen(l));}}\n")

# 13. audin:u (FMOD lista entradas de áudio): ListAudioIns/Auto/ByFilter (0/2/4) = zero dispositivos; o resto para.
sub("ipc.h", "    EP_AUDOUT_MANAGER, EP_AUDOUT, EP_SAVE_DIR };", "    EP_AUDOUT_MANAGER, EP_AUDOUT, EP_SAVE_DIR, EP_TL2_AUDIN };")
sub("ipc.h",
    "    if(!memcmp(name,\"audout:u\",8))found=EP_AUDOUT_MANAGER;\n    return found;\n",
    "    if(!memcmp(name,\"audout:u\",8))found=EP_AUDOUT_MANAGER;\n"
    "    if(!memcmp(name,\"audin:u\\0\",8))found=EP_TL2_AUDIN;\n    return found;\n")
sub("ipc.h",
    "    if(endpoint==EP_AW_STUB) {\n",
    "    if(endpoint==EP_TL2_AUDIN) {\n"
    "        if(req.command==0||req.command==2||req.command==4){uint32_t none=0;\n"
    "            struct line l={0};text(&l,\"TL2_AUDIN_LIST devices=0 command=\");hex(&l,req.command);emit(&l);\n"
    "            ipc_reply(buffer,req.token,0,&none,4,0,req.domain);return;}\n"
    "        stop(\"TL2_AUDIN_COMMAND\",pc,req.command,20);\n"
    "    }\n"
    "    if(endpoint==EP_AW_STUB) {\n")

# 14. IFriendService 10101 GetFriendList (e 10100 GetFriendListIds): offline, s32 count = 0.
sub("zero_friends.h",
    "    if(req->command==1) {\n        /* Cancel with no outstanding request",
    "    if(endpoint==EP_FRIENDS_SERVICE && (req->command==10100 || req->command==10101)) {\n"
    "        int32_t none=0;struct line l={0};text(&l,\"TL2_FRIEND_LIST count=0 command=\");hex(&l,req->command);emit(&l);\n"
    "        ipc_reply(buffer,req->token,0,&none,4,0,req->domain);return 1;\n"
    "    }\n"
    "    if(req->command==1) {\n        /* Cancel with no outstanding request")

# 15. aoc:u 3 ListAddOnContent: sem DLC instalado, count 0 (mesma política do comando 2).
sub("ipc.h",
    "    if(endpoint==EP_AOC && req.command==2) {\n",
    "    if(endpoint==EP_AOC && req.command==3) {\n"
    "        uint32_t count=0;ipc_reply(buffer,req.token,0,&count,4,0,req.domain);return;\n"
    "    }\n"
    "    if(endpoint==EP_AOC && req.command==2) {\n")

# 16. Leitura da RomFS: o fonte limita 64 MiB por pedido; o Torchlight lê blocos maiores dos PAK. Teto 768 MiB
#     (continua conferindo intervalo e buffer de saída); pedidos > 64 MiB são registrados.
sub("filesystem.h", "if(offset>romfs_size || size>romfs_size-offset || size>(64ULL<<20) ||",
    "if(size>(64ULL<<20)){struct line t={0};text(&t,\"TL2_ROMFS_LARGE_READ offset=\");hex(&t,offset);text(&t,\" size=\");hex(&t,size);emit(&t);}\n"
    "        if(offset>romfs_size || size>romfs_size-offset || size>(768ULL<<20) ||")

# 17. Leitura grande da RomFS vira mmap do arquivo (MAP_PRIVATE|MAP_FIXED) sobre o meio alinhado do buffer:
#     o Torchlight lê o DATA.PAK inteiro (1,15 GB) num pedido; copiado, não cabe nos 1 GB do R36S. Mapeado,
#     as páginas são cache limpo do arquivo (o kernel descarta e relê). Exige dest%4096 == offset%4096
#     (romfs_build.py alinha arquivos >= 1 MiB em página). Bordas e casos não congruentes: pread como antes.
sub("filesystem.h", "size>(768ULL<<20) ||", "0 ||")
sub("filesystem.h",
    "        uint64_t done=0;uint8_t *dest=size?(uint8_t *)(uintptr_t)req->outputs[0].address:NULL;\n",
    "        uint64_t done=0;uint8_t *dest=size?(uint8_t *)(uintptr_t)req->outputs[0].address:NULL;\n"
    "        uint64_t map_lo=0,map_hi=0;\n"
    "        if(size>=(16ULL<<20) && !romfs_overlay_on) {\n"
    "            uint64_t fo=ROMFS_OFFSET+offset,d=(uint64_t)(uintptr_t)dest,skip=(4096-(d&4095))&4095;\n"
    "            struct line t={0};text(&t,\"TL2_ROMFS_MMAP dest=\");hex(&t,d);text(&t,\" file=\");hex(&t,fo);\n"
    "            if((d&4095)==(fo&4095) && size>skip+4096) {\n"
    "                uint64_t len=(size-skip)&~4095ULL;\n"
    "                void *m=mmap(dest+skip,len,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_FIXED|MAP_NORESERVE,romfs_fd,(off_t)(fo+skip));\n"
    "                if(m==(void *)(dest+skip)){map_lo=skip;map_hi=skip+len;text(&t,\" mapped=\");hex(&t,len);}\n"
    "                else{text(&t,\" mmap-errno=\");hex(&t,(uint64_t)errno);}\n"
    "            } else text(&t,\" incongruent=1\");\n"
    "            emit(&t);\n"
    "        }\n"
    "        if(map_hi){t2_gzram_touch((uintptr_t)dest,map_lo);t2_gzram_touch((uintptr_t)(dest+map_hi),size-map_hi);}\n"
    "        else\n")
sub("filesystem.h",
    "        while(done<size) {\n            ssize_t got=pread(romfs_fd,dest+done,size-done,ROMFS_OFFSET+offset+done);\n",
    "        while(done<size) {\n            if(map_hi && done==map_lo){done=map_hi;continue;}\n"
    "            uint64_t want=(map_hi && done<map_lo)?map_lo-done:size-done;\n"
    "            ssize_t got=pread(romfs_fd,dest+done,want,ROMFS_OFFSET+offset+done);\n")

# 18. SDK 8.2: textura block-linear pequena tem alinhamento 0x200 (patch 7), então o offset no pool pode ser 0x2200.
#     O host rastreia texturas por intervalo de bytes, não por página: basta exigir 0x200.
sub("nvn_textures.h", "if(b.offset%4096 || b.offset>pool->size", "if(b.offset%(TL2_SDK8?0x200:4096) || b.offset>pool->size")

# 19. nvnTextureReadTexels (lock de leitura do Ogre): src/tl2/tl2_texels.h.
sub("nvn_textures.h", '#include "zero_texture_writes.h"\n', '#include "zero_texture_writes.h"\n#include "tl2_texels.h"\n')
sub("nvn_textures.h", "    if(id==NI_nvnTextureWriteTexels || id==NI_nvnTextureFlushTexels){",
    "    if(id==NI_nvnTextureReadTexels){tl2_read_texels(f);return 1;}\n"
    "    if(id==NI_nvnTextureWriteTexels)tl2_texture_cpu_linear(nvn_texture_find(a[0]));\n"
    "    if(id==NI_nvnTextureWriteTexels || id==NI_nvnTextureFlushTexels){")

# 20. svcBreak: registra x19..x24 (o malloc do jogo guarda o tamanho pedido em x19 antes do abort).
sub("loader.c", '        emit_svc(&b,svc);stop("GUEST_SVC_BREAK"',
    '        printf("TL2_BREAK_REGS x19=0x%llx x20=0x%llx x21=0x%llx x22=0x%llx x23=0x%llx x24=0x%llx\\n",'
    '(unsigned long long)r[19],(unsigned long long)r[20],(unsigned long long)r[21],(unsigned long long)r[22],'
    '(unsigned long long)r[23],(unsigned long long)r[24]);\n'
    '        emit_svc(&b,svc);stop("GUEST_SVC_BREAK"')

# 21. Orçamento de memória do processo: o jogo cria o heap do malloc com tudo que svcGetInfo diz estar livre e
#     carrega o DATA.PAK (1,15 GB) nele. Com 1536 MiB sobram ~150 MB e o malloc aborta ("Failed to allocate").
#     3072 MiB ~ pool de aplicação do Switch. O heap é NORESERVE sob demanda e o PAK é mmap do arquivo:
#     virtual não é RAM residente; a RAM real é medida no aparelho (VmRSS).
sub("loader.c", "#define MEMORY_BUDGET (1536ULL << 20)", "#define MEMORY_BUDGET (3072ULL << 20)")

# 22. Diagnóstico: bytes do pedido fsp 51 (OpenSaveDataFileSystem) recusado.
sub("save.h", '           memcmp(req->data+16,laboratory_uid,16) || req->data[40]!=1 || req->data[41])\n',
    '           memcmp(req->data+16,laboratory_uid,16) || req->data[40]!=1 || req->data[41]) {\n'
    '            printf("TL2_SAVE_IDENTITY size=%u",(unsigned)req->data_size);'
    'for(unsigned i=0;i<req->data_size&&i<96;i++)printf("%s%02x",i%8?"":" ",req->data[i]);printf("\\n");\n')
sub("save.h", '            stop("UNSUPPORTED_SAVE_IDENTITY",pc,program,24);\n', '            stop("UNSUPPORTED_SAVE_IDENTITY",pc,program,24);}\n')

# 23. fsp 51 para save de OUTRO aplicativo (o Torchlight chama nn::fs::IsSaveDataExisting(0x0100111010068000,uid)):
#     como no Switch sem esse save, responde fs ResultTargetNotFound (0x7d402) e o SDK devolve "não existe".
sub("save.h", "        uint64_t program=0;if(req->data_size>=16)memcpy(&program,req->data+8,8);\n",
    "        uint64_t program=0;if(req->data_size>=16)memcpy(&program,req->data+8,8);\n"
    "        if(program && program!=LC2_PROGRAM_ID && req->data_size>=72 && req->data[0]==1) {\n"
    "            printf(\"TL2_FOREIGN_SAVE program=0x%016llx result=0x7d402\\n\",(unsigned long long)program);\n"
    "            ipc_reply(buffer,req->token,0x7d402,NULL,0,0,req->domain);return 1;\n"
    "        }\n")

# 24. BindProgram com máscara 0x1f (VS|FS|TCS|TES|GS) e programa só VS+FS: o host não tem os outros estágios,
#     então a máscara gráfica completa equivale a 0x3.
sub("nvn_commands.h", "        if(f->args[2]>3 && !(!f->args[1] && !(f->args[2]&~UINT64_C(0x3c))))",
    "        if(f->args[2]>3 && !(!f->args[1] && !(f->args[2]&~UINT64_C(0x3c))) &&\n"
    "           !(TL2_SDK8 && f->args[1] && !(f->args[2]&~UINT64_C(0x1f))))")
sub("nvn_shaders.h", "    if(mask>3)stop(\"NVN_PROGRAM_STAGE_MASK_REQUIRED\",nvn_caller,mask,20);",
    "    if(TL2_SDK8 && !(mask&~UINT64_C(0x1f)))mask&=3;\n"
    "    if(mask>3)stop(\"NVN_PROGRAM_STAGE_MASK_REQUIRED\",nvn_caller,mask,20);")

# 25. Funções NVN que o main do Torchlight usa e o fonte T2 não roteia (scripts/nvn_slots.py + build/dis/uses.txt):
#     BindTextures(cmd,stage,first,count,handles*) = N BindTexture; Push/PopDebugGroup = nada;
#     BindStorageBuffer/DispatchCompute = parada legível (compute ainda não existe no host).
sub("nvn_commands.h",
    "    case NI_nvnCommandBufferSetViewports:case NI_nvnCommandBufferSetScissors:case NI_nvnCommandBufferSetDepthRanges: {\n",
    "    case NI_nvnCommandBufferBindTextures: {\n"
    "        if(a[3]>32)stop(\"TL2_BIND_TEXTURES_COUNT\",nvn_caller,a[3],20);\n"
    "        const uint64_t *handles=a[3]?nvn_pointer(a[4],a[3]*8,PROT_READ):NULL;uint64_t copy[32];\n"
    "        if(a[3])memcpy(copy,handles,a[3]*8);\n"
    "        for(uint64_t i=0;i<a[3];i++){struct nvn_frame g=*f;g.args[1]=a[1];g.args[2]=a[2]+i;g.args[3]=copy[i];\n"
    "            nvn_command_record(nvn_command_find(a[0]),NI_nvnCommandBufferBindTexture,&g);}\n"
    "        return 1;\n"
    "    }\n"
    "    case NI_nvnCommandBufferPushDebugGroup:case NI_nvnCommandBufferPopDebugGroup:return 1;\n"
    "    case NI_nvnCommandBufferBindStorageBuffer:stop(\"TL2_STORAGE_BUFFER_REQUIRED\",nvn_caller,a[1],20);return 1;\n"
    "    case NI_nvnCommandBufferDispatchCompute:stop(\"TL2_COMPUTE_REQUIRED\",nvn_caller,a[1],20);return 1;\n"
    "    case NI_nvnCommandBufferSetViewports:case NI_nvnCommandBufferSetScissors:case NI_nvnCommandBufferSetDepthRanges: {\n")

# 26. Fase C, link e draw dos programas do catálogo (GLSL ES 3.20 com blocos std140, src/tl2/tl2_ubo.h):
#     - sem o embrulho R8 do Zero/ZX (ele só sabe reescrever "#version 100"; o Torchlight não amostra R8 por swizzle);
#     - antes dos uniforms do T2, cada bloco ativo recebe a faixa NVN ligada no mesmo índice;
#     - GLES 3 limita mip por GL_TEXTURE_MAX_LEVEL (nvn_textures.h já grava): cadeia parcial não precisa do embrulho.
sub("nvn_shaders.h", "        p->zero_r8_wrapper=fragment->sampler_count && !p->zero_depth_bank;\n",
    "        p->zero_r8_wrapper=TL2_SDK8?0:(fragment->sampler_count && !p->zero_depth_bank);\n")
sub("nvn_render.h", "#include \"tl2_draw_texture.h\"\n", "#include \"tl2_draw_texture.h\"\n#include \"tl2_ubo.h\"\n")
sub("nvn_render.h", "    nvn_uniform_begin(p,program);\n",
    "    nvn_uniform_begin(p,program);\n#if TL2_SDK8\n    tl2_ubo_upload(p,program);\n#endif\n")
sub("nvn_render.h", "            if(!p->zero_mip_wrapper && zero_mip_partial(texture) && min_filter!=GL_NEAREST",
    "            if(!p->zero_mip_wrapper && !zero_mip_native_limit() && zero_mip_partial(texture) && min_filter!=GL_NEAREST")

# 27. Handle de textura no formato do NVN real (textura bits 0-19, sampler bits 20-31, palavra alta 0): o Torchlight
#     monta o handle sozinho (c1: BindTexture com 0x13e008ef = textura 0x8ef, sampler 0x13e). O T2 guarda
#     textura|sampler<<32 (o formato do seu GetTextureHandle). Normalizado na gravação: palavra alta 0 = formato real.
sub("nvn_render.h",
    "        nvn_render.texture_handles[a[0]][a[1]]=a[2];nvn_render.texture_known[a[0]][a[1]/64]|=1ULL<<(a[1]%64);return 1;\n",
    "        nvn_render.texture_handles[a[0]][a[1]]=(TL2_SDK8 && !(a[2]>>32) && (a[2]>>20))?((a[2]&0xfffffULL)|((a[2]>>20)<<32)):a[2];\n"
    "        nvn_render.texture_known[a[0]][a[1]/64]|=1ULL<<(a[1]%64);return 1;\n")

# 28. Diagnóstico: swizzle, layout e stride de cada textura criada (c2: título com R e B trocados).
sub("nvn_textures.h",
    "        printf(\"NVN_TEXTURE_REAL object=0x%\"PRIx64\" format=0x%x size=%ux%u levels=%u bytes=%\"PRIu64\" texture=%u depth=%u gpu-storage=%s no-draw\\n\",a[0],b.format,b.width,b.height,b.levels,size,t->name,",
    "        printf(\"TL2_TEXTURE_BUILDER id=%\"PRIu64\" swizzle=%u,%u,%u,%u flags=0x%x layout=0x%x stride=%u packaged=0x%\"PRIx64\"\\n\",t->id,b.swizzle[0],b.swizzle[1],b.swizzle[2],b.swizzle[3],b.flags,b.packaged_layout,b.stride,b.packaged);\n"
    "        printf(\"NVN_TEXTURE_REAL object=0x%\"PRIx64\" format=0x%x size=%ux%u levels=%u bytes=%\"PRIu64\" texture=%u depth=%u gpu-storage=%s no-draw\\n\",a[0],b.format,b.width,b.height,b.levels,size,t->name,")

# 29. Swizzle do TextureBuilder nas texturas block-linear (src/tl2/tl2_swizzle.h). Medido em c3: a arte do título
#     (ids 89..94) é RGBA8 + swizzle 4,3,2,5 e o decode block-linear do T2 não aplicava -> vermelho virava azul
#     (o usuário viu na tela). Os caminhos lineares/WriteTexels/cópia já aplicavam.
sub("nvn_textures.h", '#include "zero_texture_writes.h"\n#include "tl2_texels.h"\n',
    '#include "zero_texture_writes.h"\n#include "tl2_texels.h"\n#include "tl2_swizzle.h"\n')
sub("nvn_textures.h",
    "                    if(!megaman_blocklinear_rgba8_decode(rgba,bytes,src,size,width,height,b.packaged_layout))\n"
    "                        stop(\"NVN_TEXTURE_PACKAGED_DECODE\",nvn_caller,b.packaged_layout,20);\n",
    "                    if(!megaman_blocklinear_rgba8_decode(rgba,bytes,src,size,width,height,b.packaged_layout))\n"
    "                        stop(\"NVN_TEXTURE_PACKAGED_DECODE\",nvn_caller,b.packaged_layout,20);\n"
    "                    tl2_swizzle_rgba8(rgba,(size_t)width*height,b.swizzle);\n")
sub("nvn_packaged_lazy.h", "#define NVN_PACKAGED_LAZY_H\n", "#define NVN_PACKAGED_LAZY_H\n#include \"tl2_swizzle.h\"\n")
sub("nvn_packaged_lazy.h",
    "        free(rgba);stop(\"NVN_TEXTURE_PACKAGED_DECODE\",nvn_caller,t->b.packaged_layout,20);\n    }\n",
    "        free(rgba);stop(\"NVN_TEXTURE_PACKAGED_DECODE\",nvn_caller,t->b.packaged_layout,20);\n    }\n"
    "    tl2_swizzle_rgba8(rgba,(size_t)t->b.width*t->b.height,t->b.swizzle);\n")

# 30. Fase D (sair do título, src/tl2/tl2_compute.h): BindProgram de compute (máscara 0x20, skin*_c) não mexe nos
#     estágios gráficos; com TL2_COMPUTE_SKIP=1 BindStorageBuffer/DispatchCompute viram no-op contado; com
#     TL2_SHADER_DUMP=1 cada pendente despeja a memória decifrada em volta do controle (para achar o fonte #MSDB).
sub("nvn_bridge.h", '#include "nvn_commands.h"\n', '#include "tl2_compute.h"\n#include "nvn_commands.h"\n')
sub("nvn_commands.h", "           !(TL2_SDK8 && f->args[1] && !(f->args[2]&~UINT64_C(0x1f))))",
    "           !(TL2_SDK8 && f->args[1] && !(f->args[2]&~UINT64_C(0x3f))))")
sub("nvn_shaders.h", "    if(TL2_SDK8 && !(mask&~UINT64_C(0x1f)))mask&=3;\n",
    "    if(TL2_SDK8 && mask==UINT64_C(0x20)){tl2_compute_bind(object);return;}\n"
    "    if(TL2_SDK8 && !(mask&~UINT64_C(0x3f)))mask&=3;\n")
# 31. Skin na CPU (src/tl2/tl2_compute.h): BindStorageBuffer/DispatchCompute entram na fila (sem carga útil) e a
#     reprodução executa o skin1..4_c em C, na ordem dos draws; UBO do estágio compute (5) guardado à parte, os
#     estágios 2..4 (que o host não tem) são aceitos sem efeito. TL2_COMPUTE_SKIP=1 = no-op (patch 30).
sub("nvn_commands.h", "    case NI_nvnCommandBufferSetRasterizerDiscard:break;\n",
    "    case NI_nvnCommandBufferSetRasterizerDiscard:break;\n"
    "    case NI_nvnCommandBufferBindStorageBuffer:case NI_nvnCommandBufferDispatchCompute:break;\n")
sub("nvn_commands.h",
    "    case NI_nvnCommandBufferBindStorageBuffer:stop(\"TL2_STORAGE_BUFFER_REQUIRED\",nvn_caller,a[1],20);return 1;\n"
    "    case NI_nvnCommandBufferDispatchCompute:stop(\"TL2_COMPUTE_REQUIRED\",nvn_caller,a[1],20);return 1;\n",
    "    case NI_nvnCommandBufferBindStorageBuffer:\n"
    "        if(a[1]!=5)stop(\"TL2_STORAGE_BUFFER_REQUIRED\",nvn_caller,a[1],20);\n"
    "        if(!tl2_compute_skip(\"BindStorageBuffer\",a[1]))nvn_command_record(nvn_command_find(a[0]),NI_nvnCommandBufferBindStorageBuffer,f);\n"
    "        return 1;\n"
    "    case NI_nvnCommandBufferDispatchCompute:\n"
    "        if(!tl2_compute_skip(\"DispatchCompute\",a[1]))nvn_command_record(nvn_command_find(a[0]),NI_nvnCommandBufferDispatchCompute,f);\n"
    "        return 1;\n")
sub("nvn_render.h",
    "    case NI_nvnCommandBufferBindUniformBuffer:\n        if(a[0]>1||a[1]>=16)stop(\"NVN_UNIFORM_BINDING\",nvn_caller,a[1],24);\n",
    "    case NI_nvnCommandBufferBindStorageBuffer:if(a[1]<8)tl2_compute.ssbo[a[1]]=(struct tl2_range){a[2],a[3]};return 1;\n"
    "    case NI_nvnCommandBufferDispatchCompute:tl2_compute_dispatch(a[0],a[1],a[2]);return 1;\n"
    "    case NI_nvnCommandBufferBindUniformBuffer:\n"
    "        if(TL2_SDK8 && a[0]>1 && a[0]<=5 && a[1]<16){if(a[0]==5)tl2_compute.ubo[a[1]]=(struct tl2_range){a[2],a[3]};return 1;}\n"
    "        if(a[0]>1||a[1]>=16)stop(\"NVN_UNIFORM_BINDING\",nvn_caller,a[1],24);\n")
sub("nvn_shaders.h",
    "                putchar('\\n');\n            }\n            if(tl2_all && tl2_mask==3) {\n",
    "                putchar('\\n');\n"
    "                tl2_compute_register(p->object,ks);\n"
    "                tl2_shader_dump(p->id,i,hashed?(uint64_t)(uintptr_t)nvn_gpu_pointer(inputs[i*2],cs,PROT_READ):0,cs,inputs[i*2+1]);\n"
    "            }\n            if(tl2_all && tl2_mask==3) {\n")

# 32. hid 107 DisconnectNpad (u32 npad, pad, u64 aruid): o Torchlight chama ao entrar no menu principal (d3). Sucesso
#     sem efeito no anel: o controle físico do jogador 1 continua conectado (é o único que o host tem).
sub("input.h", "    if(req->command==103 || req->command==104) {\n",
    "    if(TL2_SDK8 && req->command==107) {\n"
    "        hid_aruid(req,8,pc);\n"
    "        printf(\"TL2_HID_DISCONNECT_NPAD npad=0x%x ignored=1\\n\",read32(req->data));\n"
    "        ipc_reply(buffer,req->token,0,NULL,0,0,req->domain);return 1;\n"
    "    }\n"
    "    if(req->command==103 || req->command==104) {\n")

# 33. Texturas BC (cenário 3D sem textura, 07/12/2026): o jogo grava no arquivo o GetStorageSize/GetStorageAlignment
#     do NVN real e compara (main+0x1996168 / +0x1997544); se diferir, desiste da textura e o material cai no
#     FixedFunction sem textura. O layout BC block-linear do Zero/ZX já é o do Tegra; só o total era arredondado a
#     4096. No SDK 8.2 o block-linear alinha a 0x200 (patch 7): total e alinhamento BC passam a 0x200.
#     Depois do decode BC aplica-se o swizzle do builder (o decode block-linear RGBA8 já aplicava, patch 29).
#     TL2_TEX_SIZE_LOG=1 imprime cada GetStorageSize (formato, dimensões, níveis, flags, resposta).
sub("nvn_textures.h",
    "            levels[i]=m.offset;size=m.offset+m.size;\n        }\n        return (size+4095)&~UINT64_C(4095);\n",
    "            levels[i]=m.offset;size=m.offset+m.size;\n        }\n"
    "        if(TL2_SDK8)return (size+511)&~UINT64_C(511);\n"
    "        return (size+4095)&~UINT64_C(4095);\n")
sub("nvn_textures.h",
    "        if(id!=NI_nvnTextureInitialize){*result=id==NI_nvnTextureBuilderGetStorageSize?size:(TL2_SDK8&&b.packaged_layout?0x200:4096);return 1;}\n",
    "        if(id!=NI_nvnTextureInitialize){*result=id==NI_nvnTextureBuilderGetStorageSize?size:(TL2_SDK8&&(b.packaged_layout||zero_bc_bytes(b.format))?0x200:4096);\n"
    "            static int tl2_tsl=-1;if(tl2_tsl<0){const char *o=getenv(\"TL2_TEX_SIZE_LOG\");tl2_tsl=o&&*o=='1';}\n"
    "            if(tl2_tsl)printf(\"TL2_TEX_SIZE q=%s format=0x%x size=%ux%u levels=%u flags=0x%x target=%u layout=0x%x result=0x%\"PRIx64\"\\n\",\n"
    "                id==NI_nvnTextureBuilderGetStorageSize?\"size\":\"align\",b.format,b.width,b.height,b.levels,b.flags,b.target,b.packaged_layout,*result);\n"
    "            return 1;}\n")
sub("nvn_textures.h",
    "                if(bc) {\n                    zero_texture_bc_pixels(t,i,NULL,rgba,bytes);\n                } else if(b.packaged_layout) {\n",
    "                if(bc) {\n                    zero_texture_bc_pixels(t,i,NULL,rgba,bytes);\n"
    "                    if(TL2_SDK8 && !zero_bc_float(b.format))tl2_swizzle_rgba8(rgba,(size_t)width*height,b.swizzle);\n"
    "                } else if(b.packaged_layout) {\n")

# 34. Upload BC reduzido em 16 bits (src/tl2/tl2_bc_upload.h): sem isso os 15 atlas BC3 2048x2048 do menu viram
#     240 MiB de RGBA8 e o R36S para no piso de memória (e1). A textura tratada fica marcada (tl2_bc_reduced) e uma
#     atualização da CPU refaz o mesmo upload reduzido em vez do glTexSubImage2D no tamanho lógico.
sub("nvn_textures.h",
    "    uint64_t levels[14];GLuint name,depth_buffer;unsigned live,references,draws,normal_guarded,normal_unmaterialized;\n",
    "    uint64_t levels[14];GLuint name,depth_buffer;unsigned live,references,draws,normal_guarded,normal_unmaterialized;\n"
    "    unsigned tl2_bc_reduced;\n")
sub("nvn_textures.h", '#include "tl2_swizzle.h"\n', '#include "tl2_swizzle.h"\n#include "tl2_bc_upload.h"\n')
sub("nvn_textures.h",
    "static void zero_texture_refresh(struct nvn_texture *t) {\n    t=zero_texture_storage_state(t);\n"
    "    if(!__atomic_exchange_n(&t->zero_cpu_dirty,0,__ATOMIC_ACQ_REL))return;\n",
    "static unsigned tl2_bc_upload(struct nvn_texture *t,const struct nvn_texture_builder *b);\n"
    "static void zero_texture_refresh(struct nvn_texture *t) {\n    t=zero_texture_storage_state(t);\n"
    "    if(!__atomic_exchange_n(&t->zero_cpu_dirty,0,__ATOMIC_ACQ_REL))return;\n"
    "    if(t->tl2_bc_reduced){glBindTexture(GL_TEXTURE_2D,t->name);(void)tl2_bc_upload(t,&t->b);return;}\n")
sub("nvn_textures.h",
    "            unsigned width=b.width,height=b.height;\n            if(t->host_half){",
    "            unsigned tl2_bc_done=TL2_SDK8&&tl2_bc_upload(t,&b);\n"
    "            unsigned width=b.width,height=b.height;\n            if(t->host_half){")
sub("nvn_textures.h",
    "for(unsigned i=0;i<b.levels&&!t->host_half&&!t->packaged_lazy&&!t->t2_page.deferred;i++) {",
    "for(unsigned i=0;i<b.levels&&!tl2_bc_done&&!t->host_half&&!t->packaged_lazy&&!t->t2_page.deferred;i++) {")

# 35. Stubs de TLS com offset grande (lentidão, 07/12/2026): no nosso binário virtual_tpidr fica a TP+0x15ee0, fora do
#     LDR imediato (<= 32760); o T2 então não instalava NENHUM stub (TLS_READ_STUBS sites=0) e cada mrs tpidr*_el0
#     do jogo virava sinal: 9,4 milhões em 170 s, ~30% da CPU no kernel (perf da sonda e5). Offset grande usa
#     mrs rt,tpidr_el0; add rt,rt,#hi,lsl #12; ldr rt,[rt,#lo]; b volta — mesmos 16 bytes, sem registrador extra.
sub("tls_stubs.h", "static int tls_stub_offset_valid(uint64_t offset) {return !(offset&7) && offset<=32760;}\n",
    "static int tls_stub_offset_valid(uint64_t offset) {return !(offset&7) && (offset<=32760 || (TL2_SDK8 && offset<(UINT64_C(1)<<24)));}\n")
sub("tls_stubs.h",
    "       !tls_stub_branch(pc,stub,&entry) || !tls_stub_branch(stub+8,pc+4,&out[2]))return 0;\n"
    "    out[0]=0xd53bd040U|rt; /* TPIDR_EL0 remains the host pthread's real TP. */\n"
    "    out[1]=0xf9400000U|((uint32_t)(offset/8)<<10)|(rt<<5)|rt;\n"
    "    out[3]=0; /* Unreachable slot tail remains the anonymous mapping's zero. */\n",
    "       !tls_stub_branch(pc,stub,&entry))return 0;\n"
    "    out[0]=0xd53bd040U|rt; /* TPIDR_EL0 remains the host pthread's real TP. */\n"
    "    if(offset<=32760) {\n"
    "        if(!tls_stub_branch(stub+8,pc+4,&out[2]))return 0;\n"
    "        out[1]=0xf9400000U|((uint32_t)(offset/8)<<10)|(rt<<5)|rt;\n"
    "        out[3]=0; /* Unreachable slot tail remains the anonymous mapping's zero. */\n"
    "    } else {\n"
    "        if(!tls_stub_branch(stub+12,pc+4,&out[3]))return 0;\n"
    "        out[1]=0x91400000U|((uint32_t)(offset>>12)<<10)|(rt<<5)|rt;          /* add rt,rt,#hi,lsl #12 */\n"
    "        out[2]=0xf9400000U|((uint32_t)((offset&0xfff)/8)<<10)|(rt<<5)|rt;   /* ldr rt,[rt,#lo] */\n"
    "    }\n")

# 36. getenv por draw (perf e5: getenv+strncmp ~1,2% na thread GL): o teste de diagnóstico de cada draw relia
#     COTM_DRAW_DIAGNOSTICS; usa o valor já lido na configuração (explicit_diag).
sub("nvn_render.h", '    return (getenv("COTM_DRAW_DIAGNOSTICS")&&nvn_replay.draws<16) ||\n',
    '    return (explicit_diag&&nvn_replay.draws<16) ||\n')

# 37. Efeito manada (lentidão, 07/12/2026): o T2 faz pthread_cond_broadcast(&kernel_changed) ao fim de TODA SVC, e as
#     threads paradas em mutex/variável de condição do jogo dormiam nessa condição global: cada SVC acordava todas
#     (strace e9: 16 mil futex/s, 45 mil EAGAIN em 10 s; perf e8: ~30% da CPU no kernel em ~12 threads de trabalho).
#     Agora cada guest_thread tem tl2_cond: mutex_wait/key_wait dormem nela e mutex_release/key_signal acordam só a
#     thread escolhida. As demais esperas (eventos, áudio, pausa) seguem na condição global.
#     TL2_PRIVATE_WAIT=0 volta ao comportamento original.
sub("threading.h", "    ucontext_t *kernel_context;ucontext_t paused_context;\n};\n",
    "    ucontext_t *kernel_context;ucontext_t paused_context;\n    pthread_cond_t tl2_cond;\n};\n")
sub("threading.h",
    "static uint32_t wait_synchronization(uint64_t address,int count,int64_t timeout,uint32_t *index,uint64_t pc) {\n",
    "static int tl2_private_wait=-1;\n"
    "static pthread_cond_t *tl2_wait_cond(struct guest_thread *t) {\n"
    "    if(tl2_private_wait<0){const char *o=getenv(\"TL2_PRIVATE_WAIT\");tl2_private_wait=!o||strcmp(o,\"0\");\n"
    "        printf(\"TL2_PRIVATE_WAIT enabled=%d\\n\",tl2_private_wait);}\n"
    "    return tl2_private_wait?&t->tl2_cond:&kernel_changed;\n"
    "}\n"
    "static int tl2_thread_wait(struct guest_thread *t,int64_t timeout,const struct timespec *deadline) {\n"
    "    if(timeout<0)return pthread_cond_wait(tl2_wait_cond(t),&kernel_mutex);\n"
    "    if(!timeout)return ETIMEDOUT;\n"
    "    return pthread_cond_clockwait(tl2_wait_cond(t),&kernel_mutex,CLOCK_MONOTONIC,deadline);\n"
    "}\n"
    "static uint32_t wait_synchronization(uint64_t address,int count,int64_t timeout,uint32_t *index,uint64_t pc) {\n")
sub("threading.h", "    if(next)next->waiting_mutex=0;\n    pthread_cond_broadcast(&kernel_changed);\n",
    "    if(next){next->waiting_mutex=0;pthread_cond_signal(tl2_wait_cond(next));}\n    pthread_cond_broadcast(&kernel_changed);\n")
sub("threading.h", "    while(current->waiting_mutex)pthread_cond_wait(&kernel_changed,&kernel_mutex);\n",
    "    while(current->waiting_mutex)pthread_cond_wait(tl2_wait_cond(current),&kernel_mutex);\n")
sub("threading.h", "        int rc=kernel_wait(timeout,&deadline);\n        if(rc==ETIMEDOUT && !current->key_ready)",
    "        int rc=tl2_thread_wait(current,timeout,&deadline);\n        if(rc==ETIMEDOUT && !current->key_ready)")
sub("threading.h", "        threads[i].key_ready=1;if(count>0)count--;\n",
    "        threads[i].key_ready=1;pthread_cond_signal(tl2_wait_cond(&threads[i]));if(count>0)count--;\n")

# 38. Polling das threads de trabalho (perf -g e13): o jogo faz SleepThread de 10-100 us em laço; cada um pegava o
#     kernel_mutex global e terminava com broadcast. SleepThread não toca estado do kernel: com TL2_FAST_SLEEP (padrão 1)
#     dorme direto no tratador do sinal, sem mutex nem broadcast. Com espera privada (patch 37), Arbitrate
#     Lock/Unlock (0x1a/0x1b) e Wait/SignalProcessWideKey (0x1c/0x1d) já acordam a thread certa: sem broadcast global.
sub("loader.c",
    "        if(local_register_trap(ctx,instruction)) {\n"
    "            current_guest_context=previous;signal_handler_depth--;return;\n"
    "        }\n    }\n"
    "    struct guest_profile_scope profile;guest_profile_begin(&profile,instruction);\n",
    "        if(local_register_trap(ctx,instruction)) {\n"
    "            current_guest_context=previous;signal_handler_depth--;return;\n"
    "        }\n"
    "        static int tl2_fast_sleep=-1;\n"
    "        if(tl2_fast_sleep<0){const char *o=getenv(\"TL2_FAST_SLEEP\");tl2_fast_sleep=!o||strcmp(o,\"0\");}\n"
    "        if(TL2_SDK8 && tl2_fast_sleep && instruction==0xd4000161U) {\n"
    "            int saved_errno=errno;int64_t ns=(int64_t)ctx->uc_mcontext.regs[0];\n"
    "            if(ns>0){struct timespec delay={ns/1000000000,ns%1000000000};while(nanosleep(&delay,&delay)&&errno==EINTR){}}\n"
    "            else sched_yield();\n"
    "            ctx->uc_mcontext.pc+=4;errno=saved_errno;current_guest_context=previous;signal_handler_depth--;return;\n"
    "        }\n    }\n"
    "    struct guest_profile_scope profile;guest_profile_begin(&profile,instruction);\n")
sub("loader.c",
    "    pthread_cond_broadcast(&kernel_changed);pthread_mutex_unlock(&kernel_mutex);\n    current_guest_context=previous;\n",
    "    if(!(TL2_SDK8 && tl2_private_wait>0 && (instruction==0xd4000341U || instruction==0xd4000361U ||\n"
    "         instruction==0xd4000381U || instruction==0xd40003a1U)))\n"
    "        pthread_cond_broadcast(&kernel_changed);\n"
    "    pthread_mutex_unlock(&kernel_mutex);\n    current_guest_context=previous;\n")
sub("threading.h", "    if(next){next->waiting_mutex=0;pthread_cond_signal(tl2_wait_cond(next));}\n    pthread_cond_broadcast(&kernel_changed);\n",
    "    if(next){next->waiting_mutex=0;pthread_cond_signal(tl2_wait_cond(next));}\n    if(tl2_private_wait<=0)pthread_cond_broadcast(&kernel_changed);\n")
sub("threading.h", "    key_retire(key,0);\n    pthread_cond_broadcast(&kernel_changed);\n",
    "    key_retire(key,0);\n    if(tl2_private_wait<=0)pthread_cond_broadcast(&kernel_changed);\n")

# 39. Texto e botões do menu invisíveis (e19, 07/12/2026): os atlas de fonte são R8 com swizzle RRRR; no modo
#     ZERO_ZX_GAME o upload decodifica R8 com identidade (R,0,0,0 → alfa 0) e deixa o swizzle para o wrapper de
#     amostragem dos shaders do Animal Well, que os shaders do TL2 não têm. MOMO_TEXTURE_STATS: id=98 a=0..0.
#     No TL2 o swizzle real é aplicado no upload (como já fazem os outros caminhos).
sub("nvn_texture_formats.h",
    "#if ZERO_ZX_GAME\n        /* Preserve absent attachment channels even after GPU writes.",
    "#if ZERO_ZX_GAME && !TL2_SDK8\n        /* Preserve absent attachment channels even after GPU writes.")

# 40. Criação de personagem (e22, 07/12/2026): textura com flags 0x108 = COMPRESSIBLE | DEPTH16_PREFER_FAST_CLEAR
#     (alvo de profundidade da prévia 3D) parava em NVN_TEXTURE_LAYOUT_REQUIRED. 0x100 é só dica de desempenho do
#     NVN real; no GL não muda nada → aceita.
sub("nvn_textures.h", "    if(b->flags&~0x5dU || b->packaged)stop(\"NVN_TEXTURE_LAYOUT_REQUIRED\"",
    "    if(b->flags&~(TL2_SDK8?0x15dU:0x5dU) || b->packaged)stop(\"NVN_TEXTURE_LAYOUT_REQUIRED\"")

# 41. Criação de personagem (e24): DEPTH16 (NVN 0x32) parava em NVN_TEXTURE_FORMAT_REQUIRED. 2 bytes, só profundidade,
#     renderbuffer GL_DEPTH_COMPONENT16 (núcleo do GLES, sem extensão).
sub("nvn_texture_formats.h", "    case 0x34:case 0x35:return 4; /* D32F, D24_UNORM_S8_UINT */",
    "    case 0x34:case 0x35:return 4; /* D32F, D24_UNORM_S8_UINT */\n    case 0x32:return 2; /* D16 (torchlight2-nx, patch 41) */")
sub("nvn_texture_formats.h", "    return format==0x34?1U:format==0x35?2U:0U;\n}",
    "    return (format==0x34||format==0x32)?1U:format==0x35?2U:0U;\n}")
sub("nvn_textures.h", "            if(!extensions || !strstr(extensions,b.format==0x35?",
    "            if(b.format!=0x32 && (!extensions || !strstr(extensions,b.format==0x35?")
sub("nvn_textures.h", "\"GL_OES_packed_depth_stencil\":\"GL_OES_depth24\"))stop(\"NVN_DEPTH_BACKEND_REQUIRED\"",
    "\"GL_OES_packed_depth_stencil\":\"GL_OES_depth24\")))stop(\"NVN_DEPTH_BACKEND_REQUIRED\"")
sub("nvn_textures.h", "glRenderbufferStorage(GL_RENDERBUFFER,b.format==0x35?0x88f0:0x81a6,",
    "glRenderbufferStorage(GL_RENDERBUFFER,b.format==0x35?0x88f0:b.format==0x32?0x81a5:0x81a6,")

# 42. Criação de personagem (e25): sampler com recurso fora do básico (anisotropia/viés/lod) parava em
#     NVN_RENDER_SAMPLER_FEATURE_REQUIRED. No TL2: admitido e ignorado (filtro/wrap seguem), valores registrados 1x por
#     combinação (até 8) em TL2_SAMPLER_ADMIT.
sub("nvn_render.h",
    "    if(b->reduction||b->anisotropy!=1||b->lod_min>0||b->lod_max<1000||b->lod_bias!=0||b->lod_snap!=0)\n        stop(\"NVN_RENDER_SAMPLER_FEATURE_REQUIRED\",nvn_caller,s->id,20);\n",
    "    if(b->reduction||b->anisotropy!=1||b->lod_min>0||b->lod_max<1000||b->lod_bias!=0||b->lod_snap!=0) {\n"
    "        if(!TL2_SDK8)stop(\"NVN_RENDER_SAMPLER_FEATURE_REQUIRED\",nvn_caller,s->id,20);\n"
    "        static unsigned tl2_sampler_told;\n"
    "        if(tl2_sampler_told++<8)printf(\"TL2_SAMPLER_ADMIT id=%u reduction=%u aniso=%g lod-min=%g lod-max=%g bias=%g snap=%u\\n\",\n"
    "            (unsigned)s->id,(unsigned)b->reduction,(double)b->anisotropy,(double)b->lod_min,(double)b->lod_max,(double)b->lod_bias,(unsigned)b->lod_snap);\n"
    "    }\n")

# 2. Identidade do processo nos logs.
sub("loader.c", 'prctl(PR_SET_NAME,"terminator2d-nextos",0,0,0)', 'prctl(PR_SET_NAME,"tl2-nx",0,0,0)')
sub("loader.c", "terminator2d-nextos Terminator-2D-NO-FATE-base-v0 sdk=19.3.9", "tl2-nx \"TL2_TITLE\"")
print("patch_stage: ok")

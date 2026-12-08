#!/usr/bin/env python3
"""UnMetal (base: runtime do Gunbrella/Crypt Custodian): compila o runtime NextOS (adaptador 20XX) para aarch64 com Zig, no WSL.

Entrada: src/nextos (GPL3, sem edição), src/cc (cabeçalhos do Crypt Custodian), build/guest (gerado por prepare.py).
Saída: build/bin/unmetal-nx. As mudanças no runtime são substituições de texto conferidas (cada âncora tem de
existir o número de vezes esperado), aplicadas numa cópia em build/native.
"""
import shutil
import struct
import subprocess
import sys
from pathlib import Path

PORT = Path(__file__).resolve().parents[2]
SRC = PORT / "src"
NEXTOS = SRC / "nextos"
NATIVE_IN = NEXTOS / "native"
FW = NEXTOS / "framework"
AGG = SRC / "cc"
GUEST = PORT / "build" / "guest"
STAGE = PORT / "build" / "native"
LINK = PORT / "build" / "link"
SYSINC = PORT / "build" / "sysinc"
OUT = PORT / "build" / "bin" / "unmetal-nx"

HOME = Path.home()
TRIXIE = HOME / "nsmbw/sysroot-trixie-arm64"
SDL2_SO = HOME / "dArkOS_rg52mini/BSP/sdl2/libSDL2-2.0.so.0"

EGL_SYMS = ["eglBindAPI", "eglChooseConfig", "eglCreateContext", "eglCreatePbufferSurface", "eglCreateWindowSurface",
            "eglDestroyContext", "eglDestroySurface", "eglGetConfigAttrib", "eglGetConfigs", "eglGetCurrentContext",
            "eglGetCurrentDisplay", "eglGetCurrentSurface", "eglGetDisplay", "eglGetError", "eglGetProcAddress",
            "eglInitialize", "eglMakeCurrent", "eglQueryContext", "eglQuerySurface", "eglSwapBuffers", "eglTerminate",
            "eglWaitGL", "eglSwapInterval", "eglQueryString", "eglReleaseThread"]
GLES_SYMS = """glActiveTexture glAttachShader glBindAttribLocation glBindBuffer glBindFramebuffer glBindRenderbuffer
glBindTexture glBlendFunc glBlendFuncSeparate glBufferData glBufferSubData glCheckFramebufferStatus glClear glClearColor
glClearDepthf glClearStencil glColorMask glCompileShader glCompressedTexImage2D glCompressedTexSubImage2D glCreateProgram
glCreateShader glCullFace glDeleteBuffers glDeleteFramebuffers glDeleteProgram glDeleteRenderbuffers glDeleteShader
glDeleteTextures glDepthFunc glDepthMask glDepthRangef glDisable glDisableVertexAttribArray glDrawArrays glDrawElements
glEnable glEnableVertexAttribArray glFinish glFlush glFramebufferRenderbuffer glFramebufferTexture2D glFrontFace
glGenBuffers glGenFramebuffers glGenRenderbuffers glGenTextures glGenerateMipmap glGetActiveUniform glGetAttribLocation
glGetBooleanv glGetBufferParameteriv glGetError glGetIntegerv glGetProgramInfoLog glGetProgramiv glGetShaderInfoLog
glGetShaderiv glGetString glGetUniformLocation glIsBuffer glIsEnabled glIsProgram glIsShader glIsTexture glLinkProgram
glPixelStorei glReadPixels glRenderbufferStorage glScissor glShaderSource glStencilFunc glStencilMask glStencilOp
glTexImage2D glTexParameteri glTexSubImage2D glUniform1f glUniform1i glUniform2f glUniform2i glUniform3f glUniform3i
glUniform4f glUniform4i glUniformMatrix2fv glUniformMatrix3fv glUniformMatrix4fv glUseProgram glValidateProgram
glVertexAttribPointer glVertexAttrib4f glViewport""".split()

# (arquivo, âncora, substituição, vezes esperadas)
PATCHES = [
    ("xx_gles.h", '"subsdk1.text.seg"', "XX_GFX_TEXT_SEG", 2),
    ("xx_gles.h", '"subsdk0.text.seg"', "XX_SDK_TEXT_SEG", 1),
    ("xx_gles.h", '#include "xx_entries.h"', '#include "cc_shims.h"\n#include "xx_entries.h"', 1),
    ("xx_gles.h", "(36 subsdk1 GL/EGL + 6 subsdk0 nv:: direct veneers)", "(Crypt Custodian: opengl.nss EGL + nv::)", 1),
    # O GameMaker lê o audiogroup1.dat (321 MB) numa única leitura do RomFS; o runtime limitava a 64 MiB.
    ("filesystem.h", "size>(64ULL<<20) ||", "size>(1024ULL<<20) ||", 1),
    # R36S: CC_TEX_HALF=1 reduz 2x (caixa 2x2) as páginas de textura RGBA8 >= 1024x1024 na subida; o render de
    # 640x360 é metade de 720p, então a densidade na tela se mantém e a memória dessas páginas cai 4x.
    ("xx_gles.h", "static void shim_glTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset,\n",
     "static uint8_t cc_tex_half[XX_TEX_META_MAX];\n"
     "static unsigned long long cc_tex_half_n, cc_tex_half_sub, cc_tex_half_bad;\n"
     "static int cc_tex_half_on(void){static int v=-1;if(v<0){const char *e=getenv(\"CC_TEX_HALF\");v=(e&&atoi(e)>0);}return v;}\n"
     "static void cc_half_rgba(const uint8_t *s,uint8_t *d,int w,int h,int stride){for(int y=0;y<h/2;y++){const uint8_t *a=s+(size_t)(2*y)*stride,*b=a+stride;"
     "uint8_t *o=d+(size_t)y*(w/2)*4;for(int x=0;x<w/2;x++,a+=8,b+=8,o+=4)for(int c=0;c<4;c++)o[c]=(uint8_t)((a[c]+a[4+c]+b[c]+b[4+c]+2)>>2);}}\n"
     "static void shim_glTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset,\n", 1),
    ("xx_gles.h", "    uint64_t pt0 = xx_gl.prof ? xx_now_ns() : 0;\n    xx_glTexSubImage2D_impl(target, level, xoffset, yoffset, width, height, format, type, pixels);\n",
     "    uint64_t pt0 = xx_gl.prof ? xx_now_ns() : 0;\n"
     "    if (target == GL_TEXTURE_2D && level == 0 && xx_bound_tex2d < XX_TEX_META_MAX && cc_tex_half[xx_bound_tex2d]) {\n"
     "        size_t av = 0; const uint8_t *sp = pixels ? (const uint8_t *)xx_resolve_unpack_ptr(pixels, &av) : NULL;\n"
     "        if (sp && format == GL_RGBA && type == GL_UNSIGNED_BYTE && !((xoffset|yoffset|width|height)&1)) {\n"
     "            uint8_t *t = xx_get_scratch((size_t)width * height); if (!t) return;\n"
     "            cc_half_rgba(sp, t, width, height, width * 4); cc_tex_half_sub++;\n"
     "            glTexSubImage2D(target, 0, xoffset/2, yoffset/2, width/2, height/2, GL_RGBA, GL_UNSIGNED_BYTE, t);\n"
     "        } else if (cc_tex_half_bad++ < 8) printf(\"CC_TEX_HALF_SUB_SKIP id=%u %d,%d %dx%d fmt=0x%x\\n\", xx_bound_tex2d, xoffset, yoffset, width, height, format);\n"
     "        return;\n    }\n"
     "    xx_glTexSubImage2D_impl(target, level, xoffset, yoffset, width, height, format, type, pixels);\n", 1),
    ("xx_gles.h", "    GLenum use_fmt = (format == GL_RED && xx_gl.es_major < 3) ? GL_LUMINANCE : format;\n",
     "    if (target == GL_TEXTURE_2D && level == 0 && xx_bound_tex2d < XX_TEX_META_MAX) cc_tex_half[xx_bound_tex2d] = 0;\n"
     "    if (cc_tex_half_on() && target == GL_TEXTURE_2D && level == 0 && format == GL_RGBA && type == GL_UNSIGNED_BYTE &&\n"
     "        width >= 1024 && height >= 1024 && !((width|height)&1) && xx_bound_tex2d < XX_TEX_META_MAX) {\n"
     "        uint8_t *t = xx_get_scratch((size_t)width * height); if (!t) return;\n"
     "        cc_half_rgba(src, t, width, height, width * 4); cc_tex_half[xx_bound_tex2d] = 1;\n"
     "        if (cc_tex_half_n++ < 4) printf(\"CC_TEX_HALF id=%u %dx%d -> %dx%d\\n\", xx_bound_tex2d, width, height, width/2, height/2);\n"
     "        glTexImage2D(target, 0, (GLint)real_ifmt, width/2, height/2, 0, GL_RGBA, GL_UNSIGNED_BYTE, t);\n"
     "        return;\n    }\n"
     "    GLenum use_fmt = (format == GL_RED && xx_gl.es_major < 3) ? GL_LUMINANCE : format;\n", 1),
    # R36S (895 MB): leitura grande (audiogroup1.dat) vira mapeamento privado do romfs.section sobre o miolo alinhado
    # do buffer: páginas limpas, recuperáveis pelo kernel, em vez de ~320 MB anônimos. CC_ROMFS_MMAP=0 desliga.
    ("filesystem.h", "        while(done<size) {\n            ssize_t got=pread(romfs_fd,dest+done,size-done,ROMFS_OFFSET+offset+done);",
     "        {const char *cce=getenv(\"CC_ROMFS_MMAP\");uint64_t fo=ROMFS_OFFSET+offset;uintptr_t d0=(uintptr_t)dest;\n"
     "         if(size>=(8ULL<<20)&&(!cce||strcmp(cce,\"0\"))){uintptr_t a=(d0+PAGE-1)&~(uintptr_t)(PAGE-1);uint64_t head=a-d0;\n"
     "          uint64_t body=(size-head)&~(uint64_t)(PAGE-1);int ok=((fo+head)%PAGE)==0&&body>0;void *p=MAP_FAILED;\n"
     "          if(ok)p=mmap((void *)a,body,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_FIXED,romfs_fd,(off_t)(fo+head));\n"
     "          printf(\"CC_ROMFS_MMAP size=0x%llx dest=0x%llx fo=0x%llx head=0x%llx body=0x%llx cong=%d mapped=%d\\n\",(unsigned long long)size,\n"
     "                 (unsigned long long)d0,(unsigned long long)fo,(unsigned long long)head,(unsigned long long)body,ok,p==(void *)a);\n"
     "          if(p==(void *)a){uint64_t segs[2][2]={{0,head},{head+body,size-head-body}};\n"
     "           for(int si=0;si<2;si++){uint64_t o=segs[si][0],n=segs[si][1],k=0;while(k<n){ssize_t g=pread(romfs_fd,dest+o+k,n-k,fo+o+k);\n"
     "            if(g<0&&errno==EINTR)continue;if(g<=0)stop(\"ROMFS_READ_FAILED\",pc,offset+o+k,21);k+=(uint64_t)g;}}\n"
     "           done=size;}}}\n"
     "        while(done<size) {\n            ssize_t got=pread(romfs_fd,dest+done,size-done,ROMFS_OFFSET+offset+done);", 1),
    # AudioOutBuffer do GameMaker: next = ponteiro da lista do próprio SDK e data_offset sem inicializar; o servidor do
    # Switch ignora os dois (o yuzu também). Zerados antes da checagem.
    ("audout.h", "memcpy(values,(void *)(uintptr_t)req->inputs[0].address,40);",
     "memcpy(values,(void *)(uintptr_t)req->inputs[0].address,40);"
     "{static unsigned cc_n;if(cc_n<2&&(values[0]||values[4])){cc_n++;printf(\"CC_AUDOUT_IGNORE next=0x%llx off=0x%llx\\n\",(unsigned long long)values[0],(unsigned long long)values[4]);}}"
     "values[0]=0;values[4]=0;", 1),
    # Câmera IR (irs): endpoint próprio em cc_ipc.h (memória compartilhada vazia, sem câmera conectada).
    ("ipc.h", '    if(!memcmp(name,"ssl\\0\\0\\0\\0\\0",8))found=EP_AW_STUB;\n',
     '    if(!memcmp(name,"ssl\\0\\0\\0\\0\\0",8))found=EP_AW_STUB;\n'
     '    if(!memcmp(name,"irs\\0\\0\\0\\0\\0",8))found=EP_CC_IRS;\n', 1),
    # Diagnóstico: valores do AudioOutBuffer recusado.
    ("audout.h", '!accessible(values[1]+values[4],values[3],PROT_READ))stop("AUDOUT_PCM_RANGE",pc,values[3],24);',
     '!accessible(values[1]+values[4],values[3],PROT_READ)){printf("CC_AUDOUT_BUFFER next=0x%llx ptr=0x%llx size=0x%llx data=0x%llx off=0x%llx acc=%d\\n",'
     '(unsigned long long)values[0],(unsigned long long)values[1],(unsigned long long)values[2],(unsigned long long)values[3],(unsigned long long)values[4],'
     'values[1]?accessible(values[1]+values[4],values[3],PROT_READ):-1);stop("AUDOUT_PCM_RANGE",pc,values[3],24);}', 1),
    # Normalizador de shaders do 20XX: as linhas #extension são copiadas para o topo e continuam (em branco) no corpo,
    # mas o malloc não as conta -> estouro de heap ("malloc(): invalid size") com os shaders do GameMaker.
    ("xx_gles.h", "char *out = (char *)malloc(ver_len + pos + prec_len + modern_len + fscale_len + 4);",
     "char *out = (char *)malloc(ver_len + 2 * pos + prec_len + modern_len + fscale_len + 4);", 1),
    ("loader.c", 'prctl(PR_SET_NAME,"20xx-nx",0,0,0)', 'prctl(PR_SET_NAME,"unmetal-nx",0,0,0)', 1),
    ("loader.c", "START native-aarch64 20xx-nx 20XX-Switch-base-v0", "START native-aarch64 unmetal-nx UnMetal-Switch-1.2.0", 1),
    # A .bss do main tem 504 MiB e o SDK a zera com memset: zero preguiçoso (madvise) também no main.data.seg,
    # que é anônimo privado (t2_image_file_map só mapeia arquivo nos segmentos só-leitura).
    ("megaman_memory.h", "        if (r.state != 5U) return 0;\n",
     '        if (r.state != 5U && !(r.state == 4U && !strcmp(r.name, "main.data.seg"))) return 0;\n', 1),
    ("megaman_memory.h", 'if (strcmp(r.name, "main_heap") != 0 && strcmp(r.name, "alias_physical") != 0) return 0;',
     'if (strcmp(r.name, "main_heap") != 0 && strcmp(r.name, "alias_physical") != 0 && strcmp(r.name, "main.data.seg") != 0) return 0;', 1),
    # audren REV5 (SDK do Aggelos, 2019): layouts da REV4 + RendererInfo (elapsed frame count, 16 bytes) da REV5+.
    ("audren.h", "static unsigned aud_revision_supported(uint32_t revision) {return revision==AUD_REV4 ||",
     "#define AUD_REV5 0x35564552U\nstatic unsigned aud_revision_supported(uint32_t revision) {return revision==AUD_REV4 || revision==AUD_REV5 ||", 1),
    ("audren.h", "unsigned renderer_info=aud_rev6_plus(r->p.revision)?16:0;",
     "unsigned renderer_info=(aud_rev6_plus(r->p.revision) || r->p.revision==AUD_REV5)?16:0;", 1),
    # audren REV11 (UnMetal 1.2.0): mesmos layouts da REV12 (mix dirty-only, wave buffer v2, EffectInfo v2, saída de
    # performance 176). A REV12 só acrescenta estatística de compressor e reset de volume do splitter (UnMetal: 0/0).
    ("audren.h", "static unsigned aud_revision_supported(uint32_t revision) {return revision==AUD_REV4 ||",
     "#define AUD_REV11 0x3b564552U\nstatic unsigned aud_revision_supported(uint32_t revision) {return revision==AUD_REV11 || revision==AUD_REV4 ||", 1),
    ("audren.h", "static unsigned aud_rev6_plus(uint32_t revision) {return revision==AUD_REV6 ||",
     "static unsigned aud_rev6_plus(uint32_t revision) {return revision==AUD_REV11 || revision==AUD_REV6 ||", 1),
    ("audren.h", "r->p.revision==AUD_REV12", "(r->p.revision==AUD_REV12 || r->p.revision==AUD_REV11)", 3),
    ("audren_voice.h", "r->p.revision==AUD_REV12", "(r->p.revision==AUD_REV12 || r->p.revision==AUD_REV11)", 2),
    # Captura GL: erro GL antigo do jogo ainda na fila fazia o glGetError descartar a captura sem aviso.
    ("xx_gles.h", "    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);\n    GLenum error = glGetError();\n",
     "    for (int e = 0; e < 16 && glGetError() != GL_NO_ERROR; ++e) {}\n"
     "    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);\n    GLenum error = glGetError();\n"
     "    if (error != GL_NO_ERROR) printf(\"XX_CAPTURE_FAIL error=0x%x\\n\", error);\n", 1),
    # IApplicationFunctions 67 SetGamePlayRecordingState (u32 0/1): sem gravação no host, só aceita.
    ("ipc.h", "    if(endpoint==EP_APP_FUNCTIONS && req.command==130) {\n",
     "    if(endpoint==EP_APP_FUNCTIONS && req.command==67) {\n"
     "        if(req.data_size<4 || read32(req.data)>1)stop(\"INVALID_RECORDING_STATE\",pc,req.data_size,24);\n"
     "        ipc_reply(buffer,req.token,0,NULL,0,0,req.domain);return;\n    }\n"
     "    if(endpoint==EP_APP_FUNCTIONS && req.command==130) {\n", 1),
    # O Clickteam toca PCM16 (format 2, estéreo); o caminho PCM do runtime não depende da revisão.
    ("audren_voice.h", "unsigned pcm=aud_rev6_plus(r->p.revision)&&next->format==2;",
     "unsigned pcm=(aud_rev6_plus(r->p.revision) || r->p.revision==AUD_REV5)&&next->format==2;", 1),
    # Quem zera a .bss dos módulos é o memset do rtld (pelo MOD0): ele também entra no trap de zero preguiçoso.
    ("megaman_memory.h", "    if (pc == megaman_memory_sdk_entry && opcode == LC2_MEMORY_MEMSET_OPCODE) return 1;\n",
     "    if (pc == megaman_memory_sdk_entry && opcode == LC2_MEMORY_MEMSET_OPCODE) return 1;\n"
     "    if (LC2_MEMORY_RTLD_MEMSET_OFFSET && pc == LC2_RTLD_BASE + LC2_MEMORY_RTLD_MEMSET_OFFSET && opcode == LC2_MEMORY_MEMSET_OPCODE) return 1;\n", 1),
    # PCM16 não usa o contexto ADPCM do wave buffer; o Aggelos manda lixo (context=1, size=0) nesse campo.
    ("audren_voice.h", "w->loop>1||w->eos>1||(pcm?(w->context||w->context_size):", "w->loop>1||w->eos>1||(pcm?0:", 1),
    ("audren_voice.h", "        if(w->context)aud_pool_pointer(r,w->context,w->context_size,pc);\n",
     "        if(w->context && !pcm)aud_pool_pointer(r,w->context,w->context_size,pc);\n", 1),
    # Troca de sala: o Clickteam para vozes com wave buffers ainda na fila. O servidor do Switch descarta a fila
    # (mesma lógica do bloco ANIMAL_WELL_SHADERS acima); o runtime parava o jogo (AUDREN_STOP_PENDING_WAVES_REQUIRED).
    ("audren_voice.h", '#else\n        stop("AUDREN_STOP_PENDING_WAVES_REQUIRED",pc,index,20);\n#endif\n',
     "#else\n"
     "        for(unsigned k=0;k<4;k++)if(v->valid_mask&(1U<<k)){v->valid_mask&=~(1U<<k);v->head=(v->head+1)%4;v->consumed++;}\n"
     "        v->played=0;v->active=0;v->exhausted=0;v->resample_active=0;v->position=0;\n"
     "        memset(v->history,0,sizeof(v->history));memset(v->loop_history,0,sizeof(v->loop_history));v->pool_usage_dirty=1;\n"
     "        { static unsigned agg_logged;if(agg_logged<8){agg_logged++;printf(\"AGG_AUDIO_STOP_FLUSH voice=%u consumed=%u\\n\",index,v->consumed);} }\n"
     "#endif\n", 1),
    ("loader.c", "    xx_install_hooks(images, sizeof(images) / sizeof(images[0]));\n",
     "    xx_install_hooks(images, sizeof(images) / sizeof(images[0]));\n    agg_after_hooks();\n", 1),
    # Diagnóstico de ritmo (AGG_WAIT_STATS=1): esperas da thread principal e timeouts pedidos.
    ("loader.c", "    if(svc==0x18) {\n        emit_svc(&b,svc);uint32_t index=0;\n",
     "    if((svc==0x18||svc==0x1c||svc==0xb) && guest_thread_index==0) {\n"
     "        static int on=-1;if(on<0){const char *e=getenv(\"AGG_WAIT_STATS\");on=e&&e[0]=='1';}\n"
     "        if(on){static uint64_t n[3],sum[3],t0;static int64_t mx[3];int k=svc==0xb?0:svc==0x18?1:2;\n"
     "            int64_t to=svc==0xb?(int64_t)r[0]:(int64_t)r[3];n[k]++;if(to>0){sum[k]+=(uint64_t)to;if(to>mx[k])mx[k]=to;}\n"
     "            struct timespec q;clock_gettime(CLOCK_MONOTONIC,&q);uint64_t now=(uint64_t)q.tv_sec*1000000000ULL+q.tv_nsec;\n"
     "            if(!t0)t0=now;if(now-t0>2000000000ULL){printf(\"AGG_WAITS sleep=%llu/%lluus/max%lld wait=%llu/%lluus/max%lld key=%llu/%lluus/max%lld\\n\",\n"
     "              (unsigned long long)n[0],(unsigned long long)(n[0]?sum[0]/n[0]/1000:0),(long long)mx[0]/1000,\n"
     "              (unsigned long long)n[1],(unsigned long long)(n[1]?sum[1]/n[1]/1000:0),(long long)mx[1]/1000,\n"
     "              (unsigned long long)n[2],(unsigned long long)(n[2]?sum[2]/n[2]/1000:0),(long long)mx[2]/1000);\n"
     "              memset(n,0,sizeof n);memset(sum,0,sizeof sum);memset(mx,0,sizeof mx);t0=now;}}\n"
     "    }\n"
     "    if(svc==0x18) {\n        emit_svc(&b,svc);uint32_t index=0;\n", 1),
    # PopLaunchParameter(kind=1, UserChannel): o GameMaker pede antes do kind=2; sem dados = 0x480 (ResultNoDataInChannel; 0x680 faz o SDK abortar).
    ("account.h", '        if(req->data_size<4 || read32(req->data)!=2)stop("UNSUPPORTED_LAUNCH_PARAMETER_KIND"',
     '        if(req->data_size>=4 && read32(req->data)==1){printf("CC_LAUNCH_PARAMETER kind=1 empty\\n");ipc_reply(buffer,req->token,0x480,NULL,0,0,req->domain);return 1;}\n'
     '        if(req->data_size<4 || read32(req->data)!=2)stop("UNSUPPORTED_LAUNCH_PARAMETER_KIND"', 1),
    # Áudio: o GameMaker mantém só 2 buffers de 800 amostras (33 ms) no audout e só refaz um quando o anterior é
    # tocado; qualquer atraso > ~16 ms da thread de áudio vira silêncio (underrun ~4%, estalos). O PCM já é copiado
    # para memória própria no append, então devolvemos o buffer assim que ele foi para o anel do host, até
    # CC_AUDIO_LEAD amostras adiantadas (padrão 3200 = 67 ms; 0 = comportamento original).
    ("audout_queue.h", "static unsigned aout_released(const struct aout_queue *q) {\n",
     "static uint64_t cc_aout_lead(void) {\n"
     "    static int64_t v=-1;if(v<0){const char *e=getenv(\"CC_AUDIO_LEAD\");v=e?strtoll(e,NULL,10):3200;if(v<0)v=0;if(v>6000)v=6000;\n"
     "        printf(\"CC_AUDIO_LEAD frames=%lld\\n\",(long long)v);}\n"
     "    return (uint64_t)v;\n}\n"
     "static unsigned aout_released(const struct aout_queue *q) {\n", 1),
    ("audout_queue.h", "    while(count<q->count && q->buffers[(q->head+count)%AOUT_SLOTS].end<=q->consumed)count++;\n",
     "    while(count<q->count && q->buffers[(q->head+count)%AOUT_SLOTS].end<=q->consumed+cc_aout_lead() &&\n"
     "          q->buffers[(q->head+count)%AOUT_SLOTS].sent==q->buffers[(q->head+count)%AOUT_SLOTS].bytes)count++;\n", 1),
    # Vibração: o GameMaker manda SendVibrationValue(0) várias vezes por quadro e cada pedido esperava uma volta da
    # thread do SDL (95% do tempo bloqueado da thread principal, ~13 fps). Valor igual ao último aplicado (zero, ou
    # o mesmo ainda com mais de 1 s de validade) responde na hora; valor novo continua indo ao motor.
    ("input_host.h", "    memcpy(hid_host.rumble_values,hid_host.vibration,sizeof(hid_host.rumble_values));\n",
     "    { static uint32_t cc_last=0xffffffffU;static uint64_t cc_skip;uint32_t cc_cur=((uint32_t)hid_host.rumble_low<<16)|hid_host.rumble_high;\n"
     "      if(cc_cur==cc_last && (!cc_cur || hid_now_ms()+1000<hid_host.rumble_until)){\n"
     "          memcpy(hid_host.vibration_actual,hid_host.vibration,sizeof(hid_host.vibration_actual));\n"
     "          cc_skip++;if(!(cc_skip&(cc_skip-1)))printf(\"CC_RUMBLE_DEDUP skipped=%llu value=0x%08x\\n\",(unsigned long long)cc_skip,cc_cur);return;}\n"
     "      cc_last=cc_cur; }\n"
     "    memcpy(hid_host.rumble_values,hid_host.vibration,sizeof(hid_host.rumble_values));\n", 1),
    # Núcleos: a thread principal fica presa no CPU0 e as outras threads do jogo (máscara do Switch 0–2) disputam o
    # mesmo núcleo (perf sched: preempção no meio do código do jogo); o CPU3 fica ocioso. Fora a principal, as threads
    # do jogo vão para {máscara sem o 0} + CPU3. CC_CPU0_EXCLUSIVE=0 volta ao original.
    ("threading.h", "        int rc=pthread_setaffinity_np(t->native,sizeof(set),&set);if(rc)stop(\"HOST_THREAD_AFFINITY_FAILED\",pc,rc,21);\n",
     "        {static int cc_on=-1;if(cc_on<0){const char *o=getenv(\"CC_CPU0_EXCLUSIVE\");cc_on=!(o&&!strcmp(o,\"0\"));printf(\"CC_CPU0_EXCLUSIVE enabled=%d\\n\",cc_on);}\n"
     "         if(cc_on&&t!=&threads[0]){CPU_CLR(0,&set);CPU_SET(3,&set);}}\n"
     "        int rc=pthread_setaffinity_np(t->native,sizeof(set),&set);if(rc)stop(\"HOST_THREAD_AFFINITY_FAILED\",pc,rc,21);\n", 1),
    # Diagnóstico de ritmo: frequência do relógio de vsync simulado (CC_VSYNC_HZ, padrão 60).
    ("display.h", "    struct timespec now;clock_gettime(CLOCK_MONOTONIC,&now);\n    uint64_t tick=((uint64_t)now.tv_sec*1000000000ULL+now.tv_nsec)*60/1000000000ULL;\n",
     "    struct timespec now;clock_gettime(CLOCK_MONOTONIC,&now);\n"
     "    uint64_t HZ=60;{const char *o=getenv(\"CC_VSYNC_HZ\");if(o&&atoi(o)>=30&&atoi(o)<=240)HZ=(uint64_t)atoi(o);printf(\"CC_VSYNC_HZ hz=%llu\\n\",(unsigned long long)HZ);}\n"
     "    uint64_t tick=((uint64_t)now.tv_sec*1000000000ULL+now.tv_nsec)*HZ/1000000000ULL;\n", 1),
    ("display.h", "        uint64_t ns=(++tick*1000000000ULL+59)/60;\n", "        uint64_t ns=(++tick*1000000000ULL+HZ-1)/HZ;\n", 1),
    ("display.h", "        uint64_t current=((uint64_t)now.tv_sec*1000000000ULL+now.tv_nsec)*60/1000000000ULL;\n",
     "        uint64_t current=((uint64_t)now.tv_sec*1000000000ULL+now.tv_nsec)*HZ/1000000000ULL;\n", 1),
    # Diagnóstico de ritmo (CC_WAIT_TRACE=1): quem cria cada evento (endereço de retorno no host, relativo a
    # session_new) e quanto tempo a thread principal fica parada em cada handle a cada 2 s.
    ("ipc.h", "    handles[index]=(struct session){.endpoint=endpoint,.open=1,.references=1};\n    return 0x400+index+(handle_generations[index]<<11);\n}\n",
     "    handles[index]=(struct session){.endpoint=endpoint,.open=1,.references=1};\n"
     "    {static int cc_tr=-1;if(cc_tr<0){const char *o=getenv(\"CC_WAIT_TRACE\");cc_tr=o&&o[0]=='1';}\n"
     "     if(cc_tr&&endpoint==EP_EVENT)printf(\"CC_EVENT_NEW h=0x%x ra=+0x%lx ra2=+0x%lx gpc=0x%llx\\n\",0x400+index+(handle_generations[index]<<11),\n"
     "        (long)((uintptr_t)__builtin_return_address(0)-(uintptr_t)&session_new),(long)((uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0))-(uintptr_t)&session_new),(unsigned long long)pc);}\n"
     "    return 0x400+index+(handle_generations[index]<<11);\n}\n", 1),
    ("loader.c", "        r[0]=wait_synchronization(r[1],(int32_t)r[2],(int64_t)r[3],&index,pc);\n",
     "        static int cc_tr=-1;if(cc_tr<0){const char *o=getenv(\"CC_WAIT_TRACE\");cc_tr=o&&o[0]=='1';}\n"
     "        if(cc_tr&&guest_thread_index==0){\n"
     "            static uint32_t hh[8];static uint64_t ns[8],cnt[8],t0;uint32_t h0=(int32_t)r[2]>0?*(uint32_t *)(uintptr_t)r[1]:0;\n"
     "            struct timespec a,z;clock_gettime(CLOCK_MONOTONIC,&a);\n"
     "            r[0]=wait_synchronization(r[1],(int32_t)r[2],(int64_t)r[3],&index,pc);\n"
     "            clock_gettime(CLOCK_MONOTONIC,&z);uint64_t d=(uint64_t)(z.tv_sec-a.tv_sec)*1000000000ULL+(uint64_t)(z.tv_nsec-a.tv_nsec);\n"
     "            unsigned k=0;while(k<8&&hh[k]&&hh[k]!=h0)k++;if(k<8){hh[k]=h0;ns[k]+=d;cnt[k]++;}\n"
     "            uint64_t now=(uint64_t)z.tv_sec*1000000000ULL+z.tv_nsec;if(!t0)t0=now;\n"
     "            if(now-t0>2000000000ULL){for(k=0;k<8&&hh[k];k++)printf(\"CC_WAIT h=0x%x n=%llu ms=%llu count=%d\\n\",hh[k],(unsigned long long)cnt[k],(unsigned long long)(ns[k]/1000000),(int)(int32_t)r[2]);\n"
     "                memset(hh,0,sizeof hh);memset(ns,0,sizeof ns);memset(cnt,0,sizeof cnt);t0=now;}\n"
     "        } else\n"
     "        r[0]=wait_synchronization(r[1],(int32_t)r[2],(int64_t)r[3],&index,pc);\n", 1),
    # Thread principal presa no CPU0: as threads do driver Mali nascem dela e herdam o CPU0, e ela é preemptada
    # ~480 vezes/s em estado pronto (perf sched: 2873 R × 441 S em 6 s). CC_MAIN_ANYCPU (padrão 1) a deixa nos 4
    # núcleos, no início e quando o jogo muda a máscara dela.
    ("loader.c", "    cpu_set_t affinity;CPU_ZERO(&affinity);CPU_SET(0,&affinity);\n    if(sched_setaffinity(0,",
     "    cpu_set_t affinity;CPU_ZERO(&affinity);CPU_SET(0,&affinity);\n"
     "    {const char *o=getenv(\"CC_MAIN_ANYCPU\");if(!(o&&!strcmp(o,\"0\"))){for(int c=1;c<4;c++)CPU_SET(c,&affinity);printf(\"CC_MAIN_ANYCPU enabled=1\\n\");}}\n"
     "    if(sched_setaffinity(0,", 1),
    ("threading.h", "         if(cc_on&&t!=&threads[0]){CPU_CLR(0,&set);CPU_SET(3,&set);}}\n",
     "         if(cc_on&&t!=&threads[0]){CPU_CLR(0,&set);CPU_SET(3,&set);}\n"
     "         {const char *o=getenv(\"CC_MAIN_ANYCPU\");if(t==&threads[0]&&!(o&&!strcmp(o,\"0\")))for(int c=0;c<4;c++)CPU_SET(c,&set);}}\n", 1),
    # Diagnóstico de disputa (CC_SVC_STATS=1): SVCs por thread do guest e despertares de kernel_wait (cada SVC
    # termina com broadcast na condvar global kernel_changed, que acorda todos os waiters). Impresso a cada 2 s
    # pela thread principal, com kernel_mutex já preso.
    ("loader.c", "    if(svc<256)svc_counts[svc]++;\n",
     "    if(svc<256)svc_counts[svc]++;\n"
     "    {static int cc_on=-1;if(cc_on<0){const char *o=getenv(\"CC_SVC_STATS\");cc_on=o&&o[0]=='1';}\n"
     "     if(cc_on&&guest_thread_index<16){cc_svc_t[guest_thread_index][svc<64?svc:63]++;\n"
     "      if(!guest_thread_index){static uint64_t t0;struct timespec z;clock_gettime(CLOCK_MONOTONIC,&z);uint64_t now=(uint64_t)z.tv_sec*1000000000ULL+z.tv_nsec;\n"
     "       if(!t0)t0=now;if(now-t0>2000000000ULL){t0=now;\n"
     "        for(unsigned t=0;t<16&&t<nthreads;t++){char l[600];int n=snprintf(l,sizeof l,\"CC_SVC_STATS t=%u tid=%llu prio=%d wakes=%u\",t,(unsigned long long)threads[t].host_tid,threads[t].priority,cc_wakes[t]);\n"
     "         for(unsigned s=0;s<64;s++)if(cc_svc_t[t][s]&&n<560)n+=snprintf(l+n,sizeof l-n,\" %02x:%u\",s,cc_svc_t[t][s]);\n"
     "         printf(\"%s hold_ms=%llu holdmax_us=%llu lockwait_ms=%llu sleep_pos=%u sleep_zero=%u\\n\",l,(unsigned long long)(cc_hold[t]/1000000),(unsigned long long)(cc_hold_max[t]/1000),\n"
     "           (unsigned long long)(cc_lockwait[t]/1000000),cc_sleep_pos[t],cc_sleep_zero[t]);cc_hold[t]=cc_hold_max[t]=cc_lockwait[t]=0;cc_sleep_pos[t]=cc_sleep_zero[t]=0;\n"
     "         cc_wakes[t]=0;memset(cc_svc_t[t],0,sizeof cc_svc_t[t]);}}}}}\n", 1),
    ("threading.h", "static int kernel_wait(int64_t timeout,const struct timespec *deadline) {\n",
     "static unsigned cc_svc_t[16][64],cc_wakes[16];\n"
     "static int kernel_wait(int64_t timeout,const struct timespec *deadline) {\n"
     "    if(guest_thread_index<16)cc_wakes[guest_thread_index]++;\n", 1),
    # SleepThread (SVC 0xb) não muda objeto do kernel, mas saía com broadcast em kernel_changed: duas threads do jogo
    # fazem ~3.700 sleeps/s e cada um acordava todos os waiters (t1 acordava 5.600×/s sem progresso), que voltavam a
    # disputar kernel_mutex com a principal. CC_SLEEP_NOBCAST=0 volta ao original.
    ("loader.c", "static void signal_dispatch(int sig,siginfo_t *info,void *opaque) {\n",
     "static _Thread_local unsigned cc_skip_bcast;\n"
     "static int cc_st_on=-1;static _Thread_local uint64_t cc_t_a,cc_t_b,cc_slept;\n"
     "static uint64_t cc_hold[16],cc_hold_max[16],cc_lockwait[16];static unsigned cc_sleep_pos[16],cc_sleep_zero[16];\n"
     "static uint64_t cc_now(void){struct timespec z;clock_gettime(CLOCK_MONOTONIC,&z);return (uint64_t)z.tv_sec*1000000000ULL+z.tv_nsec;}\n"
     "static int cc_sleep_nobcast(void){static int v=-1;if(v<0){const char *o=getenv(\"CC_SLEEP_NOBCAST\");v=!(o&&!strcmp(o,\"0\"));printf(\"CC_SLEEP_NOBCAST enabled=%d\\n\",v);}return v;}\n"
     "static void signal_dispatch(int sig,siginfo_t *info,void *opaque) {\n", 1),
    ("loader.c", "        pthread_mutex_lock(&kernel_mutex);ctx->uc_mcontext.pc+=4;return;\n",
     "        pthread_mutex_lock(&kernel_mutex);ctx->uc_mcontext.pc+=4;if(cc_sleep_nobcast())cc_skip_bcast=1;return;\n", 1),
    ("loader.c", "    thread->kernel_context=previous_kernel;\n    pthread_cond_broadcast(&kernel_changed);pthread_mutex_unlock(&kernel_mutex);\n",
     "    thread->kernel_context=previous_kernel;\n    if(cc_skip_bcast)cc_skip_bcast=0;else pthread_cond_broadcast(&kernel_changed);\n"
     "    if(cc_st_on&&guest_thread_index<16){uint64_t z=cc_now(),h=z-cc_t_b;h=h>cc_slept?h-cc_slept:0;cc_hold[guest_thread_index]+=h;\n"
     "        if(h>cc_hold_max[guest_thread_index])cc_hold_max[guest_thread_index]=h;cc_lockwait[guest_thread_index]+=cc_t_b-cc_t_a;}\n"
     "    pthread_mutex_unlock(&kernel_mutex);\n", 1),
    # Gunbrella: applet Controller Support versão 8 (common+8); argumento 0x430 e resultado de 12 bytes iguais aos da 7.
    ("zero_controller_applet.h", "read32(common+8)!=7) ||", "read32(common+8)!=7&&read32(common+8)!=8) ||", 1),
    # tempos para CC_SVC_STATS: espera para pegar kernel_mutex e tempo segurando (sem o sleep da 0xb)
    ("loader.c", "    pthread_mutex_lock(&kernel_mutex);guest_profile_locked(&profile);\n",
     "    if(cc_st_on<0){const char *o=getenv(\"CC_SVC_STATS\");cc_st_on=o&&o[0]=='1';}\n"
     "    if(cc_st_on){cc_slept=0;cc_t_a=cc_now();}\n"
     "    pthread_mutex_lock(&kernel_mutex);guest_profile_locked(&profile);\n"
     "    if(cc_st_on)cc_t_b=cc_now();\n", 1),
    ("loader.c", "        emit_svc(&b,svc);int64_t ns=(int64_t)r[0];pthread_mutex_unlock(&kernel_mutex);\n",
     "        emit_svc(&b,svc);int64_t ns=(int64_t)r[0];uint64_t cc_s0=cc_st_on>0?cc_now():0;\n"
     "        if(cc_st_on>0&&guest_thread_index<16){if(ns>0)cc_sleep_pos[guest_thread_index]++;else cc_sleep_zero[guest_thread_index]++;}\n"
     "        pthread_mutex_unlock(&kernel_mutex);\n", 1),
    ("loader.c", "        pthread_mutex_lock(&kernel_mutex);ctx->uc_mcontext.pc+=4;if(cc_sleep_nobcast())cc_skip_bcast=1;return;\n",
     "        pthread_mutex_lock(&kernel_mutex);if(cc_st_on>0)cc_slept=cc_now()-cc_s0;ctx->uc_mcontext.pc+=4;if(cc_sleep_nobcast())cc_skip_bcast=1;return;\n", 1),
    # Resolução de render dinâmica: sem XX_RENDER_W/H (ou com "auto"), o FBO do jogo é a maior área 16:9 que cabe no
    # painel real, até 1280x720 (o jogo continua vendo 1280x720). XX_RENDER_SCALE (0.5–1.0) reduz mais, se o usuário
    # quiser fps. Motivo: o swap do Mali espera a GPU; 1280x720 num painel de 1024 só gastava GPU (29 → 37,5 fps).
    ("xx_gles.h", "static void xx_detect_render_config(void) {\n",
     "static int cc_render_auto = 1;\n"
     "static void cc_render_from_panel(void) {\n"
     "    if (!cc_render_auto || xx_gl.panel_w <= 0 || xx_gl.panel_h <= 0) return;\n"
     "    double s = (double)xx_gl.panel_w / 1280.0, sh = (double)xx_gl.panel_h / 720.0;\n"
     "    if (sh < s) s = sh;\n"
     "    if (s > 1.0) s = 1.0;\n"
     "    const char *sc = getenv(\"XX_RENDER_SCALE\");\n"
     "    if (sc) { double f = atof(sc); if (f >= 0.5 && f <= 1.0) s *= f; }\n"
     "    int w = ((int)(1280.0 * s + 0.5)) & ~1, h = ((int)(720.0 * s + 0.5)) & ~1;\n"
     "    if (w < 320) { w = 320; h = 180; }\n"
     "    xx_gl.game_w = w; xx_gl.game_h = h;\n"
     "    printf(\"CC_RENDER_AUTO panel=%dx%d render=%dx%d scale=%s\\n\", xx_gl.panel_w, xx_gl.panel_h, w, h, sc ? sc : \"1\");\n"
     "}\n"
     "static void xx_detect_render_config(void) {\n", 1),
    ("xx_gles.h", "    if (rw && atoi(rw) >= 320 && atoi(rw) <= 2560) xx_gl.game_w = atoi(rw);\n    if (rh && atoi(rh) >= 240 && atoi(rh) <= 1440) xx_gl.game_h = atoi(rh);\n",
     "    if (rw && atoi(rw) >= 320 && atoi(rw) <= 2560 && rh && atoi(rh) >= 180 && atoi(rh) <= 1440) {\n"
     "        xx_gl.game_w = atoi(rw); xx_gl.game_h = atoi(rh); cc_render_auto = 0; }\n", 1),
    ("xx_gles.h", "                    SDL_ShowCursor(SDL_DISABLE);\n                    const char *vsync = getenv(\"XX_VSYNC\");\n",
     "                    cc_render_from_panel();\n"
     "                    SDL_ShowCursor(SDL_DISABLE);\n                    const char *vsync = getenv(\"XX_VSYNC\");\n", 1),
    ("xx_gles.h", "    xx_gl.panel_h = xx_gl.fb_win.height;\n    printf(\"XX_WINDOW backend=fbdev",
     "    xx_gl.panel_h = xx_gl.fb_win.height;\n    cc_render_from_panel();\n    printf(\"XX_WINDOW backend=fbdev", 1),
    # Apresentação em thread própria (padrão; CC_PRESENT_THREAD=0 desliga): src/cc/cc_present.h. O eglSwapBuffers do
    # Mali espera TODO o trabalho enviado (futex da principal ← mali-cmar-backend em ppoll), então CPU e GPU andavam em
    # série. Swap adiado no mesmo thread (swap N-1 no início do swap N) foi testado e não mudou nada (37,2 fps).
    ("xx_gles.h", "    if (xx_gl.use_sdl && xx_gl.sdl_win) {\n        SDL_GL_SwapWindow(xx_gl.sdl_win);\n",
     "    if (cc_present_active()) {\n        cc_present_post();\n    } else if (xx_gl.use_sdl && xx_gl.sdl_win) {\n        SDL_GL_SwapWindow(xx_gl.sdl_win);\n", 1),
    ("xx_gles.h", "static EGLBoolean shim_eglMakeCurrent(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx) {\n",
     "#include \"cc_present.h\"\n"
     "static EGLBoolean shim_eglMakeCurrent(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx) {\n", 1),
    ("xx_gles.h", "            if (SDL_GL_MakeCurrent(xx_gl.sdl_win, xx_gl.sdl_ctx) != 0) ok = EGL_FALSE;\n",
     "            if (cc_present_active()) ok = eglMakeCurrent(xx_gl.egl_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, xx_gl.egl_ctx);\n"
     "            else if (SDL_GL_MakeCurrent(xx_gl.sdl_win, xx_gl.sdl_ctx) != 0) ok = EGL_FALSE;\n", 1),
    ("xx_gles.h", "    const int blit = !xx_gl.no_present_fbo;\n",
     "    if (ccp.state < 0) cc_present_init();\n"
     "    const int blit = !xx_gl.no_present_fbo && !cc_present_active();\n", 1),
    # CC_FRAMESKIP=1: o runner GameMaker anda 1 passo por quadro; no R36S (~30 ms/quadro, CPU) o jogo fica em câmera
    # lenta. Em quadros alternados as chamadas de desenho/limpeza viram no-op e o swap não apresenta (lógica a cada quadro).
    ("xx_gles.h", "static void xx_detect_render_config(void) {\n",
     "static int cc_fskip = -1, cc_skip_now = 0;\n"
     "static unsigned long long cc_skipped = 0;\n"
     "static volatile uint32_t cc_ds[4] = {0, 1, 0, 0};  /* CC_DRAWSKIP: contador, período, quadro pulado */\n"
     "static void xx_detect_render_config(void) {\n", 1),
    ("xx_gles.h", "    xx_gl.r3_prev = r3_now;\n\n    uint64_t pt_blit0",
     "    xx_gl.r3_prev = r3_now;\n"
     "    { static uint64_t t0; static uint32_t f0; struct timespec z; clock_gettime(CLOCK_MONOTONIC, &z);\n"
     "      uint64_t now = (uint64_t)z.tv_sec * 1000000000ULL + z.tv_nsec;\n"
     "      static uintptr_t fa = 1; if (fa == 1) { const char *e = getenv(\"CC_STEPS_ADDR\"); fa = e ? (uintptr_t)strtoull(e, 0, 0) : 0; }\n"
     "      uint32_t f = fa ? *(volatile uint32_t *)fa : 0;\n"
     "      if (!fa) {} else if (!t0) { t0 = now; f0 = f; } else if (now - t0 >= 5000000000ULL) {\n"
     "        printf(\"CC_STEPS %.1f/s\\n\", (double)(f - f0) * 1e9 / (double)(now - t0)); t0 = now; f0 = f; } }\n"
     "    if (cc_ds[2]) { cc_ds[2] = 0; return EGL_TRUE; }\n"
     "    if (cc_fskip < 0) { const char *e = getenv(\"CC_FRAMESKIP\"); cc_fskip = (e && atoi(e) > 0); printf(\"CC_FRAMESKIP %d\\n\", cc_fskip); }\n"
     "    if (cc_skip_now) { cc_skip_now = 0; cc_skipped++;\n"
     "        if ((cc_skipped % 600) == 0) printf(\"CC_FRAMESKIP skipped=%llu\\n\", cc_skipped);\n"
     "        return EGL_TRUE; }\n"
     "    if (cc_fskip > 0) cc_skip_now = 1;\n\n    uint64_t pt_blit0", 1),
    ("xx_gles.h", "static void shim_glClear(GLbitfield mask) {\n",
     "static void shim_glClear(GLbitfield mask) {\n    if (cc_skip_now) return;\n", 1),
    ("xx_gles.h", "static void shim_glDrawArrays(GLenum mode, GLint first, GLsizei count) {\n",
     "static void shim_glDrawArrays(GLenum mode, GLint first, GLsizei count) {\n    if (cc_skip_now) return;\n", 1),
    ("xx_gles.h", "static void shim_glDrawElements(GLenum mode, GLsizei count, GLenum type, const void *indices) {\n",
     "static void shim_glDrawElements(GLenum mode, GLsizei count, GLenum type, const void *indices) {\n    if (cc_skip_now) return;\n", 1),
    # Gunbrella (diagnóstico GB_FBO_STATS=1): trocas de framebuffer de desenho e quantas vieram sem draw/clear desde a anterior.
    ("xx_gles.h", "    if (cc_skip_now) return;\n", "    if (cc_skip_now) return;\n    gb_work = 1; if (gb_fst == 2 && gb_in_diag()) printf(\"GBT w %s\\n\", __func__ + 8); gb_dump_prog(__func__ + 8, 0);\n", 3),
    # Gunbrella: custo de GPU de dois shaders do jogo (src/cc/gb_shaders.h): paleta (idêntico) e bloom (GB_BLOOM_Q).
    ("xx_gles.h", "static void shim_glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length) {\n",
     "#include \"gb_shaders.h\"\n"
     "static void shim_glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length) {\n", 1),
    ("xx_gles.h", "    raw[pos] = '\\0';\n\n    /* Blank every #version directive line",
     "    raw[pos] = '\\0';\n    gb_shader_fix(&raw, &pos);\n\n    /* Blank every #version directive line", 1),
    ("xx_gles.h", "static void shim_glBindFramebuffer(GLenum target, GLuint fb) {\n",
     "#include \"gb_diag.h\"\n"
     "static void shim_glBindFramebuffer(GLenum target, GLuint fb) {\n"
     "    if (gb_fst < 0) { const char *e = getenv(\"GB_FBO_STATS\"); gb_fst = e ? atoi(e) : 0; }\n"
     "    if (gb_fst == 2 && gb_in_diag()) printf(\"GBT b f=%llu t=%x fb=%u hw=%u\\n\", (unsigned long long)xx_gl.total_frames, (unsigned)target, fb, xx_hw_dfbo);\n"
     "    if (gb_fst == 3 && gb_in_diag()) { uint64_t g0 = xx_now_ns(); glFinish();\n"
     "        printf(\"GBG f=%llu prev=%u gpu_us=%llu next=%u\\n\", (unsigned long long)xx_gl.total_frames, xx_hw_dfbo, (unsigned long long)((xx_now_ns() - g0) / 1000), fb); }\n"
     "    if (gb_fst && target != GL_READ_FRAMEBUFFER) { gb_binds++; if (!gb_work) gb_empty++; gb_work = 0;\n"
     "        if ((gb_binds % 2000) == 0) printf(\"GB_FBO binds=%llu empty=%llu frame=%llu\\n\", gb_binds, gb_empty, (unsigned long long)xx_gl.total_frames); }\n", 1),
    ("xx_gles.h", "    xx_dbg_enter(\"glFramebufferTexture2D\", a, tex, (uint64_t)lvl);\n",
     "    if (gb_fst > 0 && tex > 0 && tex < XX_TEX_META_MAX) { static uint8_t seen[XX_TEX_META_MAX]; if (!seen[tex]) { seen[tex] = 1;\n"
     "        static void (*gtlp)(GLenum, GLint, GLenum, GLint *); if (!gtlp) gtlp = (void (*)(GLenum, GLint, GLenum, GLint *))eglGetProcAddress(\"glGetTexLevelParameteriv\");\n"
     "        GLint rw = -1, rh = -1, rf = 0; GLuint pt = xx_unit_tex2d[0]; GLenum pa = xx_cur_act_tex;\n"
     "        if (gtlp) { if (pa != GL_TEXTURE0) glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex);\n"
     "            gtlp(GL_TEXTURE_2D, 0, 0x1000, &rw); gtlp(GL_TEXTURE_2D, 0, 0x1001, &rh); gtlp(GL_TEXTURE_2D, 0, 0x1003, &rf);\n"
     "            glBindTexture(GL_TEXTURE_2D, pt); if (pa != GL_TEXTURE0) glActiveTexture(pa); }\n"
     "        printf(\"GB_RT tex=%u real=%dx%d fmt=0x%x meta=%dx%d f=%llu\\n\", tex, rw, rh, rf, xx_tex_meta[tex].w, xx_tex_meta[tex].h,\n"
     "               (unsigned long long)xx_gl.total_frames); } }\n"
     "    xx_dbg_enter(\"glFramebufferTexture2D\", a, tex, (uint64_t)lvl);\n", 1),
    ("xx_gles.h", "static void shim_glDrawArrays(GLenum mode, GLint first, GLsizei count) {\n",
     "static void shim_glDrawArrays(GLenum mode, GLint first, GLsizei count) {\n    gb_last_count = count;\n", 1),
    # UnMetal (07/12): RTs 1280x720 em RGB8 com format=GL_RGB. O mapa RGB8->RGBA8 (feito p/ BGRA do 20XX) gera
    # RGBA8+GL_RGB = GL_INVALID_OPERATION no GLES 3 -> textura 0x0, FBO incompleto, tela preta. Mantém RGB8 com GL_RGB.
    ("xx_gles.h", "    GLenum real_ifmt = xx_map_sized_internal((GLenum)internalformat, &is_comp);\n",
     "    GLenum real_ifmt = xx_map_sized_internal((GLenum)internalformat, &is_comp);\n"
     "    if (real_ifmt == GL_RGBA8 && format == GL_RGB && !is_comp) real_ifmt = (xx_gl.es_major < 3) ? GL_RGB : GL_RGB8;\n", 1),
    # UnMetal (07/12): o jogo é GL 1.x de função fixa (draws com prog=0). Emulação mínima em src/cc/um_ff.h.
    ("xx_gles.h", "static void shim_glUseProgram(GLuint program) {\n",
     "#include \"um_ff.h\"\nstatic void shim_glUseProgram(GLuint program) {\n", 1),
    ("xx_gles.h", "    xx_sync_vao_attrs();\n    xx_apply_frag_scale(xx_cur_vp[2], xx_cur_vp[3]);\n    glDrawArrays(mode, first, count);\n",
     "    if (um_ff_draw_arrays(mode, first, count)) return;\n"
     "    xx_sync_vao_attrs();\n    xx_apply_frag_scale(xx_cur_vp[2], xx_cur_vp[3]);\n    glDrawArrays(mode, first, count);\n", 1),
    ("xx_gles.h", "static void shim_glDisable(GLenum cap) {\n", "static void shim_glDisable(GLenum cap) {\n    if (um_ff_cap(cap, 0)) return;\n", 1),
    ("xx_gles.h", "static void shim_glEnable(GLenum cap) {\n", "static void shim_glEnable(GLenum cap) {\n    if (um_ff_cap(cap, 1)) return;\n", 1),
    # UnMetal: a RT 1280x720 do jogo vem com dados no glTexImage2D, então não é reduzida (real 1280x720); o viewport
    # 1280x720 só deve ser reduzido no FBO 0 ou em RT reduzida, senão o quadro sai em 1/4 da tela.
    ("xx_gles.h", "    if (xx_gl.bound_draw_fbo == 0 || (w == 1280 && h == 720)) return 1;\n",
     "    if (xx_gl.bound_draw_fbo == 0) return 1;\n", 1),
    # IPC próprio (cc_ipc.h, copiado do Aggelos)
    ("ipc.h", "EP_AUDOUT_MANAGER, EP_AUDOUT, EP_SAVE_DIR };", "EP_AUDOUT_MANAGER, EP_AUDOUT, EP_SAVE_DIR, EP_AGG_SAVE_READER, EP_CC_IRS };", 1),
    ("ipc.h", '#include "save.h"\n', '#include "save.h"\n#include "cc_ipc.h"\n', 1),
    ("ipc.h", "    /* if(t2_horizon19_dispatch(", "    if(agg_ipc_dispatch(buffer,s,&req,endpoint,state,pc))return;\n    /* if(t2_horizon19_dispatch(", 1),
]


def run(cmd):
    print("+", " ".join(str(c) for c in cmd[:6]), "..." if len(cmd) > 6 else "")
    subprocess.run([str(c) for c in cmd], check=True)


def stub(soname, syms, out):
    c = out.with_suffix(".c")
    c.write_text("\n".join(f"void {s}(void) {{}}" for s in syms) + "\n")
    run(["zig", "cc", "-target", "aarch64-linux-gnu.2.27", "-shared", "-fPIC", f"-Wl,-soname,{soname}", c, "-o", out])


def sysinc():
    if SYSINC.exists():
        shutil.rmtree(SYSINC)
    inc = TRIXIE / "usr/include"
    for d in ("SDL2", "EGL", "GLES2", "GLES3", "KHR"):
        shutil.copytree(inc / d, SYSINC / d)
    for f in ("zlib.h", "zconf.h"):
        src = inc / f if (inc / f).exists() else inc / "aarch64-linux-gnu" / f
        shutil.copy2(src, SYSINC / f)
    real = inc / "aarch64-linux-gnu/SDL2/_real_SDL_config.h"
    if real.exists():
        (SYSINC / "SDL2").mkdir(exist_ok=True)
        shutil.copy2(real, SYSINC / "SDL2/_real_SDL_config.h")


def nullfns(path, count):
    """Stubs para funções GL que o host não tem (ver aggelos_shims.h)."""
    lines = ["/* gerado por src/tools/build.py */", f"#define AGG_NULLFN_COUNT {count}",
             "static void agg_null_hit(unsigned i);"]
    lines += [f"static uint64_t agg_nullfn_{i}(void) {{ agg_null_hit({i}); return 0; }}" for i in range(count)]
    lines.append("static void (*const agg_nullfns[AGG_NULLFN_COUNT])(void) = {")
    lines += [f"    (void (*)(void))agg_nullfn_{i}," for i in range(count)]
    lines.append("};")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def stage():
    if STAGE.exists():
        shutil.rmtree(STAGE)
    shutil.copytree(NATIVE_IN, STAGE)
    for d in (AGG, GUEST):
        for h in d.glob("*.h"):
            shutil.copy2(h, STAGE / h.name)
    nullfns(STAGE / "aggelos_nullfns.h", 2048)
    for name, old, new, times in PATCHES:
        p = STAGE / name
        s = p.read_text(encoding="utf-8")
        n = s.count(old)
        if n != times:
            raise SystemExit(f"âncora em {name}: esperado {times}, achado {n}: {old[:60]!r}")
        p.write_text(s.replace(old, new), encoding="utf-8")


def needed(elf):
    b = elf.read_bytes()
    shoff = struct.unpack_from("<Q", b, 0x28)[0]
    shentsize, shnum = struct.unpack_from("<HH", b, 0x3A)
    sh = [struct.unpack_from("<IIQQQQIIQQ", b, shoff + i * shentsize) for i in range(shnum)]
    for s in sh:
        if s[1] == 6:
            dyn = b[s[4]:s[4] + s[5]]
            st = sh[s[6]]
            strs = b[st[4]:st[4] + st[5]]
            out = []
            for i in range(0, len(dyn), 16):
                tag, val = struct.unpack_from("<qQ", dyn, i)
                if tag == 0:
                    break
                if tag == 1:
                    out.append(strs[val:strs.index(b"\0", val)].decode())
            return out
    return []


def main():
    for f in ("image_table.h", "megaman_lc2_contract.h", "xx_entries.h"):
        if not (GUEST / f).exists():
            raise SystemExit(f"falta {GUEST / f}: rode src/tools/prepare.py antes")
    stage()
    sysinc()
    LINK.mkdir(parents=True, exist_ok=True)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    stub("libEGL.so.1", EGL_SYMS, LINK / "libEGL.so")
    stub("libGLESv2.so.2", GLES_SYMS, LINK / "libGLESv2.so")
    shutil.copy2(SDL2_SO, LINK / "libSDL2-2.0.so.0")
    shutil.copy2(TRIXIE / "usr/lib/aarch64-linux-gnu/libz.so.1", LINK / "libz.so.1")

    srcs = [STAGE / "loader.c", STAGE / "entry.S", STAGE / "t2_video.c", STAGE / "input_gptk.c"]
    srcs += [FW / "nxcompat/src" / f"nxcompat_{n}.c" for n in
             ("video", "settings", "backend", "registry", "receipts", "exit", "sdl_optional")]
    srcs += [FW / "nxaudio/src" / f for f in ("nxaudio.c", "nxaudio_receipt.c", "nxaudio_runtime.c")]
    srcs += [FW / "nxinput/engine-glue/nxc6_glue.c"]
    srcs += [FW / "nxinput/src" / f"nxinput{n}.c" for n in
             ("", "_core", "_gptk", "_gptk_loader", "_gptk_live", "_gptk_preinit", "_gptk4", "_gptk4_bridge",
              "_gptk4_preinit", "_gptk_upgrade", "_lifecycle", "_livedb", "_authority", "_authority_sdl",
              "_authority_v5", "_axis_calib", "_coexist", "_decision", "_exit_chord", "_godot", "_translate", "_sdl",
              "_sdl_seam", "_sovereign", "_nxcompat", "_route", "_route_policy", "_provider", "_provider_linux",
              "_sha256")]
    srcs = [s for s in srcs if s.exists()]
    incs = [STAGE, FW / "nxcompat/include", FW / "nxcompat/adapters/sdl2", FW / "nxaudio/include",
            FW / "nxinput/include", FW / "nxinput/engine-glue", SYSINC, SYSINC / "SDL2"]
    cmd = ["zig", "cc", "-target", "aarch64-linux-gnu.2.27", "-mcpu=cortex_a53", "-O2", "-g1", "-D_GNU_SOURCE",
           "-DT2_SWITCH_INPUT=1", "-ffunction-sections", "-fdata-sections", "-Wno-unused-function",
           "-Wno-unused-parameter", "-no-pie", "-Wl,--gc-sections"]
    for i in incs:
        cmd += ["-I", i]
    cmd += srcs
    cmd += ["-L", LINK, "-lEGL", "-lGLESv2", LINK / "libSDL2-2.0.so.0", LINK / "libz.so.1", "-lm", "-ldl", "-pthread", "-o", OUT]
    run(cmd)
    nd = needed(OUT)
    print(f"ok: {OUT} ({OUT.stat().st_size} bytes) DT_NEEDED={nd}")
    for lib in nd:
        if "/" in lib or "mali" in lib.lower():
            raise SystemExit(f"DT_NEEDED inseguro: {lib}")


if __name__ == "__main__":
    sys.exit(main())

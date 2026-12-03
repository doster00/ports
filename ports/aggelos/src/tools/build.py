#!/usr/bin/env python3
"""Aggelos: compila o runtime NextOS (adaptador 20XX) para aarch64 com Zig, no WSL.

Entrada: src/nextos (GPL3, sem edição), src/agg (cabeçalhos do Aggelos), build/guest (gerado por prepare.py).
Saída: build/bin/aggelos-nx. As mudanças no runtime são substituições de texto conferidas (cada âncora tem de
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
AGG = SRC / "agg"
GUEST = PORT / "build" / "guest"
STAGE = PORT / "build" / "native"
LINK = PORT / "build" / "link"
SYSINC = PORT / "build" / "sysinc"
OUT = PORT / "build" / "bin" / "aggelos-nx"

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
glVertexAttribPointer glViewport""".split()

# (arquivo, âncora, substituição, vezes esperadas)
PATCHES = [
    ("xx_gles.h", '"subsdk1.text.seg"', "XX_GFX_TEXT_SEG", 2),
    ("xx_gles.h", '"subsdk0.text.seg"', "XX_SDK_TEXT_SEG", 1),
    ("xx_gles.h", "/* ---- ESSL Shader Source Normalizer ---- */\nstatic void shim_glShaderSource(",
     '#include "aggelos_shader.h"\n/* ---- ESSL Shader Source Normalizer ---- */\nstatic void xx_orig_glShaderSource(', 1),
    ("xx_gles.h", '#include "xx_entries.h"', '#include "aggelos_shims.h"\n#include "xx_entries.h"', 1),
    # Memória GL (aggelos_glmem.h): o glTexImage2D do runtime passa pelo agg_teximage (contabilidade e redução no R36S).
    ("xx_gles.h", "static void shim_glTexImage2D(GLenum target, GLint level, GLint internalformat,\n",
     "static void agg_teximage(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);\n"
     "static void shim_glTexImage2D(GLenum target, GLint level, GLint internalformat,\n", 1),
    ("xx_gles.h", "    xx_glTexImage2D_impl(target, level, internalformat, width, height, border, format, type, pixels);\n    if (xx_gl.prof) { xx_prof.tex_ns",
     "    agg_teximage(target, level, internalformat, width, height, border, format, type, pixels);\n    if (xx_gl.prof) { xx_prof.tex_ns", 1),
    ("xx_gles.h", "static void shim_glTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset,\n",
     "static void agg_texsub_before(GLenum, GLsizei, GLsizei);\n"
     "static void shim_glTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset,\n", 1),
    ("xx_gles.h", "    xx_glTexSubImage2D_impl(target, level, xoffset, yoffset, width, height, format, type, pixels);\n    if (target == GL_TEXTURE_2D && level == 0 && xoffset == 0",
     "    agg_texsub_before(target, width, height);\n"
     "    xx_glTexSubImage2D_impl(target, level, xoffset, yoffset, width, height, format, type, pixels);\n    if (target == GL_TEXTURE_2D && level == 0 && xoffset == 0", 1),
    ("xx_gles.h", "(36 subsdk1 GL/EGL + 6 subsdk0 nv:: direct veneers)", "(Aggelos: opengl.nss EGL/GL + nv::)", 1),
    ("loader.c", 'prctl(PR_SET_NAME,"20xx-nx",0,0,0)', 'prctl(PR_SET_NAME,"aggelos-nx",0,0,0)', 1),
    ("loader.c", "START native-aarch64 20xx-nx 20XX-Switch-base-v0", "START native-aarch64 aggelos-nx Aggelos-Switch-1.0.2", 1),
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
    # O Clickteam toca PCM16 (format 2, estéreo); o caminho PCM do runtime não depende da revisão.
    ("audren_voice.h", "unsigned pcm=aud_rev6_plus(r->p.revision)&&next->format==2;",
     "unsigned pcm=(aud_rev6_plus(r->p.revision) || r->p.revision==AUD_REV5)&&next->format==2;", 1),
    # O jogo usa glClipControl(GL_UPPER_LEFT): a linha 0 do FBO é o topo da imagem. Inverte o V do quad de apresentação
    # (AGG_FLIP_Y=0 desliga).
    ("xx_gles.h", "        static const float quad[16] = {\n            -1.0f, -1.0f, 0.0f, 0.0f,\n             1.0f, -1.0f, 1.0f, 0.0f,\n"
                  "            -1.0f,  1.0f, 0.0f, 1.0f,\n             1.0f,  1.0f, 1.0f, 1.0f,\n        };\n",
     "        float quad[16] = {\n            -1.0f, -1.0f, 0.0f, 0.0f,\n             1.0f, -1.0f, 1.0f, 0.0f,\n"
     "            -1.0f,  1.0f, 0.0f, 1.0f,\n             1.0f,  1.0f, 1.0f, 1.0f,\n        };\n"
     "        { const char *fy = getenv(\"AGG_FLIP_Y\"); if (!fy || strcmp(fy, \"0\")) { quad[3] = 1.0f; quad[7] = 1.0f; quad[11] = 0.0f; quad[15] = 0.0f; } }\n", 1),
    # O Clickteam manda SendVibrationValue(0) várias vezes por quadro e cada uma esperava a thread do SDL (~9 fps).
    # Pedido igual ao último enviado não faz ida e volta (zero sempre; não zero enquanto faltar >0,5 s do limite de 2 s).
    ("input_host.h", "static void hid_rumble_request(uint64_t pc) {\n    hid_rumble_wait();\n",
     "static void hid_rumble_request(uint64_t pc) {\n    hid_rumble_wait();\n"
     "    {   static int agg_have;static float agg_last[2][4];\n"
     "        int agg_zero=1;for(int s=0;s<2;s++)for(int k=0;k<4;k+=2)if(hid_host.vibration[s][k]!=0.0f)agg_zero=0;\n"
     "        if(agg_have && !memcmp(agg_last,hid_host.vibration,sizeof(agg_last)) &&\n"
     "           (agg_zero || hid_now_ms()+500<hid_host.rumble_until))return;\n"
     "        memcpy(agg_last,hid_host.vibration,sizeof(agg_last));agg_have=1;\n"
     "    }\n", 1),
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
    # O Clickteam lê o Aggelos.dat (90 MB) numa única leitura; o runtime limitava a 64 MiB.
    ("filesystem.h", "size>(64ULL<<20) ||", "size>(1024ULL<<20) ||", 1),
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
    # Apresentação em thread própria (técnica do Crypt Custodian; AGG_PRESENT_THREAD=0 desliga): src/agg/agg_present.h.
    ("xx_gles.h", "    if (xx_gl.use_sdl && xx_gl.sdl_win) {\n        SDL_GL_SwapWindow(xx_gl.sdl_win);\n",
     "    if (agg_present_active()) {\n        agg_present_post();\n    } else if (xx_gl.use_sdl && xx_gl.sdl_win) {\n        SDL_GL_SwapWindow(xx_gl.sdl_win);\n", 1),
    ("xx_gles.h", "static EGLBoolean shim_eglMakeCurrent(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx) {\n",
     "#include \"agg_present.h\"\n"
     "static EGLBoolean shim_eglMakeCurrent(EGLDisplay dpy, EGLSurface draw, EGLSurface read, EGLContext ctx) {\n", 1),
    ("xx_gles.h", "            if (SDL_GL_MakeCurrent(xx_gl.sdl_win, xx_gl.sdl_ctx) != 0) ok = EGL_FALSE;\n",
     "            if (agg_present_active()) ok = eglMakeCurrent(xx_gl.egl_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, xx_gl.egl_ctx);\n"
     "            else if (SDL_GL_MakeCurrent(xx_gl.sdl_win, xx_gl.sdl_ctx) != 0) ok = EGL_FALSE;\n", 1),
    ("xx_gles.h", "    const int blit = !xx_gl.no_present_fbo;\n",
     "    if (aggp.state < 0) agg_present_init();\n"
     "    const int blit = !xx_gl.no_present_fbo && !agg_present_active();\n", 1),
    # Save de sala (gotosubNN.mfs) passa de 1 MiB na floresta após o castelo (INVALID_SAVE_WRITE, 02/12): limite 64 MiB.
    ("save.h", "#define SAVE_DATA_SIZE 0x100000ULL", "#define SAVE_DATA_SIZE 0x4000000ULL", 1),
    # IPC próprio do Aggelos (aggelos_ipc.h)
    ("ipc.h", "EP_AUDOUT_MANAGER, EP_AUDOUT, EP_SAVE_DIR };", "EP_AUDOUT_MANAGER, EP_AUDOUT, EP_SAVE_DIR, EP_AGG_SAVE_READER };", 1),
    ("ipc.h", '#include "save.h"\n', '#include "save.h"\n#include "aggelos_ipc.h"\n', 1),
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

    srcs = [STAGE / "loader.c", STAGE / "entry.S", GUEST / "agg_lazy.S", STAGE / "t2_video.c", STAGE / "input_gptk.c"]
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

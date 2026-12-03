#!/usr/bin/env python3
"""Aggelos (Switch 1.0.2): prepara os módulos originais para o runtime NextOS (adaptador 20XX).

Lê o ExeFS e a imagem do RomFS extraídos com o nx_extract (dados do jogo, nunca distribuir) e grava em <out>:
  rtld/main/subsdk0/subsdk1/sdk .{text,rodata,data}.seg   segmentos originais, sem alteração
  image_table.h            mapa fixo a partir de 0x8000000 (mesma regra do preparador da NextOS)
  megaman_lc2_contract.h   NPDM, bases, SHA-256, RomFS, memset do nnSdk
  xx_entries.h             entradas EGL/GL do subsdk0 (opengl) e nv:: com os 4 opcodes esperados
  prepare-report.json      o que foi decidido e por quê

Uso: prepare.py <pasta ExeFS> <romfs.img> <pasta de saída>
"""
import hashlib
import json
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve()
sys.path.insert(0, str(Path("D:/Projetos/claude/tools/switch")))
sys.path.insert(0, "/mnt/d/Projetos/claude/tools/switch")
import swpkg  # noqa: E402

ORDER = ["rtld", "main", "subsdk0", "subsdk1", "sdk"]
GFX = "subsdk0"      # opengl.nss
SDK = "sdk"          # nnSdk
BASE0 = 0x08000000

# Lista do 20XX (subsdk1 dele = opengl) + os que o main do Aggelos importa.
EGL_GL = [
    "eglBindAPI", "eglChooseConfig", "eglCreateContext", "eglCreateWindowSurface", "eglDestroyContext",
    "eglDestroySurface", "eglGetConfigAttrib", "eglGetConfigs", "eglGetDisplay", "eglGetError",
    "eglGetProcAddress", "eglInitialize", "eglMakeCurrent", "eglQuerySurface", "eglSwapBuffers",
    "eglTerminate", "eglWaitGL", "eglReleaseThread",
    "glBindTexture", "glBlendFunc", "glClear", "glClearColor", "glClearStencil", "glColorMask", "glCullFace",
    "glDeleteTextures", "glDepthMask", "glDisable", "glDrawArrays", "glDrawElements", "glEnable", "glFinish",
    "glFlush", "glFrontFace", "glGenTextures", "glGetError", "glGetIntegerv", "glGetString", "glIsTexture",
    "glPixelStorei", "glStencilFunc", "glStencilMask", "glStencilOp", "glTexImage2D", "glTexParameteri",
    "glTexSubImage2D", "glViewport",
]
NV = [
    "_ZN2nv20SetGraphicsAllocatorEPFPvmmS0_EPFvS0_S0_EPFS0_S0_mS0_ES0_",
    "_ZN2nv28SetGraphicsDevtoolsAllocatorEPFPvmmS0_EPFvS0_S0_EPFS0_S0_mS0_ES0_",
    "_ZN2nv18InitializeGraphicsEPvm",
    "_ZN2nv16FinalizeGraphicsEv",
    "_ZN2nv26InitializeGraphicsDevtoolsEPvm",
    "_ZN2nv22SetGraphicsServiceNameEPKc",
]
# Ganchos com invólucro do Aggelos (aggelos_shims.h) em vez do shim do 20XX.
AGG_TARGETS = {"eglGetProcAddress": "agg_eglGetProcAddress", "glGetString": "agg_glGetString",
               "glGetIntegerv": "agg_glGetIntegerv", "glTexParameteri": "agg_glTexParameteri",
               "glDeleteTextures": "agg_glDeleteTextures", "glGenTextures": "agg_glGenTextures",
               "glDrawArrays": "agg_glDrawArrays"}
# memset do nnSdk do 20XX: o trap de zero preguiçoso (megaman_memory.h) só vale para este corpo.
MEMSET_TAIL_20XX = [0x8b020008, 0xf1000c5f, 0x381ff101]
TRAP_MASKS = [(0xffe0001f, 0xd4000001), (0xffffffe0, 0xd53bd060), (0xffffffe0, 0xd53bd040), (0xffffffe0, 0xd51bd040),
              (0xffffffe0, 0xd53be020), (0xffffffe0, 0xd53be040), (0xffffffe0, 0xd53be000)]


def dynsym(info, ro):
    """Exports com valor e tamanho (o swpkg só devolve nomes)."""
    stro, strs = info["dynstr"]
    symo, syms = info["dynsym"]
    strtab = ro[stro:stro + strs]
    out = {}
    for i in range(syms // 24):
        st_name, _inf, _oth, shndx, value, size = struct.unpack_from("<IBBHQQ", ro, symo + i * 24)
        if st_name and shndx:
            name = strtab[st_name:strtab.index(b"\0", st_name)].decode("utf-8", "replace")
            out[name] = (value, size)
    return out


def parse_npdm(path):
    data = Path(path).read_bytes()
    assert data[:4] == b"META"
    aci = struct.unpack_from("<I", data, 0x70)[0]
    sac_off, sac_sz = struct.unpack_from("<II", data, aci + 0x28)
    kac_off, kac_sz = struct.unpack_from("<II", data, aci + 0x30)
    services, pos = [], 0
    while pos < sac_sz:
        ctrl = data[aci + sac_off + pos]
        n = (ctrl & 0x0F) + 1
        services.append(data[aci + sac_off + pos + 1:aci + sac_off + pos + 1 + n].decode("ascii"))
        pos += 1 + n
    core_mask, prio_mask = 0x7, 0
    for i in range(0, kac_sz, 4):
        k = struct.unpack_from("<I", data, aci + kac_off + i)[0]
        if (k & 0xF) == 0x7:
            lo, hi = (k >> 4) & 0x3F, (k >> 10) & 0x3F
            cmin, cmax = (k >> 16) & 0xFF, (k >> 24) & 0xFF
            prio_mask = sum(1 << p for p in range(lo, hi + 1))
            core_mask = sum(1 << c for c in range(cmin, cmax + 1))
    return {"program_id": struct.unpack_from("<Q", data, aci + 0x10)[0], "main_priority": data[0x0E],
            "main_core": data[0x0F], "main_stack_size": struct.unpack_from("<I", data, 0x1C)[0],
            "system_resource_size": struct.unpack_from("<I", data, 0x14)[0], "core_mask": core_mask,
            "prio_mask": prio_mask, "services": services}


def sha(b):
    return hashlib.sha256(b).hexdigest()


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    exefs, romfs, out = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
    out.mkdir(parents=True, exist_ok=True)
    rows, mods, base = [], {}, BASE0
    for name in ORDER:
        info = swpkg.parse_nso(exefs / name)
        segs = info["_segments"]
        mods[name] = {"base": base, "info": info, "segs": segs, "syms": dynsym(info, segs["ro"])}
        for seg, label, perm, state in (("text", "text", 5, 3), ("ro", "rodata", 1, 3), ("data", "data", 3, 4)):
            s = info["segments"][seg]
            data = segs[seg]
            bss = info["bss"] if seg == "data" else 0
            length = (len(data) + bss + 4095) & -4096
            row = {"name": f"{name}.{label}.seg", "base": base + s["mem_off"], "file_size": len(data),
                   "map_size": length, "perm": perm, "state": state, "sha256": sha(data)}
            if rows and rows[-1]["base"] + rows[-1]["map_size"] > row["base"]:
                raise SystemExit(f"segmentos se sobrepõem em {row['name']}")
            (out / row["name"]).write_bytes(data)
            rows.append(row)
        image = (info["vm_size"] + 4095) & -4096
        mods[name]["size"] = image
        base += image

    lines = ["/* Aggelos: módulos originais do Switch (gerado por src/tools/prepare.py). */",
             "static const struct image_segment images[] = {"]
    lines += [f'    {{"{r["name"]}", {r["base"]:#x}ULL, {r["file_size"]:#x}ULL, {r["map_size"]:#x}ULL, {r["perm"]}, {r["state"]}}},'
              for r in rows]
    (out / "image_table.h").write_text("\n".join(lines + ["};", ""]), encoding="utf-8", newline="\n")

    # Opcodes que o loader troca por trap: o SHA do opengl é conferido na memória depois disso.
    report = {"traps": {}}
    for name in ORDER:
        t = mods[name]["segs"]["text"]
        n = 0
        for off in range(0, len(t) - 3, 4):
            v = struct.unpack_from("<I", t, off)[0]
            if any((v & m) == p for m, p in TRAP_MASKS):
                n += 1
        report["traps"][name] = n
    if report["traps"][GFX]:
        raise SystemExit(f"{GFX} tem {report['traps'][GFX]} opcodes de trap: a conferência de SHA na memória falharia")

    # memset do nnSdk
    sdk_syms = mods[SDK]["syms"]
    ms_off = sdk_syms["memset"][0]
    words = struct.unpack_from("<4I", mods[SDK]["segs"]["text"], ms_off)
    # megaman_memory_handle só emula a 1.ª instrução (cbz x2, ...) e volta por x30; o corpo não importa.
    # O veneer opcional XX_NATIVE_MEMSET=1 confere o corpo do 20XX e recusa sozinho se não bater.
    memset_ok = (words[0] & 0xff00001f) == 0xb4000002
    report["memset"] = {"offset": ms_off, "words": [f"{w:08x}" for w in words], "lazy_zero": memset_ok,
                        "native_veneer_20xx_body": list(words[1:]) == MEMSET_TAIL_20XX}
    if not memset_ok:
        ms_off = 0x7ffffff0  # nunca casa: trap de memset desligado

    # memset do rtld (zera a .bss de cada módulo pelo MOD0): mesmo corpo do memset do nnSdk.
    sig = struct.pack("<3I", *words[:3])
    rtld_ms = mods["rtld"]["segs"]["text"].find(sig)
    report["memset"]["rtld_offset"] = rtld_ms
    if rtld_ms < 0 or rtld_ms % 4:
        rtld_ms = 0

    npdm = parse_npdm(exefs / "main.npdm")
    rsize = romfs.stat().st_size
    with romfs.open("rb") as f:
        hdr = struct.unpack_from("<Q", f.read(8))[0]
    if hdr != 0x50:
        raise SystemExit(f"{romfs}: cabeçalho de RomFS inesperado ({hdr:#x})")
    h = hashlib.sha256()
    with romfs.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            h.update(chunk)

    def rng(m):
        return mods[m]["base"], mods[m]["size"]

    gfx_sha = sha(mods[GFX]["segs"]["text"])
    contract = f"""/* Aggelos: gerado por src/tools/prepare.py -- não editar. */
#ifndef MEGAMAN_LC2_CONTRACT_H
#define MEGAMAN_LC2_CONTRACT_H

#define LC2_PROGRAM_ID 0x{npdm['program_id']:016x}ULL
#define LC2_ALLOWED_CORE_MASK 0x{npdm['core_mask']:x}ULL
#define LC2_ALLOWED_PRIORITY_MASK 0x{npdm['prio_mask']:016x}ULL
#define LC2_MAIN_CORE {npdm['main_core']}U
#define LC2_MAIN_PRIORITY {npdm['main_priority']}U
#define LC2_MAIN_STACK_SIZE 0x{npdm['main_stack_size']:x}ULL
#define LC2_SYSTEM_RESOURCE_SIZE 0x{npdm['system_resource_size']:x}ULL

#define LC2_RTLD_BASE 0x{rng('rtld')[0]:x}ULL
#define LC2_RTLD_IMAGE_SIZE 0x{rng('rtld')[1]:x}ULL
#define LC2_MAIN_BASE 0x{rng('main')[0]:x}ULL
#define LC2_MAIN_IMAGE_SIZE 0x{rng('main')[1]:x}ULL
#define LC2_SDK_BASE 0x{rng(SDK)[0]:x}ULL
#define LC2_SDK_IMAGE_SIZE 0x{rng(SDK)[1]:x}ULL
#define LC2_SUBSDK0_BASE 0x{rng(GFX)[0]:x}ULL
#define LC2_SUBSDK0_IMAGE_SIZE 0x{rng(GFX)[1]:x}ULL
#define AGG_MULTIMEDIA_BASE 0x{rng('subsdk1')[0]:x}ULL
#define AGG_MULTIMEDIA_IMAGE_SIZE 0x{rng('subsdk1')[1]:x}ULL

/* Nomes dos segmentos que o xx_gles.h procura (no 20XX: subsdk1 = opengl, subsdk0 = nnSdk). */
#define XX_GFX_TEXT_SEG "{GFX}.text.seg"
#define XX_SDK_TEXT_SEG "{SDK}.text.seg"

#define LC2_RTLD_SHA256 "{sha(mods['rtld']['segs']['text'])}"
#define LC2_SDK_SHA256 "{sha(mods[SDK]['segs']['text'])}"
#define XX_SUBSDK1_SHA256 "{gfx_sha}"
#define LC2_ROMFS_SHA256 "{h.hexdigest()}"

#define ROMFS_SECTION_NAME "romfs.section"
#define ROMFS_SECTION_SIZE {rsize}ULL
#define ROMFS_OFFSET 0ULL
#define ROMFS_SIZE {rsize}ULL

#define LC2_MEMORY_SDK_MEMSET_OFFSET 0x{ms_off:x}ULL
#define LC2_MEMORY_RTLD_MEMSET_OFFSET 0x{rtld_ms:x}ULL
#define LC2_MEMORY_MEMSET_OPCODE 0x{words[0]:08x}U
#define LC2_MEMORY_SDK_SHA256 LC2_SDK_SHA256
#define LC2_MEMORY_RTLD_SHA256 LC2_RTLD_SHA256
#define LC2_MEMORY_ZERO_MIN 65536ULL

#define XX_SAVE_DATA_SIZE 0x100000ULL

/* GLEW do runtime Clickteam (main): glewExperimental=1 faz o GLEW pedir todas as funções ao eglGetProcAddress. */
#define AGG_GLEW_EXPERIMENTAL_ADDR 0x{rng('main')[0] + mods['main']['syms']['glewExperimental'][0]:x}ULL

static const char *const allowed_services[] = {{
{chr(10).join(f'    "{s}",' for s in npdm['services'])}
}};

#endif
"""
    (out / "megaman_lc2_contract.h").write_text(contract, encoding="utf-8", newline="\n")

    hooks, missing = [], []
    gsyms, gtext, gbase = mods[GFX]["syms"], mods[GFX]["segs"]["text"], mods[GFX]["base"]
    for name in EGL_GL:
        if name not in gsyms:
            missing.append(name)
            continue
        off, size = gsyms[name]
        if size and size < 16:
            raise SystemExit(f"{name}: {size} bytes < 16")
        hooks.append((name, gbase + off, struct.unpack_from("<4I", gtext, off), AGG_TARGETS.get(name, f"shim_{name}")))
    nv_owner = {}
    for idx, name in enumerate(NV):
        owner = next((m for m in ORDER if name in mods[m]["syms"] and mods[m]["syms"][name][0]), None)
        if not owner:
            missing.append(name)
            continue
        off, size = mods[owner]["syms"][name]
        nv_owner[name] = owner
        hooks.append((name, mods[owner]["base"] + off, struct.unpack_from("<4I", mods[owner]["segs"]["text"], off),
                      f"shim_nv_noop_{idx}"))
    lines = ["/* Aggelos: gerado por src/tools/prepare.py -- não editar. */", "#ifndef XX_ENTRIES_H", "#define XX_ENTRIES_H",
             "#include <stdint.h>",
             "struct xx_hook_spec { const char *name; uint64_t addr; uint32_t expected[4]; void *target; };",
             f"#define XX_NUM_HOOKS {len(hooks)}", "static const struct xx_hook_spec xx_hook_specs[XX_NUM_HOOKS] = {"]
    for name, addr, w, fn in hooks:
        lines.append(f'    {{"{name}", 0x{addr:x}ULL, {{0x{w[0]:08x}U, 0x{w[1]:08x}U, 0x{w[2]:08x}U, 0x{w[3]:08x}U}}, (void *){fn}}},')
    lines += ["};", "#endif", ""]
    (out / "xx_entries.h").write_text("\n".join(lines), encoding="utf-8", newline="\n")

    # Ponteiros do GLEW no main (__glewXxx, 8 bytes) -> trampolins preguiçosos (aggelos_glew.h + agg_lazy.S).
    glew = sorted((v, n) for n, (v, sz) in mods["main"]["syms"].items()
                  if n.startswith("__glew") and sz == 8 and n[6:7].isupper())
    mbase = rng("main")[0]
    gl = ["/* Aggelos: gerado por src/tools/prepare.py -- não editar. */", "#ifndef AGGELOS_GLEW_H", "#define AGGELOS_GLEW_H",
          f"#define AGG_GLEW_COUNT {len(glew)}",
          "static const struct { uint64_t addr; const char *name; } agg_glew_ptrs[AGG_GLEW_COUNT] = {"]
    gl += [f'    {{0x{mbase + v:x}ULL, "gl{n[6:]}"}},' for v, n in glew]
    gl += ["};", "#endif", ""]
    (out / "aggelos_glew.h").write_text("\n".join(gl), encoding="utf-8", newline="\n")
    asm = ["/* Aggelos: gerado por src/tools/prepare.py. Trampolim por ponteiro do GLEW: x16 = índice. */",
           ".text", ".p2align 3", ".global agg_lazy_stubs", "agg_lazy_stubs:"]
    for i in range(len(glew)):
        asm += [f"    movz x16, #{i}", "    b agg_lazy_common"]
    asm += ["agg_lazy_common:",
            "    stp x29, x30, [sp, #-224]!", "    mov x29, sp",
            "    stp x0, x1, [sp, #16]", "    stp x2, x3, [sp, #32]", "    stp x4, x5, [sp, #48]", "    stp x6, x7, [sp, #64]",
            "    stp q0, q1, [sp, #80]", "    stp q2, q3, [sp, #112]", "    stp q4, q5, [sp, #144]", "    stp q6, q7, [sp, #176]",
            "    stp x8, x18, [sp, #208]",
            "    mov x0, x16", "    bl agg_lazy_resolve", "    mov x16, x0",
            "    ldp x8, x18, [sp, #208]",
            "    ldp q6, q7, [sp, #176]", "    ldp q4, q5, [sp, #144]", "    ldp q2, q3, [sp, #112]", "    ldp q0, q1, [sp, #80]",
            "    ldp x6, x7, [sp, #64]", "    ldp x4, x5, [sp, #48]", "    ldp x2, x3, [sp, #32]", "    ldp x0, x1, [sp, #16]",
            "    ldp x29, x30, [sp], #224", "    br x16", ""]
    (out / "agg_lazy.S").write_text("\n".join(asm), encoding="utf-8", newline="\n")
    report["glew_pointers"] = len(glew)

    report.update({
        "modules": {m: {"base": f"{mods[m]['base']:#x}", "size": f"{mods[m]['size']:#x}",
                        "build_id": mods[m]["info"]["build_id"]} for m in ORDER},
        "segments": rows, "hooks": [{"name": n, "addr": f"{a:#x}", "offset": f"{a - gbase:#x}" if not n.startswith("_ZN2nv") else None}
                                    for n, a, _w, _f in hooks],
        "nv_owner": nv_owner, "missing_exports": missing, "romfs": {"bytes": rsize, "sha256": h.hexdigest()},
        "npdm": {k: v for k, v in npdm.items() if k != "services"} | {"services": len(npdm["services"])},
        "gfx_text_sha256": gfx_sha,
        "gfx_exports_egl_gl": sorted(n for n in gsyms if n.startswith(("egl", "gl"))),
    })
    (out / "prepare-report.json").write_text(json.dumps(report, indent=1), encoding="utf-8")
    print(f"segmentos {len(rows)}, ganchos {len(hooks)}, faltando {missing}")
    print(f"traps por módulo {report['traps']}; memset {report['memset']}")
    print(f"exports egl/gl do {GFX}: {len(report['gfx_exports_egl_gl'])}")
    for m in ORDER:
        print(f"  {m:8} base {mods[m]['base']:#x} tamanho {mods[m]['size']:#x}")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Torchlight II (Switch, base 010090400D366000 + update v327680) -> contrato do carregador NextOS (fonte GPL3 do 20XX/T2).
Gera em <out>/: segmentos <mod>.<seg>.seg e os cabeçalhos por título que o fonte T2 inclui:
  image_table.h, megaman_lc2_contract.h, megaman_graphics_contract.h, nvn_entries.inc, nvn_state_helpers.inc
Uso: prepare_tl2.py <gamedata> <out> [--romfs-json romfs.section.json]
Nada aqui contém bytes do jogo além dos .seg (que ficam fora do pacote, gerados no aparelho a partir do original)."""
import argparse, hashlib, json, re, struct, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import nsosyms  # noqa: E402

PAGE = 0x1000
BASE = 0x08000000
ORDER = ["rtld", "main", "subsdk0", "sdk"]  # ordem de carga do Horizon: rtld, main, subsdk*, sdk

# Pontos fixados no sdk (SDK 8.2.0 deste jogo), em deslocamento do módulo; opcode conferido abaixo.
SDK_PINS = {
    "INIT": ("_ZN2nv18InitializeGraphicsEPvm", None),
    "BOOTSTRAP": ("nvnBootstrapLoader", None),
    # nvnBootstrapLoaderInternal -> b 0x41bc40: thunk adrp/ldr/ldr/br que lê a função real num slot
    "LOOKUP": (None, 0x41BC40),
}
SDK_LOOKUP_SLOT = 0xC293C8  # slot (relocado) com a getProcAddress real (0x41d6a0); GOT em 0xc3b360 aponta para ele

# Funções implementadas pelo torchlight2-nx (patch_stage.py) além das do fonte T2.
TL2_EXTRA = ["nvnCommandBufferDrawTexture", "nvnTextureReadTexels", "nvnCommandBufferBindTextures",
             "nvnCommandBufferPushDebugGroup", "nvnCommandBufferPopDebugGroup", "nvnCommandBufferBindStorageBuffer",
             "nvnCommandBufferDispatchCompute"]

# Auxiliares puros do NVN (só escrevem/lêem a struct do chamador): executa o original do SDK.
PURE = re.compile(r"^nvn(BlendState|ChannelMaskState|ColorState|DepthStencilState|MultisampleState|PolygonState|"
                  r"VertexAttribState|VertexStreamState|TextureView)(Set|Get)|^nvn[A-Za-z]+Builder(Set|Get)[A-Za-z0-9]*$")


def rnd(x):
    return (x + PAGE - 1) & ~(PAGE - 1)


def parse_npdm(data):
    assert data[:4] == b"META"
    main_prio, default_core = data[0x0E], data[0x0F]
    sysres = struct.unpack_from("<I", data, 0x14)[0]
    stack = struct.unpack_from("<I", data, 0x1C)[0]
    aci = struct.unpack_from("<I", data, 0x70)[0]
    prog = struct.unpack_from("<Q", data, aci + 0x10)[0]
    sac_off, sac_sz = struct.unpack_from("<II", data, aci + 0x28)
    kac_off, kac_sz = struct.unpack_from("<II", data, aci + 0x30)
    svcs, pos = [], 0
    while pos < sac_sz:
        c = data[aci + sac_off + pos]
        n = (c & 15) + 1
        svcs.append(data[aci + sac_off + pos + 1:aci + sac_off + pos + 1 + n].decode())
        pos += 1 + n
    core_mask, prio_mask = 0x7, 0
    for i in range(0, kac_sz, 4):
        k = struct.unpack_from("<I", data, aci + kac_off + i)[0]
        if (k & 0xF) == 0x7:
            lo, hi = (k >> 4) & 0x3F, (k >> 10) & 0x3F
            cmin, cmax = (k >> 16) & 0xFF, (k >> 24) & 0xFF
            prio_mask = sum(1 << p for p in range(min(lo, hi), max(lo, hi) + 1))
            core_mask = sum(1 << c for c in range(cmin, cmax + 1))
    return dict(program_id=prog, main_priority=main_prio, main_core=default_core, stack=stack,
                sysres=sysres, core_mask=core_mask, prio_mask=prio_mask, services=svcs)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("gamedata")
    ap.add_argument("out")
    ap.add_argument("--romfs-json")
    ap.add_argument("--native-src", help="pasta native do T2 (para listar NI_ usados)")
    a = ap.parse_args()
    gd, out = Path(a.gamedata), Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    nso = gd / "nso"

    images, ranges, shas = [], {}, {}
    base = BASE
    for mod in ORDER:
        info = json.loads((nso / f"{mod}.json").read_text())
        seg = info["segments"]
        start = base
        for name, perm, state in (("text", 5, 3), ("rodata", 1, 3), ("data", 3, 4)):
            raw = (nso / f"{mod}.{name}").read_bytes()
            off = seg[name]["mem_offset"]
            if name == "data":
                msize = rnd(off + len(raw) + info["bss_size"]) - off
            else:
                nxt = seg["rodata" if name == "text" else "data"]["mem_offset"]
                msize = nxt - off
                assert msize == rnd(len(raw)), (mod, name, hex(msize), hex(len(raw)))
            fn = f"{mod}.{name}.seg"
            (out / fn).write_bytes(raw)
            shas[fn] = hashlib.sha256(raw).hexdigest()
            images.append((fn, start + off, len(raw), msize, perm, state))
        end = images[-1][1] + images[-1][3]
        ranges[mod] = (start, end - start)
        base = end

    lines = ["/* GERADO por scripts/prepare_tl2.py (torchlight2-nx) - nao editar. Modulos originais, sem patch. */",
             "static const struct image_segment images[] = {"]
    for fn, b, fs, ms, p, s in images:
        lines.append(f'    {{"{fn}", 0x{b:x}ULL, 0x{fs:x}ULL, 0x{ms:x}ULL, {p}, {s}}},')
    lines.append("};")
    (out / "image_table.h").write_text("\n".join(lines) + "\n")

    npdm = parse_npdm((gd / "exefs" / "main.npdm").read_bytes())
    if a.romfs_json:
        rj = json.loads(Path(a.romfs_json).read_text())
        romfs_size = rj["size"]
    else:
        romfs_size = 0
    sdk_base = ranges["sdk"][0]
    c = f"""/* GERADO por scripts/prepare_tl2.py (torchlight2-nx) - nao editar. */
#ifndef MEGAMAN_LC2_CONTRACT_H
#define MEGAMAN_LC2_CONTRACT_H
#define TL2_TITLE "Torchlight-II-Switch-010090400D366000-v327680 sdk=8.2.0"
#define LC2_PROGRAM_ID 0x{npdm['program_id']:016x}ULL
#define LC2_ALLOWED_CORE_MASK 0x{npdm['core_mask']:x}ULL
#define LC2_ALLOWED_PRIORITY_MASK 0x{npdm['prio_mask']:016x}ULL
#define LC2_MAIN_CORE {npdm['main_core']}U
#define LC2_MAIN_PRIORITY {npdm['main_priority']}U
#define LC2_MAIN_STACK_SIZE 0x{npdm['stack']:x}ULL
#define LC2_SYSTEM_RESOURCE_SIZE 0x{npdm['sysres']:x}ULL
#define LC2_RTLD_BASE 0x{ranges['rtld'][0]:x}ULL
#define LC2_RTLD_IMAGE_SIZE 0x{ranges['rtld'][1]:x}ULL
#define LC2_MAIN_BASE 0x{ranges['main'][0]:x}ULL
#define LC2_MAIN_IMAGE_SIZE 0x{ranges['main'][1]:x}ULL
#define LC2_SDK_BASE 0x{ranges['sdk'][0]:x}ULL
#define LC2_SDK_IMAGE_SIZE 0x{ranges['sdk'][1]:x}ULL
#define LC2_SUBSDK0_BASE 0x{ranges['subsdk0'][0]:x}ULL
#define LC2_SUBSDK0_IMAGE_SIZE 0x{ranges['subsdk0'][1]:x}ULL
#define LC2_RTLD_SHA256 "{shas['rtld.text.seg']}"
#define LC2_SDK_SHA256 "{shas['sdk.text.seg']}"
#define LC2_ROMFS_SHA256 "built-by-romfs_build.py"
#define ROMFS_SECTION_NAME "romfs.section"
#define ROMFS_SECTION_SIZE {romfs_size}ULL
#define ROMFS_OFFSET 0ULL
#define ROMFS_SIZE {romfs_size}ULL
static const char *const allowed_services[] = {{
{chr(10).join(f'    "{s}",' for s in npdm['services'])}
}};
#endif
"""
    (out / "megaman_lc2_contract.h").write_text(c)

    # Contrato gráfico: opcodes conferidos no sdk original
    img, _ = nsosyms.load_image(nso, "sdk")
    syms = {s["name"]: s["value"] for s in nsosyms.dynsyms(img) if s["value"]}
    pins = {}
    for k, (sym, off) in SDK_PINS.items():
        off = syms[sym] if sym else off
        pins[k] = (sdk_base + off, struct.unpack_from("<I", img, off)[0])
    assert syms["nvnBootstrapLoaderInternal"] and struct.unpack_from("<I", img, syms["nvnBootstrapLoaderInternal"] + 8)[0] >> 26 == 5
    assert pins["LOOKUP"][1] & 0x9F000000 == 0x90000000, "LOOKUP deve começar com adrp"
    g = ["/* GERADO por scripts/prepare_tl2.py (torchlight2-nx) - nao editar. SDK 8.2.0 nvn. */",
         "#ifndef MEGAMAN_GRAPHICS_CONTRACT_H", "#define MEGAMAN_GRAPHICS_CONTRACT_H"]
    for k, (pc, op) in pins.items():
        g.append(f"#define LC2_GRAPHICS_{k}_PC 0x{pc:x}ULL")
        g.append(f"#define LC2_GRAPHICS_{k}_OPCODE 0x{op:08x}U")
    g.append(f"#define LC2_NVN_LOOKUP_POINTER 0x{sdk_base + SDK_LOOKUP_SLOT:x}")
    g.append("#endif")
    (out / "megaman_graphics_contract.h").write_text("\n".join(g) + "\n")

    # Tabela NVN: nomes usados pelo fonte (obrigatórios) + auxiliares puros que o jogo carrega
    rod = (nso / "main.rodata").read_bytes()
    game = sorted(set(m.decode() for m in re.findall(rb"(nvn[A-Z][A-Za-z0-9]+)", rod)))
    used = set()
    if a.native_src:
        for p in Path(a.native_src).glob("*.[hcS]"):
            used |= set(re.findall(r"NI_(nvn[A-Za-z0-9]+)", p.read_text(errors="replace")))
    helpers = sorted(n for n in game if n not in used and PURE.search(n))
    extra = sorted(n for n in TL2_EXTRA if n in game and n not in used)
    names = sorted(used) + helpers + extra
    (out / "nvn_entries.inc").write_text("".join(f"NVN_ENTRY({n},{i + 1})\n" for i, n in enumerate(names)))
    (out / "nvn_state_helpers.inc").write_text("".join(f"NVN_STATE_HELPER({n})\n" for n in helpers))
    missing = [n for n in game if n not in names and n != "nvnBootstrapLoader"]
    (out / "nvn_unrouted.txt").write_text("\n".join(missing) + "\n")
    print(f"TL2 contrato: {out}  modulos={', '.join(f'{m}@{ranges[m][0]:#x}+{ranges[m][1]:#x}' for m in ORDER)}")
    print(f"  pins: " + " ".join(f"{k}={pc:#x}/{op:08x}" for k, (pc, op) in pins.items()))
    print(f"  NVN: jogo={len(game)} tabela={len(names)} (fonte={len(used)} puros={len(helpers)}) sem rota={len(missing)}")
    print(f"  npdm: {json.dumps({k: (hex(v) if isinstance(v, int) else v) for k, v in npdm.items() if k != 'services'})}")
    print(f"  romfs_size={romfs_size}")


if __name__ == "__main__":
    main()

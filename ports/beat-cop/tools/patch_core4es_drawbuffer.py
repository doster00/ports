"""Gera libGL.so.1 da core4es (Westonpack weston_pkg_0.2) com glDrawBuffer virando no-op.

Na core4es de abr/2025 o glDrawBuffer é stub: puts("Stub3"); exit(1). O exit derruba o jogo Unity
com threads vivas ("pure virtual method called"). Aqui a 1.ª instrução vira `ret`.

uso: python patch_core4es_drawbuffer.py <core4es_glxpass/libGL.so original> <saida/libGL.so.1>
Original esperado: sha256 c7d8e37d6a3a03b1...; saída: 22db26f93c72fb73...
Requer pyelftools. Não distribuir a lib gerada fora do PortMaster sem ver a licença do Westonpack.
"""
import hashlib
import sys

from elftools.elf.elffile import ELFFile

src, dst = sys.argv[1:3]
data = bytearray(open(src, "rb").read())
elf = ELFFile(open(src, "rb"))
sym = next(s for s in elf.get_section_by_name(".dynsym").iter_symbols() if s.name == "glDrawBuffer")
va = sym["st_value"]
off = next(va - s["p_vaddr"] + s["p_offset"] for s in elf.iter_segments()
           if s["p_type"] == "PT_LOAD" and s["p_vaddr"] <= va < s["p_vaddr"] + s["p_filesz"])
assert data[off:off + 4] == bytes.fromhex("fd7bbfa9"), "glDrawBuffer não é o stub esperado"
data[off:off + 4] = bytes.fromhex("c0035fd6")  # ret
open(dst, "wb").write(data)
print("glDrawBuffer @", hex(va), "->", dst, hashlib.sha256(data).hexdigest()[:16])

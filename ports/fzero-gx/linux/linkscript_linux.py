"""Linker script do Linux para o jogo: o padrão do ld (ld --verbose) com as seções .fzgx_rel_<módulo>_data/_bss
que o game_archive.py põe no script do libnx (OSLink restaura a faixa a cada entrada do módulo) e
__got_start__/__got_end__ em volta da GOT (guarda de GOT do game_run.c).
Uso: linkscript_linux.py <ld> <archive name> <dir com objetos rel__*.o> <saída>"""
import re, subprocess, sys
from pathlib import Path
ld, arname, objdir, out = sys.argv[1], sys.argv[2], Path(sys.argv[3]), Path(sys.argv[4])
txt = subprocess.run([ld, "--verbose"], capture_output=True, text=True).stdout
txt = txt.split("=" * 50)[1].strip()
modules = sorted({p.name.split("__")[1] for p in objdir.glob("rel__*.o")} - {"main_rel", "sample"})
def secs(kind, name, inputs):
    r = []
    for m in modules:
        r += [f"  .fzgx_rel_{m}_{name} : ALIGN(16)", "  {", f"    fzgx_{kind}_{m}_start = .;",
              f"    *{arname}:rel__{m}__*.o({inputs})", "    . = ALIGN(16);", f"    fzgx_{kind}_{m}_end = .;", "  }"]
    return "\n".join(r) + "\n"
for pat, block in ((r"\n  \.data +:\n", secs("reldata", "data", ".data .data.*")),
                   (r"\n  \.bss +:\n", secs("relbss", "bss", ".bss .bss.* COMMON"))):
    mt = list(re.finditer(pat, txt))
    if len(mt) != 1: sys.exit(f"anchor {pat!r}: {len(mt)} matches")
    txt = txt[:mt[0].start()] + "\n" + block + txt[mt[0].start():]
mt = list(re.finditer(r"\n  \.got +: \{ ([^}]*)\}", txt))
if len(mt) != 1: sys.exit(f".got: {len(mt)} matches")
txt = txt[:mt[0].start()] + "\n  .got : { __got_start__ = .; " + mt[0].group(1) + " __got_end__ = .; }" + txt[mt[0].end():]
out.write_text(txt + "\n")
print(f"{out}: {len(modules)} módulos")

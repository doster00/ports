#!/usr/bin/env python3
"""Converte os shaders do jogo que o GLES 3.0 não compila: GLSL 450 -> SPIR-V (glslangValidator) -> ESSL 300 (spirv-cross).

Uso: shaders.py <pasta com *.frag/*.vert do AGG_SHADER_DUMP> <pasta de saída (data/shaders)>
A saída deriva do jogo do usuário: fica local, nunca vai no pacote."""
import subprocess, sys, tempfile
from pathlib import Path
src, out = Path(sys.argv[1]), Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
HEAD = "#version 300 es\nprecision highp float;\nprecision highp int;\n"
bad = 0
for f in sorted([*src.glob("????????????????.frag"), *src.glob("????????????????.vert")]):
    t = f.read_text()
    assert t.startswith(HEAD), f
    with tempfile.TemporaryDirectory() as d:
        g, spv, es = Path(d) / f"s{f.suffix}", Path(d) / "s.spv", Path(d) / f"o{f.suffix}"
        g.write_text("#version 450\n" + t[len(HEAD):])
        for cmd in (["glslangValidator", "-G", "--aml", "--amb", "-o", spv, g],
                    ["spirv-cross", spv, "--es", "--version", "300", "--output", es], ["glslangValidator", es]):
            r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
            if r.returncode:
                print("FALHOU", f.name, cmd[0], (r.stdout + r.stderr)[:600]); bad += 1; break
        else:
            e = es.read_text().replace("precision mediump float;", "precision highp float;")
            (out / f"{f.stem}.glsl").write_text(e, newline="\n")
            print("ok", f.name, len(e))
sys.exit(1 if bad else 0)

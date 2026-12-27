#!/usr/bin/env python3
"""Fase 2 (item 3): o mesmo programa desktop do tools/play.py (host D3D9 in-process com SDL2 +
OpenGL), mas para aarch64 Linux glibc (Debian trixie), sem mexer no checkout upstream.

Rodar de ~/work/psychonauts-nx com PYTHONPATH=.:build/recomp-deps e A64_SYSROOT apontando para
o sysroot trixie arm64 com SDL2/FFmpeg. Usa os objetos aarch64 do whole-game já traduzidos
(aarch64-linux-gnu-gcc), compila o host gráfico (C com o gcc cruzado + headers do sysroot; C++ com
clang++ --sysroot) e liga dinamicamente com clang + lld contra o sysroot (glibc 2.41, libstdc++ 14).
"""
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path.cwd()
SYSROOT = Path(os.environ.get("A64_SYSROOT", str(Path.home() / "work/sysroot-trixie-arm64-psy")))
WRAP = ROOT / "build/a64-gpu/a64cc"
TARGET = "aarch64-linux-gnu"


def write_wrapper():
    """Compilar (-c/-M/-E/-print-*) = gcc cruzado; ligar = clang + lld no sysroot trixie."""
    WRAP.parent.mkdir(parents=True, exist_ok=True)
    WRAP.write_text(f"""#!/bin/sh
for a in "$@"; do case "$a" in -c|-M|-MM|-E|-print-prog-name=*|-dumpversion) exec aarch64-linux-gnu-gcc "$@";; esac; done
exec clang --target={TARGET} --sysroot={SYSROOT} -fuse-ld=lld "$@"
""")
    WRAP.chmod(0o755)


def pkg(*names):
    env = dict(os.environ, PKG_CONFIG_SYSROOT_DIR=str(SYSROOT), PKG_CONFIG_PATH="",
               PKG_CONFIG_LIBDIR=f"{SYSROOT}/usr/lib/{TARGET}/pkgconfig:{SYSROOT}/usr/share/pkgconfig")
    c = subprocess.run(["pkg-config", "--cflags", *names], env=env, capture_output=True, text=True, check=True).stdout.split()
    l = subprocess.run(["pkg-config", "--libs", *names], env=env, capture_output=True, text=True, check=True).stdout.split()
    return c, l


def main():
    write_wrapper()
    from tools.pipeline import arm64_audit as A
    from tools.validation import validate_sh2_calls as VS
    from tools.validation import validate_manifest as VM
    from tools.graphics import native_host as N
    import hashlib

    original = A.target_settings

    def target_settings(target):
        if target != "aarch64":
            return original(target)
        return str(WRAP), [*A.FAST_FUNCTIONS, *A.gcc14_flags("aarch64-linux-gnu-gcc")], [], []

    for module in (A, VS, VM):
        module.target_settings = target_settings

    sdl_c, sdl_l = pkg("sdl2")
    ff_c, ff_l = pkg("libavformat", "libavcodec", "libavutil")
    # O gcc cruzado do Ubuntu cai em /usr/include (headers amd64 do host): o host gráfico (C e C++)
    # compila com clang --sysroot, que só enxerga o sysroot trixie.
    cc = ["clang", f"--target={TARGET}", f"--sysroot={SYSROOT}"]
    cxx = ["clang++", f"--target={TARGET}", f"--sysroot={SYSROOT}"]

    def graphics_host_objects(destination, compiler, cflags, target, opt):
        if target != "aarch64":
            raise SystemExit("este script só monta aarch64")
        sources = [*N.host_sources(True), *N.video_sources(True)]
        folders = [N.D3D9, N.SHADERS, N.SHADERS / "vendor", N.VIDEO]
        inputs = [(str(p.relative_to(VS.V.ROOT)), VS.V.digest(p)) for folder in folders
                  for p in sorted(folder.iterdir()) if p.suffix in (".c", ".cpp", ".h")]
        objects = []
        for source in sources:
            obj = destination / ("d3d9-%s-%s-%s-gpu.o" % (source.stem, target, opt))
            if source.suffix == ".cpp":
                args = [*cxx, *N.CXX_FLAGS, "-O2", "-c", str(source), "-o", str(obj)]
            elif source.parent == N.VIDEO:
                args = [*cc, "-std=c11", *cflags, "-" + opt, "-Wall", "-Wextra", *ff_c, "-c", str(source), "-o", str(obj)]
            else:
                args = [*cc, "-std=c11", *cflags, "-" + opt, "-Wall", "-Wextra", *sdl_c, "-c", str(source), "-o", str(obj)]
            key = hashlib.sha256(json.dumps([args, inputs]).encode()).hexdigest()
            stamp = obj.with_suffix(".key")
            if not obj.exists() or not stamp.exists() or stamp.read_text() != key:
                VS.V.command(args, destination, timeout=300)
                stamp.write_text(key)
            objects.append(obj)
        return objects, [*sdl_l, "-lstdc++", *ff_l, "-lpthread"], False

    VS.graphics_host_objects = graphics_host_objects

    whole = ROOT / "build/game-code/whole-game-program"
    os.environ["PSYCHONAUTS_WHOLE_GAME"] = str(whole)
    os.environ["PSYCHONAUTS_GAME_PROGRAM"] = "1"
    os.environ["PSYCHONAUTS_HEADLESS"] = "0"
    os.environ.pop("PSYCHONAUTS_SOUND_DLLS", None)
    from inspect import signature
    from tools.contracts.startup_fixture import get
    from tools.pipeline import function_manifest, game_state
    from tools.pipeline.automatic_startup import prepare
    import tools.play as P
    profile = json.loads(P.PROFILE.read_text())
    budgets = dict(profile["budgets"], timing_profile=profile["timing_profile"], continue_crt=True,
                   steam_profile="client-unavailable", window_profile="creation-v1", advance_mul=True,
                   engine_services=True, directory_services=True,
                   extra_roots=tuple(int(a, 0) for a in profile["extra_roots"]),
                   indirect_edges=profile["indirect_edges"])
    for key in signature(prepare).parameters:
        if key in profile and key not in budgets:
            budgets[key] = profile[key]
    contract, plan, path, code, instructions = get(1648, budgets)
    contract.config()
    case = contract.make_case(0)
    case["volume_geometry"] = contract.volume_geometry
    vector = contract.make_vector(case, 0)
    game_state.write(path.parent, contract.process(), vector, contract.services(case, 0), VM.K.CRT_HANDOFF)
    VM.build(function_manifest.load(path), plan["group"], target="aarch64")
    for opt in ("O0", "O2"):
        print(path.parent / A.binary_name(opt, "aarch64"))
    return 0


if __name__ == "__main__":
    sys.exit(main())

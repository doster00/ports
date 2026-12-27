"""compile_game.py do FZeroGX-nx com GCC do Linux (aarch64 ou host), sem alterar o original."""
import os, sys
from pathlib import Path
SRC = Path(os.environ.get("FZ_SRC", str(Path.home() / "fzerogx/src")))
sys.path.insert(0, str(SRC / "src/tools"))
import compile_game as cg  # noqa: E402
cg.GCC = Path(os.environ.get("FZ_CC", "/usr/bin/aarch64-linux-gnu-gcc"))
_orig = cg.gcc_flags
DROP = {"-mtp=soft", "-D__SWITCH__", "-march=armv8-a+crc+crypto", "-mtune=cortex-a57"}
def flags(decomp, include):
    f = [x for x in _orig(decomp, include) if x not in DROP]
    if "aarch64" in str(cg.GCC):
        f += ["-march=armv8-a"]
    return f + ["-D__LINUX_PORT__", "-fPIC"]
cg.gcc_flags = flags
sys.exit(cg.main())

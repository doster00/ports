"""link_game.py / game_archive.py do FZeroGX-nx com binutils do Linux, sem alterar os originais.
Uso: tools_linux.py link|archive <args do script original>; FZ_PREFIX = prefixo (ex. aarch64-linux-gnu- ou vazio)."""
import os, sys, subprocess
from pathlib import Path
SRC = Path(os.environ.get("FZ_SRC", str(Path.home() / "fzerogx/src")))
sys.path.insert(0, str(SRC / "src/tools"))
PFX = os.environ.get("FZ_PREFIX", "")
which = sys.argv.pop(1)
if which == "link":
    import link_game as m
    m.NM = Path(subprocess.run(["which", PFX + "nm"], capture_output=True, text=True).stdout.strip())
    m.GCC = Path(subprocess.run(["which", PFX + "gcc"], capture_output=True, text=True).stdout.strip())
else:
    import game_archive as m
sys.exit(m.main())

"""Add the evdev exit hotkey to a generated Bō package."""

import sys
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile


LAUNCHER = "Bo - Path of the Teal Lotus.sh"
WATCHER = "boteallotus/exitwatch.py"
HOTKEY = '$GPTOKEYB2 "ua_host" -c "$GAMEDIR/boteallotus.ini" &   # exit hotkey only'
REPLACEMENT = '''# Read Select + Start directly from evdev, independently of the SDL mapping.
if command -v python3 >/dev/null 2>&1 && [ -r "$GAMEDIR/exitwatch.py" ]; then
  python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" ua_host &
  exitwatch_pid=$!
  trap 'kill "$exitwatch_pid" 2>/dev/null; wait "$exitwatch_pid" 2>/dev/null; pmhwdec_restore; pm_message_end' EXIT
else
  $GPTOKEYB2 "ua_host" -c "$GAMEDIR/boteallotus.ini" &
fi'''


def main():
    package, watcher, update = map(Path, sys.argv[1:])
    temporary = package.with_suffix(".tmp")
    try:
        with ZipFile(package) as original, ZipFile(temporary, "w", ZIP_DEFLATED) as patched:
            launcher = original.read(LAUNCHER).decode("utf-8")
            if launcher.count(HOTKEY) != 1 or WATCHER in original.namelist():
                raise ValueError("Launcher gerado fora do formato esperado")
            launcher = launcher.replace(HOTKEY, REPLACEMENT).encode("utf-8")
            for entry in original.infolist():
                patched.writestr(entry, launcher if entry.filename == LAUNCHER else original.read(entry))
            patched.write(watcher, WATCHER)
        with ZipFile(update, "w", ZIP_DEFLATED) as patch:
            patch.writestr(LAUNCHER, launcher)
            patch.write(watcher, WATCHER)
        temporary.replace(package)
    finally:
        temporary.unlink(missing_ok=True)


if __name__ == "__main__":
    main()

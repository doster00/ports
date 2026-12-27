"""Join the pmjs web layer (unmodified, from its checkout) with this port's scripts.

usage: build-bootstrap.py <pmjs checkout or share/pmjs> <output.js>
"""
import json
import pathlib
import sys

PMJS_MODULES = """
js/pmjs-core/config.js js/pmjs-core/optimizations.js js/pmjs-core/compatibility.js
js/pmjs-core/methods.js js/pmjs-rpgmaker/lifecycle.js
js/pmjs-web/runtime.js js/pmjs-web/scheduler.js js/pmjs-web/events.js js/pmjs-web/storage.js
runner/filesystem/file-overrides.cjs js/pmjs-web/filesystem.js js/pmjs-web/fonts.js
js/pmjs-web/modules.js js/pmjs-web/canvas.js js/pmjs-web/text-measurement-cache.js
js/pmjs-web/dialogs.js js/pmjs-web/object-urls.js js/pmjs-web/images.js js/pmjs-web/elements.js
js/pmjs-web/video-element.js js/pmjs-web/image-element.js js/pmjs-web/document.js
js/pmjs-web/script-loader.js js/pmjs-web/requests.js js/pmjs-web/fallback-font.js
js/pmjs-rpgmaker/native-audio.js
""".split()
PORT_MODULES = ["audio.js", "dom.js", "gles-canvas.js", "measure.js", "boot.js"]

pmjs, output = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
port = pathlib.Path(__file__).resolve().parent.parent / "src" / "js"
config = {"title": "CrossCode", "nwVersion": "0.35.5"}
parts = [f"globalThis.PMJS_GAME_CONFIG = {json.dumps(config)};"]
for base, names in ((pmjs, PMJS_MODULES), (port, PORT_MODULES)):
    for name in names:
        source = (base / name).read_text(encoding="utf-8").rstrip()
        # One shared script scope, as pmjs's own bundler does.
        parts.append(f"// BEGIN {name}\n{source}\n// END {name}")
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text("\n".join(parts) + "\n", encoding="utf-8", newline="\n")
print(f"{output}: {output.stat().st_size} bytes, {len(parts) - 1} modules")

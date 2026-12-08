"""Build an initial NextOS runtime for the supplied Absolum Switch v655360 dump."""
import sys
from pathlib import Path

import build
import prepare

PORT = Path(__file__).resolve().parents[1]
MAIN_BUILD_ID = "9f578be276d7695a02e1560a690d8d534d92e602"


def main():
    exefs = Path(sys.argv[1])
    module = prepare.swpkg.parse_nso(exefs / "main")
    if module["build_id"] != MAIN_BUILD_ID:
        raise SystemExit(f"Unexpected main build ID: {module['build_id']}")

    # Absolum puts the media module before the EGL module in the ExeFS.
    prepare.GFX = "subsdk1"
    prepare.NV = prepare.NV[:6]
    prepare.AGG_TARGETS = {}
    # Use only entry points implemented by the base runtime.
    prepare.EGL_GL.remove("eglReleaseThread")
    prepare.main()

    build.GUEST = PORT / "build/guest"
    build.STAGE = PORT / "build/native"
    build.LINK = PORT / "build/link"
    build.SYSINC = PORT / "build/sysinc"
    build.OUT = PORT / "build/bin/absolum-nx"
    build.PATCHES = build.PATCHES[:2]
    if build.main():
        raise SystemExit("Failed to build Absolum runtime")


if __name__ == "__main__":
    main()

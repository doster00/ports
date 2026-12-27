"""Download official Unity installers with bounded HTTP range requests."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from urllib.request import Request, urlopen
import os
import time

BASE = "https://download.unity3d.com/download_unity/fb119bb0b476/"
FILES = (
    ("TargetSupportInstaller/UnitySetup-Android-Support-for-Editor-2022.3.0f1.exe", 460351568),
    ("Windows64EditorInstaller/UnitySetup64-2022.3.0f1.exe", 2589331112),
)
OUTPUT = Path(__file__).resolve().parents[1] / "donors" / "installers"
CHUNK = 16 * 1024 * 1024


def fetch_range(url, start, end):
    for attempt in range(3):
        try:
            request = Request(url, headers={"Range": f"bytes={start}-{end}"})
            with urlopen(request, timeout=25) as response:
                data = response.read(CHUNK + 1)
                expected_range = f"bytes {start}-{end}/"
                if not response.headers.get("Content-Range", "").startswith(expected_range):
                    raise OSError("Unexpected Content-Range")
                if len(data) != end - start + 1:
                    raise OSError("Incomplete response")
                return data
        except OSError:
            if attempt == 2:
                raise
            time.sleep(attempt + 1)


def download(path, size):
    destination = OUTPUT / Path(path).name
    if destination.is_file() and destination.stat().st_size == size:
        return
    temporary = destination.with_suffix(".part")
    starts = range(0, size, CHUNK)
    with temporary.open("wb") as stream, ThreadPoolExecutor(max_workers=6) as pool:
        for offset in range(0, len(starts), 6):
            batch = starts[offset:offset + 6]
            futures = [
                pool.submit(fetch_range, BASE + path, start, min(start + CHUNK, size) - 1)
                for start in batch
            ]
            for future in futures:
                stream.write(future.result())
            print(f"{destination.name}: {stream.tell()} / {size}", flush=True)
    os.replace(temporary, destination)


if __name__ == "__main__":
    OUTPUT.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(max_workers=len(FILES)) as pool:
        for future in [pool.submit(download, path, size) for path, size in FILES]:
            future.result()

"""Extract the locally rebuilt Nintendo RomFS for the DroidPlay directory mount."""
import struct
import sys
from pathlib import Path

END = 0xFFFFFFFF


def main():
    image, output = map(Path, sys.argv[1:])
    output.mkdir()
    with image.open("rb") as source:
        head, _, _, dirs_at, dirs_size, _, _, files_at, files_size, data_at = struct.unpack("<10Q", source.read(80))
        if head != 80:
            raise ValueError("Unexpected RomFS header")
        source.seek(dirs_at)
        directories = source.read(dirs_size)
        source.seek(files_at)
        files = source.read(files_size)

        def name(table, offset, size):
            result = table[offset:offset + size].decode("utf-8")
            if result in ("", ".", "..") or "/" in result or "\\" in result:
                raise ValueError(f"Invalid RomFS entry: {result!r}")
            return result

        def extract(offset, directory):
            _, sibling, child, file_offset, _, length = struct.unpack_from("<6I", directories, offset)
            if offset:
                directory = directory / name(directories, offset + 24, length)
                directory.mkdir()
            while file_offset != END:
                _, next_file, position, size, _, length = struct.unpack_from("<IIQQII", files, file_offset)
                path = directory / name(files, file_offset + 32, length)
                with path.open("xb") as target:
                    source.seek(data_at + position)
                    while size:
                        block = source.read(min(size, 4 << 20))
                        if not block:
                            raise EOFError(path)
                        target.write(block)
                        size -= len(block)
                file_offset = next_file
            while child != END:
                child = extract(child, directory)
            return sibling

        extract(0, output)


if __name__ == "__main__":
    main()

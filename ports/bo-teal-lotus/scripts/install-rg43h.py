from pathlib import Path
import subprocess
from compression import zstd

port = Path(__file__).resolve().parents[1]
fmod = Path.home() / "Downloads" / "fmodstudioapi20207android.tar.gz"
target = "ark@IP-DO-CONSOLE"
opts = ["-o", "BatchMode=yes", "-o", "StrictHostKeyChecking=yes", "-o", "ConnectTimeout=8"]
stage = "/roms/ports/.boteallotus-transfer"
subprocess.run(["ssh", *opts, target, f"test ! -e /roms/ports/boteallotus && mkdir -p {stage}/boteallotus/gamedata"], check=True)
expected = (
    f"cd {stage} && printf '%s\\n' "
    "'b6eb0591e1fd54f0d552a1c59c1522eee4e0faef5cd2ac88cd0a56ce5df12501  boteallotus.zip' "
    "'c68e618c7296581ccdcbb3887c11a737be989e7591865fa938535a852e414b48  fmodstudioapi20207android.tar.gz' "
    "| sha256sum --check --status"
)
if subprocess.run(["ssh", *opts, target, expected]).returncode:
    subprocess.run(["scp", *opts, "dist/boteallotus.zip", str(fmod), f"{target}:{stage}/"], cwd=port, check=True)
    subprocess.run(["ssh", *opts, target, expected], check=True)
tar = ["tar", "-cf", "-", "-C", str(port / "gamedata"), "Bo_Data"]
extract = ["ssh", *opts, target, f"tar --zstd -xf - -C {stage}/boteallotus/gamedata"]
with subprocess.Popen(tar, stdout=subprocess.PIPE) as source:
    with subprocess.Popen(extract, stdin=subprocess.PIPE) as destination:
        with zstd.ZstdFile(destination.stdin, "w", level=1) as compressed:
            total = 0
            milestone = 512 << 20
            while chunk := source.stdout.read(4 << 20):
                compressed.write(chunk)
                total += len(chunk)
                if total >= milestone:
                    print(f"Lidos {total >> 20} MiB do jogo para transferência.", flush=True)
                    milestone += 512 << 20
        destination.stdin.close()
        if destination.wait():
            raise SystemExit("Falha na extração pelo SSH.")
    if source.wait():
        raise SystemExit("Falha no tar local.")
subprocess.run(["ssh", *opts, target, "bash -s"], input=f"""
set -eu
cd {stage}
unzip -qn boteallotus.zip
test -f boteallotus/gamedata/Bo_Data/globalgamemanagers
test -f boteallotus/gamedata/Bo_Data/Managed/Assembly-CSharp.dll
mv fmodstudioapi20207android.tar.gz boteallotus/gamedata/
sha256sum boteallotus.zip boteallotus/gamedata/fmodstudioapi20207android.tar.gz
du -sh boteallotus/gamedata/Bo_Data
mv -T -n boteallotus /roms/ports/boteallotus
test ! -d boteallotus
test ! -e '/roms/ports/Bo - Path of the Teal Lotus.sh'
mv 'Bo - Path of the Teal Lotus.sh' /roms/ports/
rm boteallotus.zip
cd ..
rmdir {stage}
""".encode(), check=True)

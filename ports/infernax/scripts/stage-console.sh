#!/bin/bash
set -euo pipefail

port=/mnt/d/Projetos/ports/infernax
dump=${DOWNLOADS:-/mnt/c/Downloads}/inf_out
work="$port/build/nvn"
stage="$port/build/console/ports"
archive="$port/build/console/infernax-test-20261205.tar.gz"
performance_asset="$port/build/performance/urp-075/data.unity3d"
expected_asset_hash=e69a944ce6764e21051c5e98d1366286b050a6fe0782c9ed1236871012460d37
test -f "$performance_asset"
test "$(sha256sum "$performance_asset" | cut -d' ' -f1)" = "$expected_asset_hash"
if [[ -e "$stage" && -f "$archive" ]]; then
    echo "Validando staging existente."
elif [[ -e "$stage" || -e "$archive" ]]; then
    echo "Staging parcial detectado; não vou sobrescrevê-lo." >&2
    exit 1
else
    mkdir -p "$stage/infernax/bin" "$stage/infernax/nvn" "$stage/infernax/gamedata"
    cp "$port/port/Infernax.sh" "$stage/"
    cp "$port/build/bin/infernax-nvn" "$stage/infernax/bin/"
    cp -a "$work/patched" "$stage/infernax/nvn/"
    cp -a "$work/spv" "$stage/infernax/nvn/"
    cp -a "$dump/romfs" "$stage/infernax/gamedata/"
    cp "$performance_asset" "$stage/infernax/gamedata/romfs/Data/data.unity3d"
    tar -czf "$archive" --exclude='*data.unity3d.before-urp075' -C "$stage" .
fi
contents="$port/build/console/infernax-test-20261205.contents"
tar -tzf "$archive" > "$contents"
grep -q '^\./Infernax.sh$' "$contents"
grep -q '^\./infernax/gamedata/romfs/Data/data.unity3d$' "$contents"
test "$(grep -c '\.spv$' "$contents")" -eq 5296
! grep -q 'data.unity3d.before-urp075' "$contents"
test "$(sha256sum "$stage/Infernax.sh" | cut -d' ' -f1)" = "$(sha256sum "$port/port/Infernax.sh" | cut -d' ' -f1)"
test "$(sha256sum "$stage/infernax/gamedata/romfs/Data/data.unity3d" | cut -d' ' -f1)" = "$expected_asset_hash"
test "$(tar -xOf "$archive" ./Infernax.sh | sha256sum | cut -d' ' -f1)" = "$(sha256sum "$port/port/Infernax.sh" | cut -d' ' -f1)"
test "$(tar -xOf "$archive" ./infernax/gamedata/romfs/Data/data.unity3d | sha256sum | cut -d' ' -f1)" = "$expected_asset_hash"
sha256sum "$archive"
du -sh "$stage" "$archive"
rm -f "$contents"

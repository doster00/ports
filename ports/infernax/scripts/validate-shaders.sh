#!/bin/bash
set -euo pipefail

port=/mnt/d/Projetos/ports/infernax
work="$port/build/nvn"
expected=5296
mapfile -t shaders < <(find "$work/spv" -maxdepth 1 -type f -name '*.spv' -print | sort)
if (( ${#shaders[@]} != expected )); then
    printf 'Esperados %s shaders SPIR-V, encontrados %s\n' \
        "$expected" "${#shaders[@]}" >&2
    exit 1
fi
printf '%s\0' "${shaders[@]}" | xargs -0 -r -n 1 -P 4 \
    spirv-val --target-env vulkan1.1
sha256sum "${shaders[@]}" > "$work/spv-sha256.txt"
printf 'spirv-val Vulkan 1.1: %s/%s shaders válidos\n' \
    "${#shaders[@]}" "${#shaders[@]}"

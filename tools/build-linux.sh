#!/usr/bin/env bash
set -euo pipefail
shopt -s inherit_errexit

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
compiler=${OPENDMR_CROSS:-"$repo/toolchain/csky-elf/bin/csky-elf-"}
build_home=${OPENDMR_BUILD_DIR:-"$HOME/Work/OpenDMR-build"}
p25_enabled=${P25:-1}
if [[ "$p25_enabled" != 0 && "$p25_enabled" != 1 ]]; then
    printf 'P25 debe ser 0 o 1\n' >&2
    exit 1
fi

if [[ ! -f "$repo/src/Makefile" ]]; then
    printf 'No encontré el Makefile de OpenDMR en %s\n' "$repo" >&2
    exit 1
fi
if [[ ! -x "${compiler}gcc" ]]; then
    printf 'No encontré el compilador en %s\n' "${compiler}gcc" >&2
    exit 1
fi

revision=$(git -C "$repo" rev-parse --short HEAD)
mkdir -p -- "$build_home"
build_home=$(cd -- "$build_home" && pwd)
staging=$(mktemp -d "$build_home/.build-XXXXXXXX")
trap 'rm -rf -- "$staging"' EXIT

dependency() {
    local name=$1 source_file=$2 revision cached url

    if [[ -f "$repo/$name/$source_file" ]]; then
        printf '%s\n' "$repo/$name"
        return
    fi

    revision=$(git -C "$repo" rev-parse --verify ":$name")
    cached="$build_home/dependencies/$name/$revision"
    if [[ ! -f "$cached/$source_file" ]]; then
        url=$(git -C "$repo" config -f .gitmodules --get "submodule.$name.url")
        printf 'Descargando %s en %s\n' "$name" "$revision" >&2
        git init --quiet "$staging/$name"
        git -C "$staging/$name" fetch --quiet --depth 1 "$url" "$revision"
        git -C "$staging/$name" checkout --quiet --detach FETCH_HEAD
        mkdir -p -- "$(dirname -- "$cached")"
        mv -nT -- "$staging/$name" "$cached"
        if [[ ! -f "$cached/$source_file" ]]; then
            printf 'No encontré %s en %s\n' "$source_file" "$cached" >&2
            return 1
        fi
    fi
    printf '%s\n' "$cached"
}

vocoder=$(dependency vocoder c/ambe/ambe_enc.c)
p25=$(dependency p25 c/p25/p25_fec.c)
if [[ "$p25_enabled" == 0 ]]; then
    revision="$revision-nop25"
fi
printf 'Compilando OpenDMR (%s) desde %s\n' "$revision" "$repo"
make -s -C "$repo/src" -j4 \
    "BUILD=$staging/objects" "CROSS=$compiler" \
    "VOCODER=$vocoder/c/ambe" "P25CORE=$p25/c" "P25=$p25_enabled"

output="$build_home/builds/$(date +%Y%m%d-%H%M%S)-$revision-${staging##*-}"
mkdir -p -- "$build_home/builds" "$staging/images"
for artifact in opendmr.bin opendmr_BFUV32.bin opendmr.elf opendmr.map; do
    mv -- "$staging/objects/$artifact" "$staging/images/"
done
mv -T -- "$staging/images" "$output"
printf 'Archivos guardados en %s\n' "$output"

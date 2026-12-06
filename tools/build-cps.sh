#!/usr/bin/env bash
set -euo pipefail

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
build_home=${OPENDMR_BUILD_DIR:-"$HOME/Work/OpenDMR-build"}
source_repo="$build_home/opendmr-cps"
version=v0.14.1
revision=243c8fd3de3c91944afd4631901ff318a2252aec
source_url=https://github.com/va3bpf/opendmr-cps.git

mkdir -p -- "$build_home"
if [[ ! -e "$source_repo" ]]; then
    git clone --depth 1 --branch "$version" -- "$source_url" "$source_repo"
fi
if ! git -C "$source_repo" cat-file -e "$revision^{commit}"; then
    git -C "$source_repo" fetch --depth 1 --no-tags "$source_url" "refs/tags/$version"
    git -C "$source_repo" cat-file -e "$revision^{commit}"
fi

staging=$(mktemp -d "$build_home/.cps-XXXXXXXX")
trap 'rm -rf -- "$staging"' EXIT
git -C "$source_repo" archive "$revision" | tar -x -C "$staging"
git -C "$staging" apply --whitespace=error "$repo/tools/cps/$version-analog-panel.patch"
python3 -B "$staging/build.py"

mkdir -p -- "$build_home/builds"
output="$build_home/builds/opendmr-cps-nahu-$version.html"
{
    cat "$staging/opendmr-cps-debug.html"
    printf '\n<!--\n'
    cat "$staging/LICENSE"
    printf '\n-->\n'
} > "$staging/opendmr-cps-nahu.html"
mv -- "$staging/opendmr-cps-nahu.html" "$output"
printf 'CPS guardado en %s\n' "$output"

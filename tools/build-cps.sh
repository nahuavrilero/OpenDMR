#!/usr/bin/env bash
set -euo pipefail

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
build_home=${OPENDMR_BUILD_DIR:-"$HOME/Work/OpenDMR-build"}
source_repo="$build_home/opendmr-cps"
revision=b0e8e176dccb7a8c8e0008aed1af8fcf9dc73603

mkdir -p -- "$build_home"
if [[ ! -e "$source_repo" ]]; then
    git clone --depth 1 --branch v0.13.1 -- https://github.com/va3bpf/opendmr-cps.git "$source_repo"
fi
if ! git -C "$source_repo" cat-file -e "$revision^{commit}"; then
    printf 'Falta el commit %s del CPS v0.13.1 en %s\n' "$revision" "$source_repo" >&2
    exit 1
fi

staging=$(mktemp -d "$build_home/.cps-XXXXXXXX")
trap 'rm -rf -- "$staging"' EXIT
git -C "$source_repo" archive "$revision" | tar -x -C "$staging"
for change in analog-panel boot-duration responsive-ui ysf ysf-aliases ysf-channel-options callsign-index; do
    git -C "$staging" apply --whitespace=error "$repo/tools/cps/v0.13.1-$change.patch"
done
python3 -B "$staging/build.py"

mkdir -p -- "$build_home/builds"
output="$build_home/builds/opendmr-cps-nahu.html"
{
    cat "$staging/opendmr-cps-debug.html"
    printf '\n<!--\n'
    cat "$staging/LICENSE"
    printf '\n-->\n'
} > "$staging/opendmr-cps-nahu.html"
mv -- "$staging/opendmr-cps-nahu.html" "$output"
printf 'CPS guardado en %s\n' "$output"

#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
case $# in
    1) [[ $1 == --check ]] || exit 1; mode=check ;;
    2) mode=replay ;;
    3) [[ $1 == --interaction ]] || exit 1; shift; mode=interaction ;;
    4) mode=native ;;
    *) echo "Usage: $0 image1 image2 [video1 video2] | --interaction video1 video2 | --check (absolute paths)" >&2; exit 1 ;;
esac
prefix="${WEBP_PREFIX:-$(brew --prefix webp)}"
frameworks=()
for f in $(sed -n 's/^.*for f in \[\(.*\)\]{/\1/p' build.rs | tr -d '"' | tr ',' ' '); do
    frameworks+=(-framework "$f")
done
src="benchmarks/$mode.m"
if [[ $mode == check ]]; then src=tests/media.m; fi
mkdir -p build
tmp=$(mktemp -d "$PWD/build/benchmark.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
xcrun clang -fobjc-arc -fblocks -arch arm64 -std=gnu17 -Os -Wno-deprecated-declarations \
    -mmacosx-version-min=14.0 -I"$prefix/include" "$src" -o "$tmp/run" \
    "$prefix/lib/libwebp.a" "$prefix/lib/libsharpyuv.a" -lsqlite3 "${frameworks[@]}"
if [[ $mode == check ]]; then
    "$tmp/run" "$tmp"
    exit
fi
"$tmp/run" "$tmp" "$@" | jq --arg chip "$(sysctl -n machdep.cpu.brand_string)" \
    --argjson ram "$(sysctl -n hw.memsize)" --arg macOS "$(sw_vers -productVersion)" \
    --arg rev "$(git rev-parse HEAD)" --arg src "$(cat native/Mars.m native/*.inc native/*.h | shasum -a 256 | cut -d' ' -f1)" \
    --arg hashes "$(shasum -a 256 "$@" | cut -d' ' -f1)" \
    '. + {chip:$chip,ram_bytes:$ram,macOS:$macOS,revision:$rev,native_sha256:$src,input_sha256:($hashes|split("\n"))}'

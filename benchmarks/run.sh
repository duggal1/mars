#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $# == 4 ]] || { echo "Usage: $0 image1 image2 video1 video2 (absolute paths)" >&2; exit 1; }
prefix="${WEBP_PREFIX:-$(brew --prefix webp)}"
frameworks=()
for f in $(sed -n 's/^.*for f in \[\(.*\)\]{/\1/p' build.rs | tr -d '"' | tr ',' ' '); do
    frameworks+=(-framework "$f")
done
mkdir -p build
tmp=$(mktemp -d "$PWD/build/benchmark.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
xcrun clang -fobjc-arc -fblocks -arch arm64 -std=gnu17 -Os -Wno-deprecated-declarations \
    -mmacosx-version-min=14.0 -I"$prefix/include" benchmarks/native.m -o "$tmp/run" \
    "$prefix/lib/libwebp.a" "$prefix/lib/libsharpyuv.a" -lsqlite3 "${frameworks[@]}"
"$tmp/run" "$tmp" "$@" | jq --arg chip "$(sysctl -n machdep.cpu.brand_string)" \
    --argjson ram "$(sysctl -n hw.memsize)" --arg macOS "$(sw_vers -productVersion)" \
    --arg rev "$(git rev-parse HEAD)" --arg src "$(cat native/Mars.m native/*.inc native/*.h | shasum -a 256 | cut -d' ' -f1)" \
    --arg hashes "$(shasum -a 256 "$@" | cut -d' ' -f1)" \
    '. + {chip:$chip,ram_bytes:$ram,macOS:$macOS,revision:$rev,native_sha256:$src,input_sha256:($hashes|split("\n"))}'

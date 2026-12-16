#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -O2 -Wall -Wextra -std=c11 -pedantic tests/signals.c -o "$tmp/signals" -lm
"$tmp/signals"
ui/assemble.sh "$tmp/mars.js"
if command -v node >/dev/null;then node --check "$tmp/mars.js";node tests/check.mjs;fi
for s in *.sh ui/*.sh tests/*.sh benchmarks/*.sh web/public/*.sh;do bash -n "$s";done

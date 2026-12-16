#!/bin/bash
# Headless web capture against a local page. Nothing is shown and the Mars library is not used.
# Usage: tests/web.sh [seconds] [minimum fps]
set -euo pipefail
cd "$(dirname "$0")/.."
seconds="${1:-20}" minimum="${2:-45}"
prefix="${WEBP_PREFIX:-$(brew --prefix webp)}"
frameworks=()
for f in $(sed -n 's/^.*for f in \[\(.*\)\]{/\1/p' build.rs | tr -d '"' | tr ',' ' '); do frameworks+=(-framework "$f"); done
mkdir -p build
tmp=$(mktemp -d "$PWD/build/web.XXXXXXXX")
server=
trap '[[ -z "$server" ]] || kill "$server" 2>/dev/null; rm -rf "$tmp"' EXIT
xcrun clang -fobjc-arc -fblocks -arch arm64 -std=gnu17 -Os -Wall -Wno-unused-function -Wno-deprecated-declarations \
    -mmacosx-version-min=14.0 -I"$prefix/include" tests/web.m -o "$tmp/web" \
    "$prefix/lib/libwebp.a" "$prefix/lib/libsharpyuv.a" -lsqlite3 -Wl,-w "${frameworks[@]}"
# http.server looks up the machine's name before it listens, which can take many seconds. A plain TCP server does not.
python3 -u - tests/web >"$tmp/server.log" 2>&1 <<'PY' &
import functools,http.server,socketserver,sys
handler=functools.partial(http.server.SimpleHTTPRequestHandler,directory=sys.argv[1])
server=socketserver.ThreadingTCPServer(("127.0.0.1",0),handler)
server.daemon_threads=True
print("port",server.server_address[1])
server.serve_forever()
PY
server=$!
for _ in $(seq 1 50); do port=$(sed -n 's/^port \([0-9]*\)$/\1/p' "$tmp/server.log" | head -1); [[ -z "$port" ]] || break; sleep 0.1; done
[[ -n "$port" ]] || { echo 'The local test server did not start.' >&2; cat "$tmp/server.log" >&2; exit 1; }
site="http://127.0.0.1:$port/"
mkdir "$tmp/library" "$tmp/crash" "$tmp/home"
export CFFIXED_USER_HOME="$tmp/home" # credentials and settings stay out of the real home folder
"$tmp/web" "$tmp/library" "$site" check "$seconds" "$minimum"
# Force quit while recording. Chrome must exit on its own and the next launch must remove its profile.
group=$("$tmp/web" "$tmp/crash" "$site" crash 2>/dev/null || true)
if [[ "$group" =~ ^[0-9]+$ ]]; then
    for _ in $(seq 1 50); do pgrep -g "$group" >/dev/null || break; sleep 0.1; done
    if pgrep -g "$group" >/dev/null; then echo 'Chrome survived a Mars force quit.' >&2; kill -9 "-$group"; exit 1; fi
    rm -f "$tmp"/crash/bench.sqlite*
    "$tmp/web" "$tmp/crash" "$site" sweep
    echo 'Force quit and profile sweep passed.'
fi

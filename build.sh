#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PATH="$HOME/.cargo/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
if [[ $(uname -s) != Darwin || $(uname -m) != arm64 ]]; then
  echo "Use an Apple silicon Mac running macOS 14 or later." >&2
  exit 1
fi
xcrun --find clang >/dev/null || { echo 'Run xcode-select --install first.'; exit 1; }
if ! command -v cargo >/dev/null || ! command -v rustc >/dev/null; then
  echo "Rust is required. Install it with brew install rust"; exit 1
fi
export MACOSX_DEPLOYMENT_TARGET=14.0
prefix="${WEBP_PREFIX:-$(brew --prefix webp 2>/dev/null || true)}"
if [[ ! -f "$prefix/lib/libwebp.a" || ! -f "$prefix/lib/libsharpyuv.a" ]]; then
  echo "Install static WebP with brew install webp or specify WEBP_PREFIX.";exit 1
fi
mkdir -p build/lib build/branding
export MARS_LIB="$PWD/build/lib"
rm -f "$MARS_LIB/libwebp.a" "$MARS_LIB/libsharpyuv.a"
cp "$prefix/lib/libwebp.a" "$prefix/lib/libsharpyuv.a" "$MARS_LIB/"
./tests/check.sh
xcrun clang -fobjc-arc -fblocks -arch arm64 -std=gnu17 -Os -fvisibility=hidden -Wno-deprecated-declarations -mmacosx-version-min=14.0 -I"$prefix/include" -c native/Mars.m -o build/Mars.o
xcrun libtool -static -o "$MARS_LIB/libmarsnative.a" build/Mars.o
cargo test --release
cargo build --release
tmp=$(mktemp -d "$PWD/build/mars.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
app="$tmp/Mars.app"
res="$app/Contents/Resources"
exe="$app/Contents/MacOS/mars"
mkdir -p "$res/ui/vendor" "$app/Contents/MacOS"
cp Info.plist "$app/Contents/"
cp target/release/mars "$exe"
cp ui/index.html ui/mark.svg ui/*.css "$res/ui/"
cp ui/vendor/* "$res/ui/vendor/"
cp Mars.icns "$res/"
cp NOTICE.md LICENSE "$res/"
./ui/assemble.sh "$res/ui/bundle.js"
# Download only provider brand images. No executable UI code comes from the CDN.
brand(){
  local f="build/branding/$1.png" model="$2" path
  if [[ ! -s "$f" ]]; then
    for path in "1.97.1/dark/$model-color" "latest/dark/$model-color" "latest/dark/$model"; do
      if curl --max-time 18 --proto '=https' --proto-redir '=https' -fsSL "https://cdn.jsdelivr.net/npm/@lobehub/icons-static-png@$path.png" -o "$tmp/logo" && file "$tmp/logo"|grep -q 'PNG image'; then
        cp "$tmp/logo" "$f";break
      fi
    done
  fi
  if [[ ! -s "$f" ]]; then
    echo "Could not fetch $1 brand image. Using the installed app icon if available."
    if [[ -d "/Applications/$3.app" ]]; then
      local icon
      icon=$(find "/Applications/$3.app/Contents/Resources" -maxdepth 1 -name '*.icns' -print -quit)
      [[ -z "$icon" ]] || sips -s format png -Z 128 "$icon" --out "$f" >/dev/null
    fi
  fi
  if [[ -s "$f" ]]; then cp "$f" "$res/ui/vendor/$1.png"; else echo "No brand image for $1. The name will still appear.";fi
}
brand codex codex Codex
brand claude claudecode Claude
plutil -lint "$app/Contents/Info.plist"
ident="${MARS_IDENTITY:-}"
# Keep one signer across builds so macOS keeps the Screen Recording grant.
if [[ -z "$ident" ]]; then ids=$(security find-identity -p codesigning || true); for n in "Mars Release Signing" "Mars Local Development"; do if [[ "$ids" == *"\"$n\""* ]]; then ident="$n";break;fi;done; fi
codesign --force --sign "${ident:--}" "$app"
codesign --verify --strict "$app"
bytes=$(stat -f '%z' "$exe")
total=$(find "$app" -type f -exec stat -f '%z' {} + | awk '{n+=$1}END{print n}')
printf 'Signed executable %s bytes\nComplete bundle %s bytes\n' "$bytes" "$total" | tee build/size.txt
if (( bytes >= 3000000 )); then
  echo 'Release stopped. Signed executable must be smaller than 3,000,000 bytes.' >&2;exit 1
fi
"$exe" tools >/dev/null
./tests/handshake.sh "$exe"
./tests/setup.sh "$exe"
if [[ -d build/Mars.app ]]; then mv build/Mars.app "$tmp/previous.app";fi
mv "$app" build/
echo "Built $PWD/build/Mars.app"

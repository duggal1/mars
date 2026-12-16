#!/bin/bash
# Runs the website installer against a local release in temporary folders. Never touches the installed app.
set -euo pipefail
cd "$(dirname "$0")/.."
app="${1:-build/Mars.app}"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/stage" "$tmp/release" "$tmp/home"
export HOME="$tmp/home" MARS_APP_DIR="$tmp/Apps with space" MARS_RELEASES="file://$tmp/release"
dest="$MARS_APP_DIR/Mars.app" zip=Mars-macOS-arm64.zip
pack(){ rm -f "$tmp/release/$zip";ditto -c -k --norsrc "$tmp/stage" "$tmp/release/$zip";(cd "$tmp/release" && shasum -a 256 "$zip" > SHA256SUMS); }
fails(){ if bash "$1" >"$tmp/out" 2>&1;then echo "Installer accepted: $2" >&2;exit 1;fi;grep -q "$3" "$tmp/out" || { cat "$tmp/out" >&2;exit 1; }; }
ditto "$app" "$tmp/stage/Mars.app";pack
# Local and pull request builds are not signed with the release key, so the real script must refuse them.
if ! codesign --verify -R="$(sed -n "s/^requirement='\(.*\)'$/\1/p" web/public/install.sh)" "$app" 2>/dev/null;then fails web/public/install.sh 'another signing key' 'release key';fi
[[ ! -e "$dest" ]]
# Everything after this accepts the signature this build has.
sed "s/^requirement=.*/requirement='identifier \"io.mars.media\"'/" web/public/install.sh > "$tmp/install.sh"
bash "$tmp/install.sh" | grep -q 'Authorize & Connect'
cmp "$app/Contents/MacOS/mars" "$dest/Contents/MacOS/mars"
codesign --verify --strict --deep "$dest"
if xattr -r "$dest" | grep -q com.apple.quarantine;then echo 'The installed app is quarantined.' >&2;exit 1;fi
"$HOME/.local/bin/mars" tools | grep -q '"record"'
bash < "$tmp/install.sh" | grep -q 'mars setup codex claude' # an update, piped the way users run it
[[ $(ls -A "$MARS_APP_DIR") == Mars.app ]]
echo damage >> "$tmp/release/$zip";fails "$tmp/install.sh" 'a damaged download' 'damaged'
echo changed >> "$tmp/stage/Mars.app/Contents/Resources/NOTICE.md";pack;fails "$tmp/install.sh" 'a modified app' 'release key'
rm "$tmp/release/$zip";fails "$tmp/install.sh" 'a missing download' 'download failed'
"$HOME/.local/bin/mars" tools >/dev/null # failures leave the working copy alone
mkdir -p "$tmp/Other/Mars.app/Contents";MARS_APP_DIR="$tmp/Other" fails "$tmp/install.sh" 'replacing another app' 'different app'
echo 'Website installer tests passed.'

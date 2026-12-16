#!/bin/bash
# Installs or updates Mars on an Apple silicon Mac.
#   curl -fsSL https://duggal1.github.io/mars/install.sh | bash
# It downloads the latest GitHub release, checks its checksum and signing key, and puts Mars in Applications.
# Nothing needs an administrator password. Source: https://github.com/duggal1/mars
set -euo pipefail
releases="${MARS_RELEASES:-https://github.com/duggal1/mars/releases/latest/download}"
requirement='identifier "io.mars.media" and certificate leaf = H"cef2198dd87e1c6eebf135abc48978bf51e56ba0"'

stop(){ echo "Mars was not installed. $1" >&2;exit 1; }
ours(){ [[ "$(/usr/libexec/PlistBuddy -c 'Print CFBundleIdentifier' "$1/Contents/Info.plist" 2>/dev/null)" == io.mars.media ]]; }
running(){ pgrep -f "^$dest/Contents/MacOS/mars( headless)?$" >/dev/null; }

# Everything runs from a function, so a download that is cut off does nothing.
main(){
  [[ "$(uname -s)" == Darwin && "$(uname -m)" == arm64 ]] || stop 'This installer needs an Apple silicon Mac. Windows and Linux downloads are on GitHub.'
  (( $(sw_vers -productVersion | cut -d. -f1) >= 14 )) || stop 'Mars needs macOS 14 or later.'

  if [[ -n "${MARS_APP_DIR:-}" ]]; then dest="$MARS_APP_DIR/Mars.app"
  elif ours "$HOME/Applications/Mars.app"; then dest="$HOME/Applications/Mars.app"
  elif [[ -w /Applications ]]; then dest=/Applications/Mars.app
  else dest="$HOME/Applications/Mars.app";fi
  mkdir -p "$(dirname "$dest")"
  [[ ! -e "$dest" ]] || ours "$dest" || stop "$dest is a different app."
  bin="$HOME/.local/bin/mars"
  if [[ -e "$bin" || -L "$bin" ]] && { [[ -L "$bin" ]] || ! grep -q '^# Mars CLI launcher$' "$bin"; }; then stop "$bin belongs to another command.";fi

  tmp=$(mktemp -d)
  trap 'rm -rf "$tmp"' EXIT
  echo 'Downloading Mars...'
  local name=Mars-macOS-arm64.zip file
  for file in "$name" SHA256SUMS; do
    curl -fsSL --retry 3 "$releases/$file" -o "$tmp/$file" || stop 'The download failed. Check your connection and try again.'
  done
  (cd "$tmp" && grep "  $name\$" SHA256SUMS | shasum -a 256 -c - >/dev/null 2>&1) || stop 'The download is damaged. Try again.'
  ditto -x -k "$tmp/$name" "$tmp/app"
  codesign --verify --strict --deep -R="$requirement" "$tmp/app/Mars.app" 2>/dev/null || stop 'The app is not signed with the Mars release key.'

  # Copy next to the destination first, so the swap itself is quick and can be undone.
  local next="$dest.new.$$" old="$dest.old.$$" update=
  ditto "$tmp/app/Mars.app" "$next"
  if [[ -e "$dest" ]]; then
    update=1
    if running; then
      pkill -f "^$dest/Contents/MacOS/mars( headless)?$" || true
      for _ in $(seq 1 40); do running || break; sleep 0.1; done
    fi
    mv "$dest" "$old"
  fi
  if ! mv "$next" "$dest"; then [[ -z "$update" ]] || mv "$old" "$dest"; rm -rf "$next"; stop "Could not write to $dest.";fi
  rm -rf "$old"

  mkdir -p "$(dirname "$bin")"
  {
    printf '#!/bin/sh\n# Mars CLI launcher\napp=%q\n' "$dest"
    cat <<'LAUNCH'
if [ "$#" -eq 0 ]; then exec /usr/bin/open "$app";fi
exec "$app/Contents/MacOS/mars" "$@"
LAUNCH
  } > "$bin"
  chmod +x "$bin"

  local version;version=$(/usr/libexec/PlistBuddy -c 'Print CFBundleShortVersionString' "$dest/Contents/Info.plist")
  echo "Mars $version is installed at $dest."
  if [[ -n "$update" ]]; then
    echo "To refresh your agents, run: $bin setup codex claude"
  else
    echo 'Open Mars, go to Agents and choose Authorize & Connect.'
    if [[ -t 1 && -z "${MARS_APP_DIR:-}" ]]; then /usr/bin/open "$dest";fi
  fi
}
main "$@"

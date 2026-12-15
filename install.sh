#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PATH="$HOME/.cargo/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
if [[ $(uname -s) != Darwin || $(uname -m) != arm64 ]]; then echo 'Mars needs an Apple silicon Mac.';exit 1;fi
if ! xcrun --find clang >/dev/null 2>&1; then xcode-select --install; echo 'Finish the Apple tools installation and run this command again.';exit 1;fi
if command -v brew >/dev/null; then
  if ! command -v cargo >/dev/null; then brew install rust;fi
  if [[ -z "${WEBP_PREFIX:-}" ]] && ! brew list --versions webp >/dev/null 2>&1; then brew install webp;fi
fi
./build.sh
dest="$HOME/Applications/Mars.app"
bin="$HOME/.local/bin/mars"
mkdir -p "$HOME/Applications" "$HOME/.local/bin"
if [[ -e "$bin" || -L "$bin" ]]; then
  if [[ -L "$bin" ]] || ! grep -q '^# Mars CLI launcher$' "$bin"; then echo "$bin already belongs to another command. No files replaced.";exit 1;fi
fi
if [[ -e "$dest" ]]; then
  [[ "$(/usr/libexec/PlistBuddy -c 'Print CFBundleIdentifier' "$dest/Contents/Info.plist")" == io.mars.media ]] || exit 1
  # Safe upgrade: quit only the Mars window process. Running MCP sessions keep their old binary and reconnect to the new app on the next call.
  if pgrep -f 'Mars\.app/Contents/MacOS/mars( headless)?$' >/dev/null;then
    pkill -f 'Mars\.app/Contents/MacOS/mars( headless)?$' || true
    for _ in $(seq 1 40);do pgrep -f 'Mars\.app/Contents/MacOS/mars( headless)?$' >/dev/null || break; sleep 0.1;done
  fi
  mv "$dest" "$HOME/Applications/Mars.previous-$(date +%s).app"
fi
ditto build/Mars.app "$dest"
cat > "$bin" <<'LAUNCH'
#!/bin/sh
# Mars CLI launcher
if [ "$#" -eq 0 ]; then exec /usr/bin/open "$HOME/Applications/Mars.app";fi
exec "$HOME/Applications/Mars.app/Contents/MacOS/mars" "$@"
LAUNCH
chmod +x "$bin"
case "$SHELL" in
 */zsh) profile="${ZDOTDIR:-$HOME}/.zshrc";;
 */bash) profile="$HOME/.bash_profile";;
 *) profile="";;
esac
if [[ ":$PATH:" != *":$HOME/.local/bin:"* && -n "$profile" ]]; then
  line='export PATH="$HOME/.local/bin:$PATH" # Mars CLI'
  if ! grep -Fqx "$line" "$profile" 2>/dev/null;then printf '\n%s\n' "$line" >> "$profile";fi
fi
echo 'Mars is installed. Type mars in a new terminal.'
"$bin"

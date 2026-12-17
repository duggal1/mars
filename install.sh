#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
# Installing never takes over the screen. Pass --open to show Mars when it is done.
show=
case "${1:-}" in
  "") ;;
  --open) show=1;;
  *) echo "Usage: $0 [--open]" >&2;exit 1;;
esac
export PATH="$HOME/.cargo/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
if [[ $(uname -s) != Darwin || $(uname -m) != arm64 ]]; then echo 'Mars needs an Apple silicon Mac.';exit 1;fi
if ! xcrun --find clang >/dev/null 2>&1; then xcode-select --install; echo 'Finish the Apple tools installation and run this command again.';exit 1;fi
if command -v brew >/dev/null; then
  if ! command -v cargo >/dev/null; then brew install rust;fi
  if [[ -z "${WEBP_PREFIX:-}" ]] && ! brew list --versions webp >/dev/null 2>&1; then brew install webp;fi
fi
./build.sh
ours(){ [[ "$(/usr/libexec/PlistBuddy -c 'Print CFBundleIdentifier' "$1/Contents/Info.plist" 2>/dev/null)" == io.mars.media ]]; }
# Update the copy that is already installed. Two copies would compete for one socket and break the agents' hooks.
dest="$HOME/Applications/Mars.app"
if ours /Applications/Mars.app; then
  if ours "$dest"; then echo "Mars is in both /Applications and $HOME/Applications. Remove the one your agents do not use, then run this again." >&2;exit 1;fi
  dest=/Applications/Mars.app
fi
[[ ! -e "$dest" || -w "$(dirname "$dest")" ]] || { echo "No permission to update $dest." >&2;exit 1; }
bin="$HOME/.local/bin/mars"
mkdir -p "$HOME/Applications" "$HOME/.local/bin"
if [[ -e "$bin" || -L "$bin" ]]; then
  if [[ -L "$bin" ]] || ! grep -q '^# Mars CLI launcher$' "$bin"; then echo "$bin already belongs to another command. No files replaced.";exit 1;fi
fi
if [[ -e "$dest" ]]; then
  ours "$dest" || { echo "$dest is not Mars. No files replaced." >&2;exit 1; }
fi
# Copy next to the destination first. Agents may call Mars during the swap, so it takes two renames and no copying.
next="$dest.new.$$"
ditto build/Mars.app "$next"
if [[ -e "$dest" ]];then mv "$dest" "$HOME/Applications/Mars.previous-$(date +%s).app";fi
mv "$next" "$dest"
# Refresh Launch Services so the first launch already uses this Info.plist (LSUIElement: no Dock icon).
/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister -f "$dest" >/dev/null 2>&1 || true
# Quit only the Mars window process. Open agent sessions pass their next call to the new app by themselves.
if pgrep -f 'Mars\.app/Contents/MacOS/mars( headless)?$' >/dev/null;then
  pkill -f 'Mars\.app/Contents/MacOS/mars( headless)?$' || true
  for _ in $(seq 1 40);do pgrep -f 'Mars\.app/Contents/MacOS/mars( headless)?$' >/dev/null || break; sleep 0.1;done
fi
{
  printf '#!/bin/sh\n# Mars CLI launcher\napp=%q\n' "$dest"
  cat <<'LAUNCH'
if [ "$#" -eq 0 ]; then exec /usr/bin/open "$app";fi
exec "$app/Contents/MacOS/mars" "$@"
LAUNCH
} > "$bin"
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
echo "Mars is installed at $dest. Type mars in a new terminal to open it."
echo 'To refresh the agent skill and hooks, run: mars setup codex claude'
if [[ -n "$show" ]]; then "$bin";fi

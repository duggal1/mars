#!/bin/bash
# Integration tests never use the actual agent configs.
set -euo pipefail
exe="$1"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
export HOME="$d" PATH="$d/bin:/usr/bin:/bin" CODEX_HOME="$d/.codex" CLAUDE_CONFIG_DIR="$d/.claude"
mkdir -p "$HOME/bin" "$HOME/.claude" "$HOME/.codex"
echo '{"theme":"retain-me","hooks":{"SessionStart":[{"hooks":[{"type":"command","command":"existing"}]}]}}' > "$HOME/.claude/settings.json"
cat > "$HOME/bin/codex" <<'MOCK'
#!/bin/sh
case "$2" in
 get) exit 1;;
 add|remove) echo "$*" >> "$HOME/commands";exit 0;;
 *) exit 2;;
esac
MOCK
cp "$HOME/bin/codex" "$HOME/bin/claude"
chmod +x "$HOME/bin/"*
for pass in 1 2;do "$exe" setup codex claude |grep -q Installed;done
[[ $(wc -l < "$HOME/commands") -eq 2 ]]
test -s "$HOME/.agents/skills/mars/SKILL.md"
test -s "$HOME/.claude/skills/mars/SKILL.md"
grep -q ' hook' "$HOME/.codex/hooks.json"
grep -q ' hook' "$HOME/.claude/settings.json"
"$exe" remove codex claude |grep -q Removed
grep -q existing "$HOME/.claude/settings.json"
grep -q retain-me "$HOME/.claude/settings.json"
! grep -q ' hook' "$HOME/.claude/settings.json"
echo 'Isolated agent setup tests passed.'

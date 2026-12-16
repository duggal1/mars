#!/bin/bash
# Integration tests never use the actual agent configs.
set -euo pipefail
exe="$1"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
export HOME="$d" PATH="$d/bin:/usr/bin:/bin" CODEX_HOME="$d/.codex" CLAUDE_CONFIG_DIR="$d/.claude"
mkdir -p "$HOME/bin" "$HOME/.claude" "$HOME/.codex"
echo '{"theme":"retain-me","hooks":{"SessionStart":[{"hooks":[{"type":"command","command":"existing"}]}],"PreToolUse":[{"matcher":"Bash","hooks":[{"type":"command","command":"other-guard"}]}]}}' > "$HOME/.claude/settings.json"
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
[[ $(grep -c ' guard"' "$HOME/.codex/hooks.json") -eq 1 ]]
[[ $(grep -c ' guard"' "$HOME/.claude/settings.json") -eq 1 ]]
grep -q '"permissionDecision":"deny"' <<< "$("$exe" guard <<< '{"tool_name":"Bash","tool_input":{"command":"open https://example.com"}}')"
[[ -z $("$exe" guard <<< '{"tool_name":"Bash","tool_input":{"command":"open ."}}') ]]
[[ -z $("$exe" guard <<< 'not json') ]]
"$exe" remove codex claude |grep -q Removed
grep -q existing "$HOME/.claude/settings.json"
grep -q retain-me "$HOME/.claude/settings.json"
grep -q other-guard "$HOME/.claude/settings.json"
if grep -qE ' (hook|guard)"' "$HOME/.claude/settings.json" "$HOME/.codex/hooks.json";then echo 'Mars hooks were left behind.' >&2;exit 1;fi
echo 'Isolated agent setup tests passed.'

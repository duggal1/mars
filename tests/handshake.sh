#!/bin/bash
set -euo pipefail
exe="${1:-mars}"
for client in codex claude; do
 result=$("$exe" mcp "$client" <<'END'
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"fixture","version":"1"}}}
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":2,"method":"tools/list"}
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"setup","arguments":{}}}
END
 )
 grep -q '"protocolVersion":"2025-06-18"' <<< "$result"
 grep -q '"name":"capture"' <<< "$result"
 for field in urls full_page cookies wait_for wait_timeout_ms; do grep -q "\"$field\"" <<< "$result"; done
 grep -q '"code":-32602' <<< "$result"
 [[ $(wc -l <<< "$result") -eq 3 ]]
 echo "$client stdio handshake passed"
done

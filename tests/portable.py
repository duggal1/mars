"""Check a packaged CLI without accessing the user's desktop."""
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

exe = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    env = dict(os.environ, HOME=tmp, USERPROFILE=tmp)
    messages = [
        {"id": 1, "method": "initialize", "params": {"protocolVersion":"2025-06-18"}},
        {"id": 2, "method": "tools/list"},
        {"id": 3, "method": "tools/call", "params": {"name":"library"}},
        {"id": 4, "method": "tools/call", "params": {"name":"present","arguments":{"id":"../bad.png"}}},
    ]
    stream = ''.join(json.dumps(dict(m,jsonrpc='2.0'))+'\n' for m in messages)
    res = subprocess.run([exe, 'mcp', '--allow-screen'], input=stream, text=True,
                         capture_output=True, check=True, env=env, timeout=15)
    rows = {r['id']:r['result'] for r in map(json.loads,res.stdout.splitlines())}
    assert rows[1]['protocolVersion'] == '2025-06-18'
    assert {t['name'] for t in rows[2]['tools']} == {'capture','library','present'}
    assert json.loads(rows[3]['content'][0]['text']) == {'items':[]}
    assert rows[4]['isError']

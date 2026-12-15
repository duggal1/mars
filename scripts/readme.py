"""Generate documentation illustrations. Keep the existing Mars mark byte-for-byte."""
from html import escape
from pathlib import Path
import re
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "docs/readme"
OUT.mkdir(parents=True, exist_ok=True)
(ROOT / "logo.svg").write_bytes((ROOT / "ui/mark.svg").read_bytes())
FONT = dict(re.findall(r"([A-Z]):'([0-9a-f]+)'", (ROOT / 'ui/dots.js').read_text()))
INK, MUTED, ORANGE = "#f4f4f4", "#b2b2b2", "#fea879"


def rect(x, y, width, height, fill="#161616", r=16):
    return f'<rect x="{x}" y="{y}" width="{width}" height="{height}" rx="{r}" fill="{fill}"/>'


def text(x, y, value, size=19, color=INK, mono=False):
    family = "Menlo, monospace" if mono else "Helvetica Neue, Arial, sans-serif"
    return f'<text x="{x}" y="{y}" font-family="{family}" font-size="{size}" fill="{color}">{escape(value)}</text>'


def word(value, x, y, step):
    dots = []
    for char in value:
        for column in bytes.fromhex(FONT[char]):
            for row in range(7):
                fill = INK if column & (1 << row) else "#282828"
                dots.append(f'<circle cx="{x}" cy="{y + row*step}" r="{step*.31}" fill="{fill}"/>')
            x += step
        x += step
    return ''.join(dots)


def write(name, title, height, items):
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="1120" height="{height}" viewBox="0 0 1120 {height}" role="img"><title>{escape(title)}</title>'
    svg += rect(0, 0, 1120, height, "#090909", 26) + '\n'.join(items) + '</svg>\n'
    ElementTree.fromstring(svg)
    (OUT / f"{name}.svg").write_text(svg)


def preview():
    items = [word('MARS', 53, 53, 6), text(52, 154, 'Library', 23, MUTED),
             rect(32, 186, 214, 58), text(52, 223, 'Agents', 23),
             rect(277, 16, 827, 410, '#101010', 20),
             text(335, 82, 'Connect your agents', 32),
             text(335, 125, 'Choose what each agent can access.', 21, MUTED),
             rect(334, 160, 712, 88, '#1b1b1b'), text(366, 214, 'Codex', 24),
             text(877, 213, 'Authorized', 21, '#69dfa1'),
             text(335, 297, 'Capabilities', 20, MUTED)]
    for i, label in enumerate(['Screen capture', 'Screen recording', 'Media playback']):
        x = 335 + i * 241
        items += [rect(x, 320, 228, 56, '#1c1c1c'), text(x+17, 355, '✓', 18, ORANGE), text(x+45, 355, label, 18)]
    write("agents", "Mars Agents view. Example of a Codex grant for three capabilities.", 442, items)


def diagram():
    items = []
    for i, (label, primary, secondary) in enumerate([
            ('CLIENT', 'Codex or Claude Code', 'MCP over stdio'),
            ('BRIDGE', 'Rust executable', 'JSON-RPC validation'),
            ('HOST', 'Native Mac process', 'Permissions and routing')]):
        x = 44 + i * 366
        items += [text(x, 61, label, 16, ORANGE, True), text(x, 110, primary, 25),
                  text(x, 146, secondary, 19, MUTED)]
        if i < 2:
            items.append(text(x+292, 111, '→', 28, MUTED))
    items += ['<path d="M930 172v29H194v30 M560 201v30 M930 201v30" stroke="#555" stroke-width="2" fill="none"/>']
    for i, (label, detail) in enumerate([('ScreenCaptureKit', 'WebP or H.264'), ('Local library', 'Media files and SQLite'), ('Presentation', 'WebKit and AVPlayer')]):
        x = 43 + i*364
        items += [rect(x, 232, 307, 114), text(x+22, 281, label, 23), text(x+22, 315, detail, 18, MUTED)]
    write("architecture", "How an MCP call reaches the native Mac host and its three subsystems.", 390, items)


if __name__ == '__main__':
    preview()
    diagram()

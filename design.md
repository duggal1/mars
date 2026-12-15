---
version: alpha
name: Lit Dots
description: Project-agnostic dark UI system. Near-black surfaces, lit liquid glass, round dot-matrix branding, zero stock UI.
colors:
  primary: "#F4F4F4"
  void: "#050505"
  base: "#0A0A0A"
  card: "#101010"
  raised: "#161616"
  well: "#070707"
  ink: "#F4F4F4"
  ink-2: "#A8A8A8"
  ink-3: "#848484"
  ink-off: "#4A4A4A"
  on-light: "#0A0A0A"
  lit: "#B8B8B8"
  ok: "#3DDC7A"
  ok-bg: "#0C1A11"
  warn: "#FFA62B"
  warn-bg: "#1A1102"
  bad: "#FF5A4F"
  bad-bg: "#1E0A08"
typography:
  display: { fontFamily: Inter, fontSize: 64px, fontWeight: 500, lineHeight: 1.0, letterSpacing: -0.04em }
  title: { fontFamily: Inter, fontSize: 28px, fontWeight: 500, lineHeight: 1.15, letterSpacing: -0.025em }
  heading: { fontFamily: Inter, fontSize: 16px, fontWeight: 500, lineHeight: 1.4, letterSpacing: -0.01em }
  body: { fontFamily: Inter, fontSize: 14px, fontWeight: 400, lineHeight: 1.45, letterSpacing: -0.005em }
  label: { fontFamily: Inter, fontSize: 14px, fontWeight: 500, lineHeight: 1.4, letterSpacing: -0.005em }
  meta: { fontFamily: Inter, fontSize: 12px, fontWeight: 400, lineHeight: 1.35, letterSpacing: 0em }
  code: { fontFamily: Geist Mono, fontSize: 13px, fontWeight: 400, lineHeight: 1.5, letterSpacing: 0em }
rounded: { key: 7px, row: 12px, card: 16px, panel: 20px, float: 24px, pill: 999px }
spacing: { 1: 4px, 2: 8px, 3: 12px, 4: 16px, 5: 24px, 6: 32px, 7: 48px, 8: 96px }
components:
  button-primary: { backgroundColor: "{colors.lit}", textColor: "{colors.on-light}", typography: "{typography.label}", rounded: "{rounded.pill}", height: 32px, padding: 12px }
  button-quiet: { backgroundColor: "{colors.card}", textColor: "{colors.ink}", typography: "{typography.label}", rounded: "{rounded.pill}", height: 32px, padding: 12px }
  card: { backgroundColor: "{colors.card}", textColor: "{colors.ink-2}", rounded: "{rounded.card}", padding: 16px }
  status-ok: { backgroundColor: "{colors.ok-bg}", textColor: "{colors.ok}", rounded: "{rounded.pill}", height: 26px }
  status-warn: { backgroundColor: "{colors.warn-bg}", textColor: "{colors.warn}", rounded: "{rounded.pill}", height: 26px }
  status-bad: { backgroundColor: "{colors.bad-bg}", textColor: "{colors.bad}", rounded: "{rounded.pill}", height: 26px }
---

# design.md

You are building an interface. This file outranks your habits, your training defaults, and every component library you know.

**MUST** and **NEVER** are literal. If you break one, the work is not finished. Do not ship it and do not call it done.

## 0. Before you write any UI

**When this applies.** Any task that creates or changes something a person sees: web, desktop, mobile, extension, email, landing page, dashboard. Ignore it for work with no interface.

**What wins, in order:**
1. The user's current message.
2. A `design.md` or `DESIGN.md` inside the project. If one exists, follow it and ignore this file.
3. This file.

In a repo that already ships another visual identity, a small fix matches what is there. Migrate it to this system only when asked.

**This system has no product in it.** Get the identity from the project, every time:

| Slot | Where it comes from |
|---|---|
| `NAME` | The user, then README, then the package manifest |
| `MARK` | The first letter of NAME in the dot font (§3), or a motif you draw for this product |
| `MOTIF` | One 12 × 6 dot pictogram of what the product *does*, not a generic star or spark |
| `ACCENT` | White. Use a hue only if the project already owns one |

NEVER print "Lit Dots" in a product. NEVER reuse a name, logo, motif or copy from another project. NEVER leave a placeholder name on screen. If no name exists, ask once.

**Then state in five lines or fewer:** the main object on the screen, the one primary action, where glass goes, where dots go, and which custom controls you are about to build. Then build.

## 1. The five laws

1. **Everything is custom.** No pixel drawn by a browser, an OS toolkit or a UI library reaches the screen.
2. **The brand is bevelled square pixels.** Never round dots, never a gradient blob.
3. **Glass floats, content sits.** Only floating things are glass. Cards, lists and pages are solid.
4. **Light is the only decoration.** Depth comes from a lit top edge and a darker room, not from color.
5. **Almost black, never flat.** Surfaces are separated by small steps in lightness and a hairline.

The target is a dark instrument panel behind glass: quiet, exact, with one thing glowing.

## 2. Custom UI only. No exceptions.

**Do not use any UI of your own choosing from a library, a kit, or memory. Build every control for this product.**

### Banned outright

- **Component kits:** shadcn/ui, Radix Themes, MUI, Chakra, Mantine, Ant, HeroUI/NextUI, daisyUI, Flowbite, Bootstrap, Tailwind UI/Plus, Headless UI, Ark, Base UI, Aceternity, Magic UI, and anything like them. Restyling one is still using one.
- **Prebuilt widgets:** toast, command menu, date picker, carousel, drawer, emoji, player and chart packages that bring their own look.
- **Icon packs:** Lucide, Heroicons, Phosphor, Tabler, Font Awesome, Material. Draw the icons (§8).
- **Native rendering:** `<select>`, `<progress>`, `<meter>`, `<details>` markers, `<video controls>`, `<audio controls>`, `title=""` tooltips, `alert()`, `confirm()`, `prompt()`, and `<input>` of type checkbox, radio, range, number, date, time or color.
- **Browser leftovers:** default scrollbars, focus rings, text selection, carets, autofill yellow, search clear buttons, resize grips, drag ghosts, the right-click menu on a canvas or editor.
- **Emoji as UI.** Anywhere.

### Allowed, because they draw nothing

`<button>`, `<a>`, `<form>`, `<label>`, `<textarea>`, text-like `<input>`, `<dialog>`, the `popover` attribute, and a visually hidden `<input type="file">` that your own button opens. Reset them to nothing, then draw. Logic-only packages (state, dates, virtualization, motion) are fine if they render no UI.

**Custom pixels, native-grade behavior.** A custom control that fails a keyboard or a screen reader is broken, not bespoke.

| Control | Build as | It MUST do this |
|---|---|---|
| Switch | `button role="switch" aria-checked` | Space and Enter toggle it |
| Checkbox | `button role="checkbox" aria-checked` | Space toggles; supports `mixed` |
| Radio, segmented | `role="radiogroup"` / `role="radio"` | One tab stop; arrows move and select |
| Select | `button role="combobox"` + `role="listbox"` | Arrows, Home, End, type-ahead, Enter, Esc, focus returns |
| Menu | `role="menu"` + `role="menuitem"` | Arrows, type-ahead, → opens submenu, ← closes it, Esc, focus returns |
| Slider, scrubber | `role="slider"` + `aria-valuetext` | Arrows step, Shift+arrow ×10, Home, End, pointer capture |
| Dialog | `<dialog>` + `showModal()` | Focus moves in, is trapped, and returns; Esc closes |
| Tooltip | `role="tooltip"` + `aria-describedby` | Opens on focus too; 400 ms delay; Esc hides; never the only label |
| Toast | one `role="status"` region | Pauses on hover and focus; errors stay until dismissed |
| Tabs | `tablist` / `tab` / `tabpanel` | Arrows move between tabs |

In forms, mirror a custom control's value to `<input type="hidden" name>` so plain submit still works.

**Surfaces you cannot replace** (permission prompts, file pickers, payment sheets): show your own panel first that says what is about to appear and why, then trigger it.

## 3. Dot branding

Round dots on a fixed lattice are the logo, the loader, the waveform, the empty state and the background. This is the only brand device. If you removed the name, the dots should still identify the product.

### Laws of the lattice

- Dots are **perfect circles**. NEVER squares, rounded squares, or text characters posing as dots.
- Dots **never move**. They change brightness. Motion is light travelling through a still grid.
- Every lattice shows its **unlit dots** at 6%. The dark grid is what makes the lit ones read as hardware.
- Five brightness steps: `0.06 · 0.28 · 0.55 · 0.80 · 1.00`. Glow only on the single live column or dot.
- One lattice per component. Never overlap two.
- Dots are monochrome, or `ACCENT`. Red is allowed only while recording.

| Size | Pitch / dot | Use |
|---|---|---|
| XS | 4 / 2 | 12 × 6 motif in a nav row or thumbnail |
| S | 5 / 3 | Glyph in a button, live meter, 5 rows tall |
| M | 6 / 3 | Waveform in a card, 3 rows tall |
| L | 10 / 6 | Wordmark, empty state, 404, onboarding |
| XL | 18 / 11 | One hero mark on a landing page |
| Field | 8 / 2 | Background at the top of a main view |

### Where dots MUST appear

1. **The top of the main view.** A dot field sits behind the header, brightest at the top edge and gone by 45% of the height. Peak opacity 0.22. Body text never sits on dots brighter than 0.10.
2. **The wordmark and favicon**, from the dot font below. Favicon: the MARK on a 7 × 7 grid, white on `#0A0A0A`.
3. **The primary creation control.** A 9 × 5 glyph that reacts to hover.
4. **Every loading state.** A sweep through the lattice. NEVER a spinner ring, NEVER a gray shimmer.
5. **Anything live:** audio, streaming, upload, agent running.
6. **Every empty state:** the L-size MOTIF, one sentence, one button.

Two animated lattices per viewport at most. Everything else holds still.

NEVER set body copy, buttons or headings in dot type. It is for the name, big numerals and single words.

### `dots.js`: ship this engine, do not improvise one

Framework-free. Wrap it in a hook or component if you need to, but keep the rendering as is.

```js
// dots.js
const FONT = {A:'7e1111117e',B:'7f49494936',C:'3e41414122',D:'7f4141221c',E:'7f49494941',F:'7f09090901',G:'3e4149497a',H:'7f0808087f',I:'417f41',J:'2040413f01',K:'7f08142241',L:'7f40404040',M:'7f020c027f',N:'7f0408107f',O:'3e4141413e',P:'7f09090906',Q:'3e4151215e',R:'7f09192946',S:'4649494931',T:'01017f0101',U:'3f4040403f',V:'1f2040201f',W:'3f4038403f',X:'6314081463',Y:'0708700807',Z:'6151494543',0:'3e5149453e',1:'427f40',2:'4261514946',3:'2141454b31',4:'1814127f10',5:'2745454539',6:'3c4a494930',7:'0171090503',8:'3649494936',9:'064949291e','.':'6060','-':'080808',' ':'0000'}
const hash = (x, y) => { const n = Math.sin(x * 127.1 + y * 311.7) * 43758.5453; return n - Math.floor(n) }
const ease = t => t * t * (3 - 2 * t)
const noise = (x, y) => {
  const i = Math.floor(x), j = Math.floor(y), u = ease(x - i), v = ease(y - j)
  const a = hash(i, j), b = hash(i + 1, j), c = hash(i, j + 1), d = hash(i + 1, j + 1)
  return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v
}

/** Text → 7-row bitmap. Accented letters fall back to their base letter. */
export function bitmap(text) {
  const cols = []
  for (const ch of text.normalize('NFD').toUpperCase()) {
    if (!FONT[ch]) continue
    if (cols.length) cols.push(0)
    for (const h of FONT[ch].match(/../g)) cols.push(parseInt(h, 16))
  }
  return { cols: cols.length, rows: 7, at: (x, y) => (cols[x] >> y) & 1 }
}

/** Programs: (x, y, seconds) → 0..1. Return 2 for a glowing dot. */
export const art = rows => (x, y) => (rows[y]?.[x] === '#' ? 1 : 0)
export const word = b => (x, y) => b.at(x, y)
export const sweep = cols => (x, y, t) => {
  const d = (t * 14) % (cols + 8) - x
  return d < 0 || d > 8 ? 0 : 1 - d / 8
}
export const meter = (levels, rows, live = true) => (x, y) => { // levels: 0..1 per column, newest last
  const mid = (rows - 1) / 2, off = Math.abs(y - mid), v = levels[x] ?? 0
  if (v > 0.08 && off <= v * (mid + 0.5)) return live && x === levels.length - 1 ? 2 : 1
  return off < 0.5 ? 0.55 : 0
}
export const field = rows => (x, y, t) => {
  const n = noise(x * 0.09 + t * 0.12, y * 0.16 - t * 0.05)
  return Math.max(0, n - 0.35) * 1.5 * (0.55 + 0.45 * hash(x, y)) * (1 - y / rows) ** 1.6
}

export function dots(canvas, { cols, rows, pitch = 5, dot = 3, rgb = '255 255 255', unlit = 0.06, peak = 1, fps = 24 }) {
  const ctx = canvas.getContext('2d'), n = cols * rows, now = new Float32Array(n)
  const still = matchMedia('(prefers-reduced-motion: reduce)')
  const w = cols * pitch, h = rows * pitch
  let program = () => 0, raf = 0, last = 0, seen = true, moving = false
  canvas.style.width = w + 'px'; canvas.style.height = h + 'px'

  function draw(t, snap) {
    const dpr = Math.max(1, window.devicePixelRatio || 1), W = Math.round(w * dpr), H = Math.round(h * dpr)
    if (canvas.width !== W || canvas.height !== H) { canvas.width = W; canvas.height = H }
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0); ctx.clearRect(0, 0, w, h)
    const buckets = new Map(), cells = new Map()
    for (let i = 0; i < n; i++) {
      const x = i % cols, y = (i / cols) | 0, goal = program(x, y, t)
      now[i] = snap ? goal : now[i] + (goal - now[i]) * (goal > now[i] ? 0.6 : 0.22)
      const hot = now[i] > 1.2, a = hot ? 1 : unlit + (peak - unlit) * Math.min(1, now[i])
      const key = hot ? 99 : Math.round(a * 32)
      if (!key) continue
      if (!buckets.has(key)) buckets.set(key, new Path2D())
      const cx = x * pitch + pitch / 2, cy = y * pitch + pitch / 2, p = buckets.get(key)
      p.rect(cx - dot / 2, cy - dot / 2, dot, dot)
      if (!cells.has(key)) cells.set(key, [])
      cells.get(key).push([cx, cy])
    }
    for (const [key, p] of buckets) {
      const hot = key === 99
      ctx.shadowBlur = hot ? pitch * 2.4 * dpr : 0; ctx.shadowColor = `rgb(${rgb} / .9)`
      ctx.fillStyle = `rgb(${rgb} / ${hot ? 1 : key / 32})`; ctx.fill(p)
      if (dot >= 4 && !hot) { // 3D bevel: lit top edge, shaded bottom edge
        const e = new Path2D(), s = new Path2D(), q = Math.max(1, Math.round(dot / 5))
        for (const [cx, cy] of cells.get(key)) { e.rect(cx - dot / 2, cy - dot / 2, dot, q); s.rect(cx - dot / 2, cy + dot / 2 - q, dot, q) }
        ctx.fillStyle = 'rgb(255 255 255 / .35)'; ctx.fill(e); ctx.fillStyle = 'rgb(0 0 0 / .35)'; ctx.fill(s)
      }
    }
  }
  function loop(ms) {
    if (!moving || !seen) { raf = 0; return }
    raf = requestAnimationFrame(loop)
    if (ms - last >= 1000 / fps - 2) { last = ms; draw(ms / 1000, false) }
  }
  const wake = () => { if (moving && seen && !raf) raf = requestAnimationFrame(loop) }
  const io = new IntersectionObserver(([e]) => { seen = e.isIntersecting; wake() })
  io.observe(canvas)
  return {
    show(p) { program = p; moving = false; draw(0, true) },              // one still frame
    play(p) { program = p; if (still.matches) return draw(1, true); moving = true; wake() },
    destroy() { moving = false; cancelAnimationFrame(raf); io.disconnect() },
  }
}
```

```js
const b = bitmap(NAME)                                   // wordmark
dots(markEl, { cols: b.cols, rows: 7, pitch: 10, dot: 6 }).show(word(b))
const cols = Math.ceil(view.clientWidth / 8), rows = Math.ceil(view.clientHeight * .45 / 8)
fieldEl.style.maskImage = 'linear-gradient(#000, transparent)'
dots(fieldEl, { cols, rows, pitch: 8, dot: 2, unlit: .02, peak: .22, fps: 12 }).play(field(rows))
dots(loadEl, { cols: 24, rows: 5 }).play(sweep(24))      // any wait over 300 ms
dots(waveEl, { cols: 48, rows: 3, pitch: 6 }).show(meter(levels, 3, false))  // recorded audio
```

Grid size is fixed at creation. When the container resizes, call `destroy()` and create it again, debounced by 150 ms. Call `destroy()` on unmount. The font covers A–Z, 0–9, period, hyphen and space. For a name in another script, draw its glyphs as 7-row `art()`.

Decorative lattices get `aria-hidden="true"`. A wordmark gets `role="img"` and `aria-label={NAME}`. A loader sits beside real text that says what is happening.

## 4. Colors

Use tokens only. A raw hex in a component is a bug. This block is the full set; the front matter is the portable subset.

```css
:root {
  color-scheme: dark;
  --void: #050505;   /* window, sidebar */
  --base: #0a0a0a;   /* main panel */
  --card: #101010;   /* card, quiet button */
  --raised: #161616; /* hover, selected, knob under glass */
  --well: #070707;   /* track, input, inset */

  --ink: #f4f4f4; --ink-2: #a8a8a8; --ink-3: #848484; --ink-off: #4a4a4a;
  --on-light: #0a0a0a;

  --line: rgb(255 255 255 / .07);
  --line-2: rgb(255 255 255 / .12);
  --accent: var(--ink);
  --lit-0: #dedede; --lit-1: #cfcfcf; --lit-2: #a0a0a0;   /* lit button, top to bottom */
  --track: #262626;                                       /* switch off */
  --spectral: linear-gradient(90deg, #b45cff, #ff5f7e 45%, #ffb070); /* lit button hover only */

  --ok: #3ddc7a; --ok-bg: #0c1a11;
  --warn: #ffa62b; --warn-bg: #1a1102;
  --bad: #ff5a4f; --bad-bg: #1e0a08;

  --r-key: 7px; --r-row: 12px; --r-card: 16px; --r-panel: 20px; --r-float: 24px; --r-pill: 999px;
  --out: cubic-bezier(.22, 1, .36, 1);
  --sans: "Inter Variable", Inter, -apple-system, "SF Pro Text", system-ui, sans-serif;
  --mono: "Geist Mono", "SF Mono", ui-monospace, Menlo, monospace;
}
```

- `--ink` is for names, values and the active item. `--ink-2` is for supporting text. `--ink-3` is for metadata. `--ink-off` is for disabled controls only and NEVER for text someone needs to read.
- Exactly one step between neighboring surfaces: void → base → card → raised. Never skip, never reverse.
- NEVER use `#000` as a surface. Glass and shadow both vanish on it.
- Green, amber and red mean done, needs you, and failed or recording. They never decorate. Each one comes with a word or an icon.
- NEVER use blue or purple as a default accent. NEVER tint the grays.

## 5. Lit liquid glass

### Where glass goes

**Glass:** popover, menu, dialog, command palette, tooltip, toast, floating dock, sticky header once content scrolls under it, floating media controls.

**Never glass:** page, sidebar, card, list row, table, form field, anything with long text.

Four rules decide whether it looks like glass or like gray plastic:

1. **Something must be behind it.** Blur over flat black is invisible. Float it over the dot field, scrolling content, or media. If nothing is behind it, use a solid surface.
2. **Never glass on glass.** Inside glass, controls use solid `--raised` or a white tint of 6%. A nested `backdrop-filter` samples its parent, not the page.
3. **Light comes from above.** Bright top rim, faint bottom rim, darker sides. Same direction everywhere.
4. **Keep the filter's ancestors clean.** `opacity`, `filter`, `mask`, `clip-path` or `mix-blend-mode` on a *parent* cuts the blur off from the page. Render floating layers at the document root or in the top layer, and animate opacity on the glass element itself.

```css
.glass {
  --fill: rgb(12 12 12 / .72);
  --frost: 28px;
  --lx: 30%; --ly: 0%;                       /* light position, see lightFollows() */
  background:
    radial-gradient(140% 70% at var(--lx) -20%, rgb(255 255 255 / .06), transparent 70%),
    var(--fill);
  -webkit-backdrop-filter: blur(var(--frost)) saturate(1.8) brightness(.55);
  backdrop-filter: blur(var(--frost)) saturate(1.8) brightness(.55);
  border-radius: var(--r-float);
  box-shadow: 0 0 0 .5px rgb(0 0 0 / .8), 0 2px 6px rgb(0 0 0 / .4), 0 28px 70px -12px rgb(0 0 0 / .75);
}
:where(.glass) { position: relative; }
.glass::after {                              /* the lit rim */
  content: ""; position: absolute; inset: 0; padding: 1px; border-radius: inherit; pointer-events: none;
  background:
    radial-gradient(160px 90px at var(--lx) var(--ly), rgb(255 255 255 / .38), transparent),
    linear-gradient(180deg, rgb(255 255 255 / .20), rgb(255 255 255 / .05) 38%, rgb(255 255 255 / .03) 70%, rgb(255 255 255 / .10));
  -webkit-mask: linear-gradient(#000 0 0) content-box exclude, linear-gradient(#000 0 0);
  mask: linear-gradient(#000 0 0) content-box exclude, linear-gradient(#000 0 0);
}
.glass-thin  { --fill: rgb(14 14 14 / .50); --frost: 18px; }  /* dock, sticky header, over your own dark UI */
.glass-dense { --fill: rgb(12 12 12 / .86); --frost: 40px; }  /* dialogs, long menus, over photos or video */

@media (prefers-reduced-transparency: reduce), (prefers-contrast: more) {
  .glass { background: var(--raised); -webkit-backdrop-filter: none; backdrop-filter: none; }
  .glass::after { background: rgb(255 255 255 / .3); }
}
```

On `.glass` over bright media use `--ink` and `--ink-2` only. On `.glass-thin` over bright media use `--ink` only. NEVER put `--ink-3` on any glass over bright media; it fails contrast on all three.

### Liquid edge

Real refraction: the rim bends what is behind it, like the edge of a lens. Only Chromium renders it, so it is an upgrade on top of `.glass`, never a replacement. Use it on **small floating controls**: dock, round media buttons, the live meter. Three per viewport at most. Never on a large panel.

```js
// liquid.js
export function liquid(el, { bevel = 16, pull = 44, frost = 3 } = {}) {
  if (!navigator.userAgentData?.brands?.some(b => b.brand === 'Chromium')) return () => {}
  if (matchMedia('(prefers-reduced-transparency: reduce)').matches) return () => {}
  const NS = 'http://www.w3.org/2000/svg', id = 'liquid-' + Math.random().toString(36).slice(2)
  const svg = document.createElementNS(NS, 'svg')
  svg.setAttribute('aria-hidden', 'true'); svg.style.cssText = 'position:absolute;width:0;height:0'
  document.body.append(svg)
  function build() {
    const w = Math.round(el.offsetWidth), h = Math.round(el.offsetHeight)
    if (!w || !h) return
    const r = Math.min(parseFloat(getComputedStyle(el).borderTopLeftRadius) || 0, w / 2, h / 2)
    const edge = Math.min(bevel, r || bevel)
    const c = Object.assign(document.createElement('canvas'), { width: w, height: h })
    const ctx = c.getContext('2d'), img = ctx.createImageData(w, h)
    for (let y = 0, i = 0; y < h; y++) for (let x = 0; x < w; x++, i += 4) {
      const px = x + .5 - w / 2, py = y + .5 - h / 2
      const qx = Math.abs(px) - (w / 2 - r), qy = Math.abs(py) - (h / 2 - r)
      const ox = Math.max(qx, 0), oy = Math.max(qy, 0), len = Math.hypot(ox, oy)
      const depth = r - len - Math.min(Math.max(qx, qy), 0)            // px in from the edge
      const m = Math.max(0, 1 - Math.max(0, depth) / edge) ** 2.2
      const nx = len ? ox / len : +(qx > qy), ny = len ? oy / len : +(qy >= qx)
      img.data[i] = 128 - Math.sign(px) * nx * m * 127                 // pull toward the center
      img.data[i + 1] = 128 - Math.sign(py) * ny * m * 127
      img.data[i + 2] = 128; img.data[i + 3] = 255
    }
    ctx.putImageData(img, 0, 0)
    svg.innerHTML = `<filter id="${id}" x="0" y="0" width="${w}" height="${h}" filterUnits="userSpaceOnUse" color-interpolation-filters="sRGB"><feImage href="${c.toDataURL()}" width="${w}" height="${h}" result="m"/><feDisplacementMap in="SourceGraphic" in2="m" scale="${pull}" xChannelSelector="R" yChannelSelector="G"/></filter>`
    el.style.backdropFilter = `blur(${frost}px) url(#${id}) saturate(1.8) brightness(.6)`
  }
  const ro = new ResizeObserver(build); ro.observe(el)   // fires once immediately
  return () => { ro.disconnect(); svg.remove(); el.style.backdropFilter = '' }
}

export function lightFollows(el) {                     // the rim brightens toward the pointer
  const move = e => {
    const b = el.getBoundingClientRect()
    el.style.setProperty('--lx', e.clientX - b.left + 'px'); el.style.setProperty('--ly', e.clientY - b.top + 'px')
  }
  el.addEventListener('pointermove', move)
  return () => el.removeEventListener('pointermove', move)
}
```

### Dim the room

When a menu, popover or dialog opens, the whole app drops to about 58% brightness and **its trigger stays fully lit**. This is a signature. Do it every time.

```css
.spot { position: fixed; pointer-events: none; z-index: 40; border-radius: var(--r-pill);
  box-shadow: 0 0 0 200vmax rgb(0 0 0 / .42); transition: opacity 180ms var(--out); }
```

Place `.spot` exactly over the trigger (same rect, same radius) and the floating layer above it. Dialogs have no trigger: use a plain scrim at `.58`.

### Edge blur

Where content scrolls under a header or dock, fade it out with blur instead of a hard line. Stack three masked layers of `blur(2px)`, `blur(6px)` and `blur(14px)`, each reaching less far from the edge, over a gradient to `--base`. No border.

## 6. Typography

- Ship Inter with the project. Never hotlink it. Use SF Pro in native Apple apps.
- Weights 400 and 500. 600 only for a single key letter or a number. NEVER 700 or above.
- App UI: **14px** for nearly everything, 12px for metadata, 16px for a section heading, 28px for a page title. Hierarchy comes from ink level before size.
- Marketing: 64px display at −0.04em, dropping to 40px on phones. Maximum 12 words.
- Times, counts, IDs and shortcuts use `--mono` or `font-variant-numeric: tabular-nums`. Dim the leading zeros: `0:0` in `--ink-3`, `8` in `--ink`.
- Sentence case for sentences. Title Case for buttons and menu items. NEVER all caps, NEVER letterspaced eyebrow labels.
- Long names truncate with an ellipsis and show in full in your tooltip. Body text is capped at 68 characters a line.

## 7. Layout

**App shell.** `--void` window with the main panel inset 8px: `--base`, 1px `--line`, radius 20. The panel floats; the sidebar does not.

| Region | Size |
|---|---|
| Sidebar | 320px, or 264px if rows are short; no border, no fill |
| Top bar | 48px; breadcrumb left, one primary action right |
| Right rail | 344px; stack of cards, 12px gap |
| Dock | 310 × 52, centered, 8px above the bottom bar |
| Bottom bar | 88px, only for a timeline or transport |

- Use the 4px grid. Control padding 12, card padding 16, gap between related things 8, between groups 24.
- The work takes the center. Its controls float over it. Do not wrap the work in a card.
- **Landing pages:** dot field and wordmark on top, one claim, one lit button, then the real product at full width. NEVER three equal feature cards, a logo wall you invented, fake testimonials, fake metrics, or a glowing orb.
- **Under 1100px** the right rail becomes a sheet. **Under 760px** the sidebar becomes a sheet, the panel goes edge to edge, the dock sticks to the bottom safe area, and every target is at least 44px.

## 8. Shapes and icons

- Controls are pills. Containers are rounded rectangles. Nothing has a square corner.
- **Concentric corners:** inner radius = outer radius − gap. A 24px popover with 8px padding holds 16px rows.
- Hairlines are 1px `--line`. Never 2px. Never a colored left border on a card.
- **Icons:** draw your own SVGs on a 16px grid with a 1.25px stroke, round caps and joins, 1px optical padding, `currentColor`, no fills except play, pause and carets. Draw the whole set in one sitting so the weights match. `aria-hidden` on the icon, `aria-label` on the button.

## 9. Components

Every control needs all of these states: rest, hover, pressed, focus, selected, disabled, loading, error. A missing state is an unfinished control.

Load this block before every other rule in the stylesheet. Keep the `:where()`: without it, the reset wipes `.glass` off your own popovers.

```css
*, ::before, ::after { box-sizing: border-box; }
:where(button, input, textarea, dialog, [popover]) { all: unset; box-sizing: border-box; }
:where(textarea) { white-space: pre-wrap; overflow-wrap: anywhere; }
[hidden], dialog:not([open]), [popover]:not(:popover-open) { display: none !important; }
:focus-visible { outline: 1.5px solid var(--ink); outline-offset: 2px; }
::selection { background: rgb(255 255 255 / .22); }
input:-webkit-autofill { -webkit-text-fill-color: var(--ink); box-shadow: inset 0 0 0 99px var(--well); }
* { scrollbar-width: none; } *::-webkit-scrollbar { display: none; } /* then draw your own thumb */

.btn {
  position: relative; display: inline-flex; align-items: center; justify-content: center; gap: 6px;
  height: 32px; padding: 0 13px; border-radius: var(--r-pill); cursor: default; user-select: none; white-space: nowrap;
  font: 500 14px/1 var(--sans); letter-spacing: -.005em; color: var(--ink);
  background: var(--card); box-shadow: inset 0 0 0 1px var(--line), inset 0 1px 0 rgb(255 255 255 / .05);
  transition: background 140ms, transform 90ms var(--out);
}
.btn:hover { background: var(--raised); }
.btn:active { transform: scale(.97); }
.btn[disabled], .btn[aria-disabled="true"] { color: var(--ink-off); pointer-events: none; }

.btn-lit {                                   /* the one primary action */
  color: var(--on-light); isolation: isolate; overflow: hidden;
  background: linear-gradient(var(--lit-1), var(--lit-2));
  box-shadow: inset 0 1.5px 0 var(--ink), inset 0 -1px 0 rgb(0 0 0 / .25), 0 1px 2px rgb(0 0 0), 0 6px 16px -4px rgb(0 0 0 / .8);
}
.btn-lit:hover { background: linear-gradient(var(--lit-0), var(--lit-1)); }
.btn-lit[disabled] { background: var(--raised); box-shadow: inset 0 0 0 1px var(--line); }
.btn-lit::before {                           /* spectral bounce: hover only, this button only */
  content: ""; position: absolute; z-index: -1; inset: 45% -4px -6px; opacity: 0; filter: blur(5px);
  background: var(--spectral); transition: opacity 220ms var(--out);
  mask: linear-gradient(transparent, #000 85%);
}
.btn-lit:hover::before { opacity: .8; }

.switch { width: 36px; height: 20px; padding: 2px; border-radius: var(--r-pill); background: var(--track); transition: background 160ms; }
.switch::before { content: ""; display: block; width: 16px; height: 16px; border-radius: 50%; background: var(--ink-2);
  transition: transform 220ms var(--out), background 160ms; }
.switch[aria-checked="true"] { background: var(--ink); }
.switch[aria-checked="true"]::before { transform: translateX(16px); background: var(--on-light); }
```

Build the rest to these numbers:

| Part | Spec |
|---|---|
| **Icon button** | 32 × 32 circle, same skin as `.btn`, 16px icon |
| **Nav row** | 44px, radius 12, 12px padding, 48 × 24 dot motif or thumbnail, title over 12px meta. Selected: `--raised` + hairline, title turns `--ink` |
| **Card** | `--card`, radius 16, 16px padding, 1px `--line`, 1px top highlight. Actions appear on hover *and* on focus, and always on touch |
| **Menu** | Glass, 266px wide, 8px padding. Rows 34px, 16px icon, label, shortcut key on the right. Hover fill is white at 6%. Destructive row is last, in `--bad` |
| **Stacked menu** | Secondary options go in a second glass panel 8px below. Never use a divider for this |
| **Popover** | Glass, 340px, 16px padding. Header row with title and its one action, then 40px setting rows |
| **Segmented** | `--well` track, pill, 2px inset. The selected pill is `--raised` + hairline and *slides* |
| **Key cap** | 20px, radius 7, `--raised`, hairline, 1px darker bottom edge, 11px mono |
| **Field** | 36px, `--well`, inset hairline, radius 12. Label above. Error below in `--bad` with the fix. Placeholder is never the label |
| **Dock** | Glass-thin with the liquid edge, radius 16, 4px padding. Idle: dot glyph + verb. Active: expands in place into its tools, with a round lit submit on the right |
| **Live meter** | Glass pill, 148 × 38, `meter()` at 5 rows, newest column glows. Trails the pointer by 12px when it is a cursor companion |
| **Scrubber** | 8px track, 14px lit knob, hover time in a tooltip, markers as 5px dots above the track |
| **Status pill** | 26px, `-bg` fill, matching text, icon + word. For example ✓ drawn as SVG + "Done" |
| **Toast** | Glass-dense, bottom center above the dock, one line, one action, 5 seconds. Errors persist |
| **Dialog** | Glass-dense, 440px, radius 24, title, one sentence, actions right-aligned. Closing with unsaved input asks first |
| **Scrollbar** | 4px thumb, white at 14%, appears while scrolling, draggable, 12px hit area |
| **Cursor on a canvas** | Your own arrow: black fill, 1.5px white edge. Regular UI keeps the system pointer |

**One lit button per view.** If two actions look primary, you have not decided.

**Copy.** Verb + object: "Copy Link", not "Submit" or "OK". Errors say what happened and what to do next. No "Oops", no exclamation marks, no "seamless", "unlock" or "supercharge".

## 10. Motion

| Moment | Time | How |
|---|---|---|
| Press | 90 ms | scale .97 |
| Hover | 140 ms | fill only. Nothing lifts, nothing tilts |
| Menu, popover | 180 ms in, 120 ms out | opacity + scale from .96, origin at the trigger |
| Panel, sheet | 280 ms | translate, `--out` |
| Switch, segment | 220 ms | knob slides |
| Dots | 12–24 fps | brightness only: fast attack, slow decay |

- Animate `transform` and `opacity`. NEVER animate blur radius, width, height or top.
- Interruptible always. Opening the same menu twice quickly must not flicker.
- NEVER fade sections in on scroll. NEVER stagger a list on page load. NEVER loop anything that is not live.
- `prefers-reduced-motion`: no scale or translate, lattices hold one still frame, state still changes instantly.

## 11. Outside the browser

Same tokens, same laws, native materials.

- **SwiftUI, macOS / iOS 26+:** `.glassEffect(.regular.interactive(), in: shape)` inside a `GlassEffectContainer` for floating layers. Earlier systems: `NSVisualEffectView` or `UIVisualEffectView` with the rim drawn on top. Glass is the *material*; the control is still yours. Write custom `ButtonStyle` and `ToggleStyle`. NEVER ship a default `Toggle`, `Picker`, `Menu`, `Slider`, `List` style or `.borderedProminent`.
- **Dots in SwiftUI:** `Canvas` inside `TimelineView(.animation(minimumInterval: 1/24))`, circles only, same five steps. Pause it when the window is hidden.
- **Tauri and Electron:** `backdrop-filter` cannot see the desktop. For blur behind the window, use a transparent window with native vibrancy and keep CSS glass for layers inside it. The liquid edge does nothing in WKWebView (Tauri on macOS); `.glass` alone must look finished there.
- **React Native, Flutter:** use the platform blur, draw the rim as a gradient stroke, and draw dots on a canvas.
- **Email and PDF:** solid surfaces, dot wordmark as an image with alt text. No glass.

## 12. Do's and Don'ts

| If you see this | You failed. Do this |
|---|---|
| A control you recognize from a library | Delete it. Draw yours |
| Gray translucent box, no visible light | Add the rim, put something behind it, or make it solid |
| Glass cards in a grid | Make them solid `--card` |
| Round dots | Bevelled square pixels on the lattice |
| Dots scattered everywhere | Keep the top field, the mark, and what is live |
| Everything is the same gray | Move exactly one thing to `--ink` |
| Purple gradient, glow orb, grid lines, sparkle icon | Remove it. No replacement needed |
| Card inside card inside card | Flatten to one level and use space |
| Looks finished only with perfect data | Test a 60-character name, zero items, 1,000 items, a failure, and offline |

## 13. Done means proven

Run these from the project root. Each one must print nothing. If a hit is a genuine false positive, say which and why.

```sh
ui() { rg -n -g '!node_modules' -g '!dist' -g '!build' -g '!*.md' "$@"; }
ui '<(select|progress|meter|details)\b|type=.?["'"'"'](checkbox|radio|range|number|date|time|color)["'"'"']|<(video|audio)\b[^>]*\bcontrols\b|<(button|a|div|span|img)\b[^>]*\stitle=' .
ui '\b(window\.)?(alert|confirm|prompt)\(' -g '*.{js,jsx,ts,tsx,vue,svelte,html}' .
ui '["'"'"'](radix-ui|@radix-ui|@mui|@chakra-ui|@mantine|antd|@heroui|@nextui-org|@headlessui|@base-ui|@ark-ui|daisyui|flowbite|bootstrap|lucide|@heroicons|@phosphor-icons|@tabler|@fortawesome|react-icons|sonner|cmdk|vaul|swiper)' -g 'package.json' -g '*.{js,jsx,ts,tsx,vue,svelte,css}' .
```

Then open it and look at it at 1440, 1024 and 390 wide. Confirm each of these:

- [ ] Every visible control is custom, and works with only a keyboard.
- [ ] The dot field, dot wordmark and dot loader are there, and every dot is round.
- [ ] Every floating layer blurs something real, has a lit top edge, and dims the room.
- [ ] No glass inside glass. No raw hex in components. One lit button.
- [ ] Body text is at least 4.5:1, including over glass with the brightest content behind it.
- [ ] Empty, loading, error, long-text and offline states exist.
- [ ] Reduced motion and reduced transparency both look deliberate.
- [ ] No console errors. No layout shift. Scrolling stays smooth with a menu open.

Score it out of 10 against the best app you know. Below 9.5, name the weakest thing on the screen, fix it, and look again. Report what you checked, and say plainly what you could not check.
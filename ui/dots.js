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

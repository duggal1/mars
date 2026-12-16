// The film plays only while it is on screen, and only if the visitor has not paused it.
const film = document.querySelector<HTMLVideoElement>('.film video')
const toggle = document.querySelector<HTMLButtonElement>('.film button')
if (film && toggle) {
  let wanted = !matchMedia('(prefers-reduced-motion: reduce)').matches
  const label = () => {
    toggle.dataset.state = film.paused ? 'paused' : 'playing'
    toggle.setAttribute('aria-label', film.paused ? 'Play the film' : 'Pause the film')
  }
  film.addEventListener('play', label)
  film.addEventListener('pause', label)
  toggle.addEventListener('click', () => {
    wanted = film.paused
    if (wanted) film.play().catch(label)
    else film.pause()
  })
  new IntersectionObserver(([entry]) => {
    if (entry.isIntersecting && wanted) film.play().catch(label)
    else film.pause()
  }, {threshold: .25}).observe(film)
  label()
}

// Drag, click or use the arrow keys to wipe between the two captures.
const wipe = document.querySelector<HTMLElement>('.wipe')
const handle = wipe?.querySelector<HTMLElement>('[role=slider]')
if (wipe && handle) {
  let held = false
  const set = (value: number) => {
    const n = Math.max(0, Math.min(100, value))
    wipe.style.setProperty('--at', n + '%')
    handle.setAttribute('aria-valuenow', String(Math.round(n)))
    handle.setAttribute('aria-valuetext', Math.round(n) + '% before')
  }
  const follow = (e: PointerEvent) => {
    const box = wipe.getBoundingClientRect()
    set((e.clientX - box.left) / box.width * 100)
  }
  wipe.addEventListener('pointerdown', e => { held = true; wipe.setPointerCapture(e.pointerId); follow(e); handle.focus({preventScroll: true}) })
  wipe.addEventListener('pointermove', e => { if (held) follow(e) })
  wipe.addEventListener('lostpointercapture', () => { held = false })
  handle.addEventListener('keydown', e => {
    const now = Number(handle.getAttribute('aria-valuenow')), step = e.shiftKey ? 10 : 2
    const next = {ArrowLeft: now - step, ArrowDown: now - step, ArrowRight: now + step, ArrowUp: now + step, Home: 0, End: 100}[e.key]
    if (next !== undefined) { e.preventDefault(); set(next) }
  })
  set(58)
}

// A skyline of characters, the same in both captures. Only the status between them differs.
for (const canvas of document.querySelectorAll<HTMLCanvasElement>('.skyline')) {
  const draw = () => {
    const c = canvas.getContext('2d')
    const ratio = Math.min(devicePixelRatio, 2), w = canvas.clientWidth, h = canvas.clientHeight
    if (!c || !w) return
    canvas.width = w * ratio; canvas.height = h * ratio
    c.scale(ratio, ratio)
    c.font = '11px ui-monospace, Menlo, monospace'
    const step = 9, rows = Math.floor(h / 11)
    for (let x = 0; x * step < w; x++) {
      const u = x * step / w
      const peak = Math.exp(-(((u - .28) * 9) ** 2)) * .95 + Math.exp(-(((u - .78) * 7) ** 2)) * .7 + Math.exp(-(((u - .55) * 16) ** 2)) * .4
      const tall = Math.round(rows * Math.min(1, .1 + peak * (.72 + .28 * Math.abs(Math.sin(x * 12.9)))))
      for (let y = 0; y < tall; y++) {
        const shade = 1 - y / rows
        c.fillStyle = `rgb(255 255 255 / ${.05 + shade * .2})`
        c.fillText('#%*+=-:.'[Math.min(7, Math.floor(y / tall * 8))], x * step, h - y * 11 - 2)
      }
    }
  }
  new ResizeObserver(draw).observe(canvas)
}
export {}

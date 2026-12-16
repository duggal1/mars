import source from './planet.glsl?raw'
import {program} from './gl'

const canvas = document.querySelector<HTMLCanvasElement>('.planet')
const gl = canvas?.getContext('webgl2', {alpha: false, antialias: false, powerPreference: 'low-power'})
if (canvas && gl) {
  const scene = program(gl, source)
  const at = (name: string) => gl.getUniformLocation(scene, name)
  const still = matchMedia('(prefers-reduced-motion: reduce)')
  const size = at('size'), density = at('density'), clock = at('time'), pointer = at('pointer')
  let request = 0, last = 0, seen = false, aim = 0, light = 0
  gl.useProgram(scene)
  const paint = (now: number) => {
    light += (aim - light) * .08
    gl.uniform1f(clock, now / 1000 + 40)
    gl.uniform2f(pointer, light, 0)
    gl.drawArrays(gl.TRIANGLES, 0, 3)
  }
  const tick = (now: number) => {
    if (now - last >= 40) { paint(now); last = now }
    request = requestAnimationFrame(tick)
  }
  const update = () => {
    cancelAnimationFrame(request)
    if (seen && !document.hidden && !still.matches) request = requestAnimationFrame(tick)
    else if (seen) paint(last)
  }
  new ResizeObserver(() => {
    const ratio = Math.min(devicePixelRatio, 1.5, Math.sqrt(1800000 / (canvas.clientWidth * canvas.clientHeight)))
    const w = canvas.width = Math.round(canvas.clientWidth * ratio)
    const h = canvas.height = Math.round(canvas.clientHeight * ratio)
    gl.viewport(0, 0, w, h)
    gl.uniform2f(size, w, h)
    gl.uniform1f(density, ratio)
    paint(last)
  }).observe(canvas)
  new IntersectionObserver(([entry]) => { seen = entry.isIntersecting; update() }, {rootMargin: '120px'}).observe(canvas)
  document.addEventListener('visibilitychange', update)
  still.addEventListener('change', update)
  // The sun follows the pointer a little, so the terminator moves across the ground.
  canvas.parentElement?.addEventListener('pointermove', e => { aim = e.clientX / innerWidth * 2 - 1 })
}

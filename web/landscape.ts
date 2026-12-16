/// <reference types="vite/client" />
import terrain from './terrain.glsl?raw'
import air from './air.glsl?raw'
import {program} from './gl'

function landscape(canvas: HTMLCanvasElement, gl: WebGL2RenderingContext) {
  const scene = program(gl, terrain)
  const wind = program(gl, air)
  const texture = gl.createTexture()
  const frame = gl.createFramebuffer()
  if (!texture || !frame) return
  gl.bindTexture(gl.TEXTURE_2D, texture)
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR)
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE)
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE)
  const clock = gl.getUniformLocation(wind, 'time')
  const reduced = matchMedia('(prefers-reduced-motion: reduce)')
  let request = 0
  let last = 0
  let seen = true
  function paint(now: number) {
    gl.useProgram(wind)
    gl.uniform1f(clock, now / 1000)
    gl.drawArrays(gl.TRIANGLES, 0, 3)
  }
  function tick(now: number) {
    if (now - last >= 50) {
      paint(now)
      last = now
    }
    request = requestAnimationFrame(tick)
  }
  function update() {
    cancelAnimationFrame(request)
    if (seen && !document.hidden && !reduced.matches) request = requestAnimationFrame(tick)
    else paint(last)
  }
  function resize() {
    const ratio = Math.min(devicePixelRatio, 2, Math.sqrt(2800000 / (canvas.clientWidth * canvas.clientHeight)))
    const w = canvas.width = Math.round(canvas.clientWidth * ratio)
    const h = canvas.height = Math.round(canvas.clientHeight * ratio)
    gl.viewport(0, 0, w, h)
    gl.useProgram(wind)
    gl.uniform1f(gl.getUniformLocation(wind, "density"), ratio)
    gl.useProgram(scene)
    gl.uniform1f(gl.getUniformLocation(scene, "density"), ratio)
    for (const pass of [wind, scene]) {
      gl.useProgram(pass)
      gl.uniform2f(gl.getUniformLocation(pass, 'size'), w, h)
    }
    // Cache the high-detail landscape. Only the atmosphere moves.
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, null)
    gl.bindFramebuffer(gl.FRAMEBUFFER, frame)
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, texture, 0)
    gl.drawArrays(gl.TRIANGLES, 0, 3)
    gl.bindFramebuffer(gl.FRAMEBUFFER, null)
    paint(last)
  }
  new ResizeObserver(resize).observe(canvas)
  new IntersectionObserver(([entry]) => { seen = entry.isIntersecting; update() }).observe(canvas)
  document.addEventListener('visibilitychange', update)
  reduced.addEventListener('change', update)
  update()
}

const canvas = document.querySelector<HTMLCanvasElement>('.scene canvas')
const gl = canvas?.getContext('webgl2', {alpha: false, antialias: false, powerPreference: 'low-power'})
if (canvas && gl) landscape(canvas, gl)

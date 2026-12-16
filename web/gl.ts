// One full-screen triangle. Every scene on the page is drawn in its fragment shader.
const vertex = `#version 300 es
void main() {
  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
  gl_Position = vec4(p * 2. - 1., 0., 1.);
}`

export function program(gl: WebGL2RenderingContext, fragment: string) {
  const result = gl.createProgram()
  if (!result) throw new Error('No shader program')
  for (const [kind, source] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]] as const) {
    const shader = gl.createShader(kind)
    if (!shader) throw new Error('No shader')
    gl.shaderSource(shader, source)
    gl.compileShader(shader)
    if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) {
      throw new Error(gl.getShaderInfoLog(shader) ?? 'Shader compilation failed')
    }
    gl.attachShader(result, shader)
    gl.deleteShader(shader)
  }
  gl.linkProgram(result)
  if (!gl.getProgramParameter(result, gl.LINK_STATUS)) throw new Error('Shader link failed')
  return result
}

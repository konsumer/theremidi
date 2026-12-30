// A small 3D view for STL files: drag to turn, scroll or pinch to zoom.

const VERTEX = `
attribute vec3 position, normal;
uniform mat4 view;
uniform mat3 turn;
varying vec3 n;
void main () {
  n = turn * normal;
  gl_Position = view * vec4(position, 1.0);
}`
const FRAGMENT = `
precision mediump float;
uniform vec4 color;
varying vec3 n;
void main () {
  vec3 d = normalize(n);
  float light = 0.35 + 0.55 * max(dot(d, normalize(vec3(-0.4, 0.6, 0.8))), 0.0) + 0.2 * max(d.x, 0.0);
  gl_FragColor = vec4(color.rgb * light * color.a, color.a);
}`

// Binary STL to position and normal of each corner
export function readStl(bytes) {
  const data = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength)
  const count = data.getUint32(80, true)
  const out = new Float32Array(count * 18)
  const min = [Infinity, Infinity, Infinity]
  const max = [-Infinity, -Infinity, -Infinity]
  for (let t = 0; t < count; t++) {
    const at = 84 + t * 50
    const p = Array.from({ length: 9 }, (_, i) => data.getFloat32(at + 12 + i * 4, true))
    const [a, b] = [3, 6].map((o) => [p[o] - p[0], p[o + 1] - p[1], p[o + 2] - p[2]])
    const n = [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
    const len = Math.hypot(...n) || 1
    for (let v = 0; v < 3; v++) {
      for (let i = 0; i < 3; i++) {
        const x = p[v * 3 + i]
        out[t * 18 + v * 6 + i] = x
        out[t * 18 + v * 6 + 3 + i] = n[i] / len
        min[i] = Math.min(min[i], x)
        max[i] = Math.max(max[i], x)
      }
    }
  }
  return { data: out, count: count * 3, min, max }
}

export class Viewer {
  constructor(canvas) {
    this.canvas = canvas
    this.models = []
    this.yaw = -0.6
    this.pitch = 0.6
    this.zoom = 1
    const gl = (this.gl = canvas.getContext('webgl', { antialias: true }))
    if (!gl) return
    const program = gl.createProgram()
    for (const [type, code] of [
      [gl.VERTEX_SHADER, VERTEX],
      [gl.FRAGMENT_SHADER, FRAGMENT]
    ]) {
      const shader = gl.createShader(type)
      gl.shaderSource(shader, code)
      gl.compileShader(shader)
      gl.attachShader(program, shader)
    }
    gl.linkProgram(program)
    gl.useProgram(program)
    this.at = Object.fromEntries(['view', 'turn', 'color'].map((name) => [name, gl.getUniformLocation(program, name)]))
    this.attributes = ['position', 'normal'].map((name) => gl.getAttribLocation(program, name))
    this.attributes.forEach((a) => gl.enableVertexAttribArray(a))
    gl.enable(gl.DEPTH_TEST)
    gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA)
    this.listen()
    new ResizeObserver(() => this.draw()).observe(canvas)
  }

  listen() {
    const pointers = new Map()
    const spread = () => {
      const [a, b] = [...pointers.values()]
      return Math.hypot(a.x - b.x, a.y - b.y) || 1
    }
    const scale = (by) => {
      this.zoom = Math.min(6, Math.max(0.4, this.zoom * by))
      this.draw()
    }
    this.canvas.onpointerdown = (e) => {
      this.canvas.setPointerCapture(e.pointerId)
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY })
    }
    this.canvas.onpointermove = (e) => {
      const last = pointers.get(e.pointerId)
      if (!last) return
      const before = pointers.size === 2 && spread()
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY })
      if (before) return scale(spread() / before)
      this.turn((e.clientX - last.x) * 0.01, (e.clientY - last.y) * 0.01)
    }
    this.canvas.onpointerup = this.canvas.onpointercancel = (e) => pointers.delete(e.pointerId)
    this.canvas.addEventListener('wheel', (e) => (e.preventDefault(), scale(Math.exp(-e.deltaY * 0.002))), { passive: false })
    this.canvas.onkeydown = (e) => {
      const by = { ArrowLeft: [-0.15, 0], ArrowRight: [0.15, 0], ArrowUp: [0, -0.15], ArrowDown: [0, 0.15] }[e.key]
      if (by) this.turn(...by)
      else if (e.key === '+' || e.key === '=') scale(1.2)
      else if (e.key === '-') scale(1 / 1.2)
      else return
      e.preventDefault()
    }
  }

  turn(yaw, pitch) {
    this.yaw += yaw
    this.pitch = Math.min(1.57, Math.max(-1.57, this.pitch + pitch))
    this.draw()
  }

  // models: { stl, color: [r, g, b], alpha }. The first one sets the frame.
  show(models) {
    const { gl } = this
    if (!gl) return
    this.models.forEach((m) => gl.deleteBuffer(m.buffer))
    this.models = models.map(({ stl, color, alpha = 1 }) => {
      const { data, ...mesh } = readStl(stl)
      const buffer = gl.createBuffer()
      gl.bindBuffer(gl.ARRAY_BUFFER, buffer)
      gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW)
      return { ...mesh, buffer, color, alpha }
    })
    this.draw()
  }

  draw() {
    const { gl, canvas, models, at } = this
    if (!gl || !models.length || !canvas.clientWidth) return
    const ratio = Math.min(devicePixelRatio, 2)
    canvas.width = canvas.clientWidth * ratio
    canvas.height = canvas.clientHeight * ratio
    gl.viewport(0, 0, canvas.width, canvas.height)
    gl.clearColor(0, 0, 0, 0)
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT)

    const { min, max } = models[0]
    const mid = min.map((v, i) => (v + max[i]) / 2)
    const radius = Math.hypot(...min.map((v, i) => max[i] - v)) / 2
    const [cy, sy, cp, sp] = [Math.cos(this.yaw), Math.sin(this.yaw), Math.cos(this.pitch), Math.sin(this.pitch)]
    // rows of the rotation: right, up, towards the eye. Z is up in the model.
    const rows = [
      [cy, -sy, 0],
      [sy * sp, cy * sp, cp],
      [-sy * cp, -cy * cp, sp]
    ]
    const aspect = canvas.width / canvas.height
    const focal = 3 * this.zoom * Math.min(1, aspect)
    const eye = 3.2 * radius
    const [near, far] = [radius * 0.2, radius * 12]
    const move = rows.map((r) => -(r[0] * mid[0] + r[1] * mid[1] + r[2] * mid[2]))
    const a = (far + near) / (near - far)
    const b = (2 * far * near) / (near - far)
    const view = []
    for (let c = 0; c < 4; c++) {
      const [x, y, z] = c < 3 ? rows.map((r) => r[c]) : [move[0], move[1], move[2] - eye]
      view.push((x * focal) / aspect, y * focal, z * a + (c === 3 ? b : 0), -z)
    }
    gl.uniformMatrix4fv(at.view, false, view)
    gl.uniformMatrix3fv(
      at.turn,
      false,
      [0, 1, 2].flatMap((c) => rows.map((r) => r[c]))
    )
    // see-through ones last, without hiding what is behind them
    for (const m of [...models].sort((p, q) => q.alpha - p.alpha)) {
      const clear = m.alpha < 1
      gl[clear ? 'enable' : 'disable'](gl.BLEND)
      gl[clear ? 'enable' : 'disable'](gl.CULL_FACE)
      gl.depthMask(!clear)
      gl.bindBuffer(gl.ARRAY_BUFFER, m.buffer)
      this.attributes.forEach((slot, i) => gl.vertexAttribPointer(slot, 3, gl.FLOAT, false, 24, i * 12))
      gl.uniform4f(at.color, ...m.color, m.alpha)
      gl.drawArrays(gl.TRIANGLES, 0, m.count)
    }
    gl.depthMask(true)
  }
}

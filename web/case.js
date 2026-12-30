import { parseScad, presetValues, readLog } from './scad.js'
import { Viewer } from './viewer.js'

const $ = (id) => document.getElementById(id)
const make = (tag, props, ...children) => {
  const el = Object.assign(document.createElement(tag), props)
  el.append(...children)
  return el
}

const BODY = [0.4, 0.58, 0.68]
const CLAMP = [0.9, 0.5, 0.3]
const METAL = [0.78, 0.8, 0.8]
// The see-through view uses the parts that theremidi.scad draws in their places.
const VIEWS = {
  assembly: [
    { part: 'body', color: BODY },
    { part: 'check-clamp', color: CLAMP },
    { part: 'check-parts', color: METAL },
    { part: 'check-lid', color: BODY, alpha: 0.3 }
  ],
  body: [{ part: 'body', color: BODY }],
  lid: [{ part: 'lid', color: BODY }],
  clamps: [{ part: 'clamps', color: CLAMP }],
  test: [{ part: 'test', color: BODY }]
}

const LABELS = {
  board_lift: 'Space under the board',
  custom_width: 'Board width',
  custom_length: 'Board length',
  custom_usb_overhang: 'USB port overhang',
  custom_module_overhang: 'Radio module overhang',
  custom_part_height: 'Part height',
  custom_pin_edge: 'Pin row inset',
  rod_d: 'Rod thickness',
  loop_wire_d: 'Loop wire thickness',
  loop_gap: 'Gap between the loop’s legs',
  telescopic_d: 'Telescopic antenna base',
  telescopic_bolt: 'Telescopic antenna thread (M)',
  oscillator_size: 'Oscillator board size',
  custom_module: 'Module size',
  sensor_tilt: 'Sensor tilt (degrees)',
  analog_hole_d: 'Panel hole size',
  midi_jack: 'MIDI jack',
  trs_hole_d: 'Jack hole size',
  din_hole_d: 'DIN hole size',
  led_window: 'Status light window',
  wall: 'Wall thickness',
  insert_d: 'Insert hole size',
  fit: 'Gap around parts',
  feet_d: 'Rubber feet size'
}
const labelFor = (key) => LABELS[key] ?? (key[0].toUpperCase() + key.slice(1)).replaceAll('_', ' ')

// Options that do nothing right now are hidden.
const uses = (v, kind) => v.pitch_sensor === kind || v.volume_sensor === kind
const WHEN = {
  custom_width: (v) => v.board === 'custom',
  custom_length: (v) => v.board === 'custom',
  custom_usb_overhang: (v) => v.board === 'custom',
  custom_module_overhang: (v) => v.board === 'custom',
  custom_part_height: (v) => v.board === 'custom',
  custom_pin_edge: (v) => v.board === 'custom',
  rod_d: (v) => uses(v, 'rod'),
  loop_wire_d: (v) => uses(v, 'loop'),
  loop_gap: (v) => uses(v, 'loop'),
  telescopic_d: (v) => uses(v, 'telescopic'),
  telescopic_bolt: (v) => uses(v, 'telescopic'),
  oscillator_size: (v) => v.oscillator_boards,
  module_type: (v) => uses(v, 'distance'),
  custom_module: (v) => uses(v, 'distance') && v.module_type === 'custom',
  sensor_tilt: (v) => uses(v, 'distance'),
  analog_hole_d: (v) => uses(v, 'analog'),
  trs_hole_d: (v) => v.midi_jack === 'trs',
  din_hole_d: (v) => v.midi_jack === 'din',
  insert_d: (v) => v.screw_holes === 'insert'
}

let source = ''
let defaults = {}
let values = {}
let view = 'assembly'
let viewer
let worker
let waiting = null // the render to do next
let running = null
const fields = new Map()

function numberInput(p, value, commit) {
  const input = make('input', { type: 'number', step: p.step ?? 'any', value, required: true })
  if (p.min !== undefined) Object.assign(input, { min: p.min, max: p.max })
  input.onchange = () => {
    if (input.value === '' || !Number.isFinite(+input.value)) return show()
    commit(Math.min(p.max ?? 1000, Math.max(p.min ?? 0, +input.value)))
  }
  return input
}

function control(p, id) {
  const commit = (value) => {
    values = { ...values, [p.key]: value }
    $('case-preset').value = ''
    changed()
  }
  if (p.type === 'choice') {
    const select = make('select', { id }, ...p.options.map((o) => new Option(labelFor(o.label), o.value)))
    select.onchange = () => commit(p.options[select.selectedIndex].value)
    return { inputs: [select], show: (v) => (select.value = v) }
  }
  if (p.type === 'bool') {
    const input = make('input', { type: 'checkbox', id })
    input.onchange = () => commit(input.checked)
    return { inputs: [input], show: (v) => (input.checked = v) }
  }
  if (p.type === 'numbers') {
    const inputs = p.value.map((v, i) => numberInput(p, v, (n) => commit(values[p.key].with(i, n))))
    inputs[0].id = id
    inputs.forEach((input, i) => input.setAttribute('aria-label', `${labelFor(p.key)}, ${i ? 'depth' : 'width'}`))
    return { inputs, show: (v) => inputs.forEach((input, i) => (input.value = v[i])) }
  }
  const input = numberInput(p, p.value, commit)
  input.id = id
  if (p.max === undefined) return { inputs: [input], show: (v) => (input.value = v) }
  const range = make('input', { type: 'range', min: p.min, max: p.max, step: p.step ?? 1, tabIndex: -1, ariaHidden: 'true' })
  range.oninput = () => commit(+range.value)
  return { inputs: [range, input], show: (v) => (input.value = range.value = v) }
}

function buildForm(groups) {
  for (const g of groups) {
    const grid = make('div', { className: 'grid' })
    const set = make('fieldset', {}, make('legend', { textContent: g.name }), grid)
    for (const p of g.params) {
      const id = `case-${p.key}`
      const c = control(p, id)
      const box = make('div', { className: 'param' }, make('label', { textContent: labelFor(p.key), htmlFor: id }), make('div', { className: 'control' }, ...c.inputs))
      if (p.help) box.append(make('p', { className: 'help', textContent: p.help }))
      grid.append(box)
      fields.set(p.key, { ...c, box, set })
    }
    $('case-form').append(set)
  }
}

function show() {
  for (const [key, field] of fields) {
    field.show(values[key])
    field.box.hidden = !(WHEN[key]?.(values) ?? true)
  }
  for (const { set } of fields.values()) set.hidden = !set.querySelector('.param:not([hidden])')
}

function changed() {
  show()
  draw()
}

// ---- drawing

const say = (text, bad = false) => {
  $('case-status').textContent = text
  $('case-status').classList.toggle('bad', bad)
}

// Only the newest request matters, so older ones that have not started are dropped.
function request(parts, done) {
  waiting = { message: { source, values, parts }, done }
  next()
}

function next() {
  if (running || !waiting) return
  running = waiting
  waiting = null
  worker.postMessage(running.message)
}

function finished({ results, error }) {
  const { done } = running
  running = null
  const { error: reason, notes } = readLog(results?.at(-1)?.log ?? [])
  const problem = error ?? (results.at(-1).stl ? null : (reason ?? 'OpenSCAD stopped without saying why.'))
  $('case-downloads')
    .querySelectorAll('button')
    .forEach((b) => (b.disabled = !!problem))
  if (problem) say(error ? `Could not start OpenSCAD: ${problem}` : `This does not fit. ${problem.replace(/\w+_\w+/g, (word) => (fields.has(word) ? `“${labelFor(word)}”` : word))}.`, true)
  else {
    say('')
    $('case-screws').replaceChildren(...notes.map((textContent) => make('li', { textContent })))
    done(results.map((r) => r.stl))
  }
  next()
}

function draw() {
  const layers = VIEWS[view]
  request(
    layers.map((l) => l.part),
    (stls) => viewer.show(stls.map((stl, i) => ({ stl, ...layers[i] })))
  )
}

function download(part) {
  say('Making the file…')
  request([part], ([stl]) => {
    const href = URL.createObjectURL(new Blob([stl], { type: 'model/stl' }))
    make('a', { href, download: `theremidi-${values.board}-${part}.stl` }).click()
    setTimeout(() => URL.revokeObjectURL(href), 1000)
  })
}

export async function start() {
  say('Loading OpenSCAD…')
  const [scad, presets] = await Promise.all(
    ['case/theremidi.scad', 'case/theremidi.json'].map(async (url) => {
      const reply = await fetch(url)
      if (!reply.ok) throw new Error(`Could not load ${url}`)
      return reply.text()
    })
  )
  source = scad
  const groups = parseScad(scad).filter((g) => g.name !== 'What to show')
  defaults = Object.fromEntries(groups.flatMap((g) => g.params.map((p) => [p.key, p.value])))
  values = { ...defaults }
  buildForm(groups)

  const sets = JSON.parse(presets).parameterSets
  for (const name of Object.keys(sets)) $('case-preset').add(new Option(labelFor(name.replaceAll('-', ' ')), name))
  $('case-preset').onchange = () => {
    const preset = sets[$('case-preset').value]
    if (!preset) return
    values = { ...defaults, ...presetValues(preset) }
    changed()
  }
  $('case-views').onchange = (e) => {
    view = e.target.value
    draw()
  }
  $('case-downloads').onclick = (e) => e.target.dataset.part && download(e.target.dataset.part)
  $('case-form').onsubmit = (e) => e.preventDefault()

  viewer = new Viewer($('case-canvas'))
  if (!viewer.gl) $('case-canvas').hidden = true
  worker = new Worker('case-worker.js', { type: 'module' })
  worker.onmessage = ({ data }) => finished(data)
  worker.onerror = () => finished({ error: 'check your internet connection and reload the page' })
  changed()
}

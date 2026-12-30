import { CMD, VERSION, flatParams, limits, parseReply, schemaHash, setMessage, sysex } from './protocol.js'
import { openMidi, openSerial } from './links.js'
import { PRESETS } from './presets.js'
import { Synth } from './synth.js'

const $ = (id) => document.getElementById(id)
const NOTES = ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B']
const noteName = (n) => NOTES[((n % 12) + 12) % 12] + (Math.floor(n / 12) - 1)
// the antenna reports tenths of Hz, the simulator whatever the range says
const RAW_UNITS = ['', '', ' mm', ' mm', ' Hz', ' mV', '']
// starting points when the kind of sensor changes
const RANGES = { 2: [600, 60], 3: [600, 60], 5: [300, 3000], 6: [30000, 33000] }

const schema = await (await fetch('params.json')).json()
const params = flatParams(schema)
const ids = new Map(params.map((p, i) => [p.key, i]))
const values = new Map(params.map((p) => [p.key, typeof p.default === 'object' ? p.default.esp32s3 : p.default]))
const controls = new Map()
const synth = new Synth()

let link = null
let ready = false
let dirty = false
let needsRestart = false
let dragging = false
let helloTimer = null
let retryTimer = null

// ---- messages to the user

function notice(text) {
  $('notice').textContent = text ?? ''
  $('notice').hidden = !text
}

function refresh() {
  $('settings')
    .querySelectorAll('fieldset')
    .forEach((f) => (f.disabled = !ready))
  document.querySelectorAll('.live').forEach((b) => (b.disabled = !ready))
  $('connect-midi').hidden = $('connect-serial').hidden = !!link
  $('disconnect').hidden = !link
  $('save').textContent = needsRestart ? 'Save and restart' : 'Save to device'
  $('dirty').textContent = !ready ? 'Connect a device to change its settings.' : pinClash() || (dirty ? 'Changes are live but not saved.' : 'All changes are saved.')
}

function pinClash() {
  const v = (k) => values.get(k)
  const used = []
  const tof = (k) => v(k) === 2 || v(k) === 3
  if (v('trs_on')) used.push('trs_pin')
  used.push('led_pin')
  if (v('pitch_sensor') > 1) used.push('pitch_pin')
  if (v('vol_sensor') > 1) used.push('vol_pin')
  if (tof('pitch_sensor') || tof('vol_sensor')) used.push('i2c_sda', 'i2c_scl')
  const seen = new Map()
  for (const key of used) {
    const pin = v(key)
    if (pin < 0) continue
    if (seen.has(pin)) return `Pin ${pin} is used twice: ${params[ids.get(seen.get(pin))].label} and ${params[ids.get(key)].label}.`
    seen.set(pin, key)
  }
  return ''
}

// ---- settings form

function control(p) {
  const [min, max] = limits(p)
  const id = `p-${p.key}`
  const box = document.createElement('div')
  box.className = 'control'
  const commit = (value) => change(p.key, value)
  let show

  if (p.type === 'enum' || p.type === 'note') {
    const select = document.createElement('select')
    const options = p.type === 'enum' ? p.options : Array.from({ length: max - min + 1 }, (_, i) => `${noteName(i + min)} (${i + min})`)
    options.forEach((text, i) => select.add(new Option(text, i + min)))
    select.onchange = () => commit(+select.value)
    show = (v) => (select.value = v)
    select.id = id
    box.append(select)
  } else if (p.type === 'bool') {
    const input = Object.assign(document.createElement('input'), { type: 'checkbox', id })
    input.onchange = () => commit(+input.checked)
    show = (v) => (input.checked = !!v)
    box.append(input)
  } else {
    const input = Object.assign(document.createElement('input'), { type: 'number', id, min, max, step: 1, required: true })
    input.onchange = () => {
      if (input.value === '') return show(values.get(p.key))
      commit(Math.min(max, Math.max(min, Math.round(+input.value))))
    }
    let range
    if (p.type === 'int' && max - min <= 200 && !/_cc$|^channel$|^program$/.test(p.key)) {
      range = Object.assign(document.createElement('input'), { type: 'range', min, max, step: 1, tabIndex: -1 })
      range.setAttribute('aria-hidden', 'true')
      range.oninput = () => commit(+range.value)
      box.append(range)
    }
    if (max > 99999) input.classList.add('wide')
    show = (v) => {
      input.value = v
      if (range) range.value = v
    }
    box.append(input)
    if (p.unit) box.append(Object.assign(document.createElement('span'), { className: 'unit', textContent: p.unit }))
  }
  return { box, show, id }
}

function buildForm() {
  for (const g of schema.groups) {
    const set = document.createElement('fieldset')
    set.append(Object.assign(document.createElement('legend'), { textContent: g.name }))
    set.append(Object.assign(document.createElement('p'), { className: 'help', textContent: g.description }))
    const grid = Object.assign(document.createElement('div'), { className: 'grid' })
    for (const p of g.params) {
      const c = control(p)
      const wrap = Object.assign(document.createElement('div'), { className: 'param' })
      const label = Object.assign(document.createElement('label'), { textContent: p.label, htmlFor: c.id })
      const mark = Object.assign(document.createElement('span'), { className: 'restart', textContent: 'Takes effect after a restart', hidden: true })
      wrap.append(label, c.box)
      if (p.help) {
        const help = Object.assign(document.createElement('p'), { className: 'help', textContent: p.help, id: `${c.id}-help` })
        wrap.append(help)
        c.box.querySelector(`#${c.id}`).setAttribute('aria-describedby', help.id)
      }
      wrap.append(mark)
      grid.append(wrap)
      controls.set(p.key, { ...c, mark })
      c.show(values.get(p.key))
    }
    set.append(grid)
    $('settings').append(set)
  }
}

// Shows a value the device reported.
function show(key, value) {
  values.set(key, value)
  controls.get(key).show(value)
  if (key === 'note_low' || key === 'note_high' || key === 'transpose') drawKeys()
}

// Changes a value on the device. It replies with what it stored.
function change(key, value) {
  const old = values.get(key)
  if (!ready || value === old) return
  link.send(setMessage(ids.get(key), value))
  show(key, value)
  dirty = true
  if (params[ids.get(key)].apply === 'restart') {
    needsRestart = true
    controls.get(key).mark.hidden = false
  }
  const range = /_sensor$/.test(key) && RANGES[value]
  if (range) {
    const axis = key.replace('_sensor', '')
    change(`${axis}_far`, axis === 'vol' && value < 4 ? 400 : range[0])
    change(`${axis}_near`, range[1])
  }
  refresh()
}

function settled() {
  dirty = false
  needsRestart = false
  controls.forEach((c) => (c.mark.hidden = true))
  refresh()
}

// ---- connection

let reopen = null
let boardName = ''

const events = {
  onMessage(bytes) {
    if (bytes[0] !== 0xf0) {
      if (!dragging && ready) synth.handle(bytes)
      return
    }
    const m = parseReply(bytes)
    if (m) replies[m.type](m)
  },
  onClose() {
    const lost = ready
    drop()
    $('status').textContent = lost ? 'Connection lost. Waiting for the device…' : 'Not connected'
    if (lost && reopen) retry()
  }
}

const replies = {
  hello(m) {
    if (ready) return
    clearInterval(helloTimer)
    if (m.version !== VERSION || m.count !== params.length || m.hash !== schemaHash(params)) {
      disconnect()
      notice('The firmware on this board does not match this editor. Update it under Install firmware. Your settings are kept.')
      return
    }
    $('status').textContent = 'Connected, reading settings…'
    boardName = m.name.toUpperCase()
    link.send(sysex(CMD.dump))
  },
  value(m) {
    if (params[m.id]) show(params[m.id].key, m.value)
    if (ready) refresh()
  },
  dumpEnd() {
    ready = true
    $('status').textContent = `Connected to ${boardName}`
    link.send(sysex(CMD.monitor, 1))
    refresh()
  },
  saved(m) {
    if (!m.ok) return notice('The device could not save its settings.')
    const restart = needsRestart
    settled()
    if (restart) link.send(sysex(CMD.restart))
  },
  calibrated(m) {
    if (!m.ok) return notice('That sensor has no reading right now. Hold your hand in its range and try again. If that does not help, check its type and wiring.')
    notice()
    dirty = true
    refresh()
  },
  status: showStatus
}

async function connect(open) {
  clearTimeout(retryTimer)
  notice()
  $('status').textContent = 'Connecting…'
  link = await open()
  refresh()
  // a serial board may still be booting, so keep asking for a few seconds
  let tries = 0
  const hello = () => {
    if (tries++ < 10) return link?.send(sysex(CMD.hello))
    disconnect()
    notice('The device did not answer. Check that it runs the Theremidi firmware.')
  }
  clearInterval(helloTimer)
  helloTimer = setInterval(hello, 500)
  hello()
}

async function start(open) {
  try {
    await connect(open)
  } catch (e) {
    drop()
    $('status').textContent = 'Not connected'
    // closing the port chooser is not an error
    if (e.name !== 'NotFoundError') notice(e.message)
  }
}

function retry(tries = 0) {
  retryTimer = setTimeout(async () => {
    try {
      await connect(reopen)
    } catch {
      drop()
      if (tries < 20) {
        $('status').textContent = 'Waiting for the device…'
        retry(tries + 1)
      } else $('status').textContent = 'Not connected'
    }
  }, 700)
}

function drop() {
  clearInterval(helloTimer)
  link = null
  ready = false
  synth.play(null)
  $('hand').hidden = true
  settled()
}

async function disconnect() {
  const old = link
  clearTimeout(retryTimer)
  if (ready) link.send(sysex(CMD.monitor, 0))
  reopen = null
  drop()
  $('status').textContent = 'Not connected'
  await old?.close()
}

$('connect-midi').onclick = () => {
  reopen = () => openMidi(events)
  start(reopen)
}
$('connect-serial').onclick = () =>
  start(async () => {
    const opened = await openSerial(events)
    reopen = () => openSerial(events, opened.port)
    return opened
  })
$('disconnect').onclick = disconnect

// ---- playing field

const span = () => {
  const t = values.get('transpose')
  const a = values.get('note_low') + t
  const b = values.get('note_high') + t
  return [Math.min(a, b), Math.max(a, b, Math.min(a, b) + 1)]
}
const showNote = (n) => {
  const near = Math.round(n)
  const cents = Math.round((n - near) * 100)
  $('note').textContent = `${noteName(near)} ${cents < 0 ? '−' : '+'}${Math.abs(cents)} cents`
}

function drawKeys() {
  const [lo, hi] = span()
  const keys = $('keys')
  keys.replaceChildren()
  const w = 100 / (hi - lo)
  for (let n = lo; n <= hi; n++) {
    const key = n % 12 === 0 ? document.createElement('b') : [1, 3, 6, 8, 10].includes(n % 12) ? document.createElement('i') : null
    if (!key) continue
    key.style.left = `${(n - lo - (n % 12 ? 0.35 : 0)) * w}%`
    if (n % 12) key.style.width = `${0.7 * w}%`
    else if (n < hi) key.textContent = noteName(n)
    keys.append(key)
  }
}

function placeHand(note, volume, sounding) {
  const [lo, hi] = span()
  const hand = $('hand')
  hand.hidden = false
  hand.style.left = `${Math.min(1, Math.max(0, (note - lo) / (hi - lo))) * 100}%`
  hand.style.height = `${volume * 90}%`
  hand.classList.toggle('silent', !sounding)
}

function showStatus(m) {
  if (!ready) return
  const axes = [
    ['pitch', m.pitchOk, m.pitchRaw],
    ['vol', m.volOk, m.volRaw]
  ]
  axes.forEach(([name, ok, raw], i) => {
    const box = document.querySelector(`.sensor[data-axis="${i}"]`)
    const type = values.get(`${name}_sensor`)
    box.querySelector('.raw').textContent = ok ? `${type === 4 ? (raw / 10).toFixed(1) : raw}${RAW_UNITS[type]}` : type ? 'No reading' : 'Off'
    const far = values.get(`${name}_far`)
    const near = values.get(`${name}_near`)
    const x = ok && far !== near ? Math.min(1, Math.max(0, (raw - far) / (near - far))) : 0
    box.querySelector('.meter i').style.transform = `scaleX(${x})`
  })
  if (dragging) return
  $('hint').hidden = m.pitchPresent
  if (m.pitchPresent) {
    showNote(m.note)
    placeHand(m.note, m.volume, m.gate)
  } else {
    $('note').textContent = m.zeroing ? 'Zeroing: hands away' : '–'
    $('hand').hidden = true
  }
}

async function setSound(on) {
  await (on ? synth.start($('voice').value) : synth.stop())
  $('sound').setAttribute('aria-pressed', on)
  $('sound').textContent = on ? 'Turn sound off' : 'Turn sound on'
}
$('sound').onclick = () => setSound(!synth.running)
$('voice').onchange = () => synth.setVoice($('voice').value)

const field = $('field')
function drag(e) {
  const r = field.getBoundingClientRect()
  const [lo, hi] = span()
  const note = lo + Math.min(1, Math.max(0, (e.clientX - r.left) / r.width)) * (hi - lo)
  const volume = Math.min(1, Math.max(0, 1 - (e.clientY - r.top) / r.height))
  synth.play(note, volume)
  showNote(note)
  placeHand(note, volume, true)
}
field.onpointerdown = (e) => {
  dragging = true
  field.setPointerCapture(e.pointerId)
  $('hint').hidden = true
  if (!synth.running) setSound(true)
  drag(e)
}
field.onpointermove = (e) => dragging && drag(e)
field.onpointerup = field.onpointercancel = () => {
  dragging = false
  synth.play(null)
  $('hand').hidden = true
  $('note').textContent = '–'
}

// ---- actions

document.querySelectorAll('.sensor').forEach((box) =>
  box.querySelectorAll('button').forEach((b) => {
    b.onclick = () => link.send(sysex(CMD.calibrate, +box.dataset.axis, +b.dataset.end))
  })
)

const applyAll = (entries) => {
  for (const [key, value] of Object.entries(entries)) if (ids.has(key) && Number.isInteger(value)) change(key, value)
}

PRESETS.forEach((p, i) => $('preset').add(new Option(p.name, i)))
$('preset').onchange = () => ($('preset-about').textContent = PRESETS[$('preset').value].about)
$('preset').onchange()
$('apply-preset').onclick = () => applyAll(PRESETS[$('preset').value].values)

$('panic').onclick = () => {
  link.send(sysex(CMD.panic))
  synth.play(null)
}
$('save').onclick = () => {
  notice()
  link.send(sysex(CMD.save))
}
$('reset').onclick = () => {
  link.send(sysex(CMD.reset))
  dirty = needsRestart = true
  refresh()
}
$('revert').onclick = () => {
  link.send(sysex(CMD.revert))
  settled()
}
$('export').onclick = () => {
  const url = URL.createObjectURL(new Blob([JSON.stringify(Object.fromEntries(values), null, 2)], { type: 'application/json' }))
  Object.assign(document.createElement('a'), { href: url, download: 'theremidi.json' }).click()
  setTimeout(() => URL.revokeObjectURL(url), 1000)
}
$('import').onclick = () => $('file').click()
$('file').onchange = async () => {
  const file = $('file').files[0]
  $('file').value = ''
  if (!file) return
  try {
    applyAll(JSON.parse(await file.text()))
    notice()
  } catch {
    notice('That file is not a settings export.')
  }
}
$('settings').onsubmit = (e) => e.preventDefault()

// ---- pages. The other two are only loaded when they are opened.

const pages = {
  install: async () => (await import('./install.js')).start({ release: disconnect }),
  case: async () => (await import('./case.js')).start()
}

async function openPage() {
  const name = ['install', 'case'].find((n) => location.hash === `#${n}`) ?? 'play'
  document.querySelectorAll('[data-view]').forEach((el) => (el.hidden = el.dataset.view !== name))
  document.querySelectorAll('nav a').forEach((a) => (a.hash === `#${name}` ? a.setAttribute('aria-current', 'page') : a.removeAttribute('aria-current')))
  notice()
  const load = pages[name]
  delete pages[name]
  try {
    await load?.()
  } catch (e) {
    notice(`This page could not be loaded: ${e.message}`)
  }
}

buildForm()
drawKeys()
refresh()
addEventListener('hashchange', openPage)
openPage()

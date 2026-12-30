import { BOARDS, ESPRESSIF, RASPBERRY, USB_FILTERS, boardFor, espFor, picoFor } from './boards.js'

const ESPTOOL = 'https://cdn.jsdelivr.net/npm/esptool-js@0.8.1/bundle.js'

// An error that is already written for the user
class Plain extends Error {}

const $ = (id) => document.getElementById(id)
const sleep = (ms) => new Promise((done) => setTimeout(done, ms))

let loader = null // talks to the ESP chip that was found
let found = null // its board
let picoPort = null // a Pico that can be restarted into install mode
let busy = false

const say = (text, bad = false) => {
  $('install-status').textContent = text
  $('install-status').classList.toggle('bad', bad)
}
const log = (text) => ($('install-log').textContent += text)

// Asks a board to restart into install mode. Arduino firmware does so when its
// port is opened at this speed.
async function touch(port) {
  try {
    await port.open({ baudRate: 1200 })
    await port.setSignals({ dataTerminalReady: false }).catch(() => {})
  } catch {}
  await port.close().catch(() => {})
}

async function letGo() {
  const old = loader
  loader = found = null
  await old?.transport.disconnect().catch(() => {})
}

async function talk(port) {
  const { ESPLoader, Transport } = await import(ESPTOOL)
  const transport = new Transport(port, false)
  const next = new ESPLoader({ transport, baudrate: 460800, terminal: { clean() {}, writeLine: (s) => log(`${s}\n`), write: log } })
  try {
    await next.main()
  } catch (e) {
    await transport.disconnect().catch(() => {})
    throw e
  }
  return next
}

async function findEsp(port) {
  try {
    return await talk(port)
  } catch (e) {
    log(`${e.message}\n`)
    if (port.getInfo().usbVendorId !== ESPRESSIF) throw e
  }
  // A chip with its own USB may be running firmware that has to be asked. It
  // then comes back as a new device, which the browser may or may not let us use.
  say('Restarting the board…')
  await touch(port)
  await sleep(2500)
  const again = (await navigator.serial.getPorts()).find((p) => p.getInfo().usbVendorId === ESPRESSIF && p.connected !== false)
  if (!again) throw new Plain('The board has restarted into install mode. Press Find my board once more.')
  return await talk(again)
}

async function find() {
  await letGo()
  picoPort = null
  $('install-log').textContent = ''
  const port = await navigator.serial.requestPort({ filters: USB_FILTERS })
  const usb = port.getInfo()
  if (usb.usbVendorId === RASPBERRY) {
    picoPort = port
    const board = picoFor(usb)
    $('install-board').value = (board ?? boardFor('pico')).env
    say(board ? `Found: ${board.name}.` : 'This is a Pico, but it does not say which one. Choose it below.')
    return
  }
  say('Asking the board what it is…')
  loader = await findEsp(port)
  const chip = loader.chip.CHIP_NAME
  found = espFor(chip, usb)
  if (!found) {
    await letGo()
    throw new Plain(`This board has an ${chip} chip, which there is no Theremidi firmware for.`)
  }
  $('install-board').value = found.env
  say(`Found: ${chip}. Ready to install.`)
}

async function manifest(board) {
  const reply = await fetch(`firmware/${board.env}/manifest.json`, { cache: 'no-cache' })
  if (!reply.ok) throw new Plain('This copy of the page has no firmware for that board. Make it with: npm run firmware')
  return reply.json()
}

async function install() {
  const board = boardFor($('install-board').value)
  const info = await manifest(board)
  if (!loader) await find()
  if (!loader) return
  if (board.chip !== loader.chip.CHIP_NAME) throw new Plain(`You chose ${board.name}, but the connected board has an ${loader.chip.CHIP_NAME} chip.`)
  const files = await Promise.all(
    info.parts.map(async ({ file, address }) => {
      const reply = await fetch(`firmware/${board.env}/${file}`, { cache: 'no-cache' })
      if (!reply.ok) throw new Plain(`Could not download ${file}.`)
      return { address, data: new Uint8Array(await reply.arrayBuffer()) }
    })
  )
  const total = files.reduce((n, f) => n + f.data.length, 0)
  const bar = $('install-progress')
  bar.value = 0
  bar.hidden = false
  say('Installing. Leave the board plugged in.')
  try {
    // it reads everything back to check it
    await loader.writeFlash({
      fileArray: files,
      flashMode: 'keep',
      flashFreq: 'keep',
      flashSize: 'keep',
      eraseAll: false,
      compress: true,
      reportProgress: (i, written) => (bar.value = (files.slice(0, i).reduce((n, f) => n + f.data.length, 0) + written) / total)
    })
    // a chip with its own USB can vanish while it restarts, which is fine
    await loader.after('hard_reset').catch((e) => log(`${e.message}\n`))
  } finally {
    bar.hidden = true
    await letGo()
  }
  say(`Version ${info.version} is installed. Press RESET on the board, or unplug it and plug it in again, then connect under Play and settings.`)
}

function explain(e) {
  if (e.name === 'NotFoundError') return 'No board chosen. If yours was not in the list, try another cable: many only carry power.'
  if (e instanceof Plain) return e.message
  if (e.name === 'InvalidStateError' || /open/i.test(e.message)) return 'The port is in use. Close other programs that use the board, and try again.'
  if (/connect|sync|timeout|lost/i.test(e.message)) return 'The board does not answer. Hold its BOOT button, tap RESET, let go of BOOT, and try again.'
  return e.message
}

async function run(action) {
  if (busy) return
  busy = true
  refresh()
  try {
    await action()
  } catch (e) {
    log(`${e.message}\n`)
    await letGo()
    say(explain(e), true)
  }
  busy = false
  refresh()
}

function refresh() {
  const board = boardFor($('install-board').value)
  const serial = !!navigator.serial
  $('install-find').disabled = busy || !serial
  $('install-board').disabled = busy
  $('install-esp').hidden = !!board.drive
  $('install-pico').hidden = !board.drive
  $('install-go').disabled = busy || !serial
  $('install-go').textContent = loader ? 'Install' : 'Find and install'
  document.querySelectorAll('.drive').forEach((el) => (el.textContent = board.drive ?? ''))
  $('pico-hold').hidden = !!picoPort
  $('pico-auto').hidden = !picoPort
  if (!board.drive) return
  const link = $('pico-download')
  link.href = `firmware/${board.env}/theremidi-${board.env}.uf2`
}

export function start({ release }) {
  for (const b of BOARDS) $('install-board').add(new Option(b.name, b.env))
  $('install-board').onchange = refresh
  $('install-find').onclick = () =>
    run(async () => {
      await release()
      await find()
    })
  $('install-go').onclick = () =>
    run(async () => {
      await release()
      await install()
    })
  $('pico-download').onclick = async (e) => {
    e.preventDefault()
    run(async () => {
      const board = boardFor($('install-board').value)
      const info = await manifest(board)
      Object.assign(document.createElement('a'), { href: `firmware/${board.env}/${info.uf2}`, download: info.uf2 }).click()
      if (picoPort) {
        await release()
        await touch(picoPort)
        picoPort = null
        say(`Downloaded version ${info.version}. The board has restarted, and the ${board.drive} drive should appear.`)
      } else say(`Downloaded version ${info.version}.`)
    })
  }
  addEventListener('beforeunload', (e) => busy && e.preventDefault())
  if (!navigator.serial) say('This browser cannot reach USB boards. Use Chrome or Edge on a computer. A Pico needs no such thing: choose it below.')
  refresh()
}

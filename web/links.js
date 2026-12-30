import { MidiStream } from './protocol.js'

// Two ways to reach a device. Both have send(bytes) and close(), and call
// onMessage(bytes) and onClose().

const isOurs = (port) => /theremidi/i.test(port.name) && port.state === 'connected'
const isBluetooth = (port) => /bluetooth/i.test(port.name)
let access

export async function openMidi({ onMessage, onClose }) {
  if (!navigator.requestMIDIAccess) throw new Error('This browser has no Web MIDI. Use Chrome, Edge or Firefox.')
  access ??= await navigator.requestMIDIAccess({ sysex: true })
  // Over both USB and Bluetooth it is there twice. Take USB, and never the
  // input of one with the output of the other.
  const [inputs, outputs] = [access.inputs, access.outputs].map((ports) => [...ports.values()].filter(isOurs).sort((a, b) => isBluetooth(a) - isBluetooth(b)))
  const input = inputs[0]
  const output = outputs.find((port) => port.name === input?.name) ?? outputs[0]
  if (!input || !output) throw new Error('No Theremidi found. Over USB, check the cable, and that it is in the board’s native USB port. Over Bluetooth, connect it in your computer’s Bluetooth MIDI settings first.')
  await Promise.all([input.open(), output.open()])
  const stop = () => {
    input.onmidimessage = null
    access.removeEventListener('statechange', changed)
  }
  const changed = (e) => {
    if ((e.port.id === input.id || e.port.id === output.id) && e.port.state === 'disconnected') {
      stop()
      onClose()
    }
  }
  input.onmidimessage = (e) => onMessage(e.data)
  access.addEventListener('statechange', changed)
  return { send: (bytes) => output.send(bytes), close: stop }
}

// Boards without native USB speak the same bytes over their serial chip.
export async function openSerial({ onMessage, onClose }, knownPort) {
  if (!navigator.serial) throw new Error('This browser has no Web Serial. Use Chrome or Edge.')
  const port = knownPort ?? (await navigator.serial.requestPort())
  await port.open({ baudRate: 460800 })
  // on many boards these lines are wired to reset and boot mode
  await port.setSignals({ dataTerminalReady: false, requestToSend: false }).catch(() => {})
  const reader = port.readable.getReader()
  const writer = port.writable.getWriter()
  const stream = new MidiStream(onMessage)
  let closed = false
  const close = async () => {
    if (closed) return
    closed = true
    await reader.cancel().catch(() => {})
    reader.releaseLock()
    writer.releaseLock()
    await port.close().catch(() => {})
  }
  ;(async () => {
    try {
      while (true) {
        const { value, done } = await reader.read()
        if (done) break
        stream.feed(value)
      }
    } catch {}
    if (!closed) {
      await close()
      onClose()
    }
  })()
  return { port, send: (bytes) => writer.write(new Uint8Array(bytes)).catch(() => {}), close }
}

// The editor's half of the SysEx protocol. lib/theremin/sysex.h is the other.

const ID = [0x7d, 0x54, 0x4d]
export const VERSION = 1
export const CMD = { hello: 1, get: 2, set: 3, dump: 4, save: 5, reset: 6, calibrate: 7, monitor: 8, panic: 9, restart: 10, revert: 11 }
const REPLY = 0x40

export const flatParams = (schema) => schema.groups.flatMap((g) => g.params)

export function limits(p) {
  if (p.type === 'enum') return [0, p.options.length - 1]
  if (p.type === 'bool') return [0, 1]
  if (p.type === 'pin') return [-1, 48]
  return [p.min, p.max]
}

// Same as schema_hash in scripts/gen_params.py. If they differ, the firmware
// was built from another params.json and the parameter numbers do not match.
export function schemaHash(params) {
  let h = 0x811c9dc5
  for (const p of params) {
    const [lo, hi] = limits(p)
    for (const c of new TextEncoder().encode(`${p.key}:${lo}:${hi};`)) h = Math.imul(h ^ c, 0x01000193) >>> 0
  }
  return h & 0x0fffffff
}

export const encodeI32 = (v) => [0, 7, 14, 21, 28].map((s) => ((v >>> 0) >>> s) & 0x7f)
export const decodeI32 = (d) => d.slice(0, 5).reduce((n, b, i) => n | (b << (7 * i)), 0)
const u14 = (v) => [v & 0x7f, v >> 7]
const readU14 = (d) => d[0] | (d[1] << 7)

export const sysex = (cmd, ...data) => [0xf0, ...ID, cmd, ...data, 0xf7]
export const setMessage = (id, value) => sysex(CMD.set, ...u14(id), ...encodeI32(value))

// Turns a received SysEx message into an object, or null if it is not ours.
export function parseReply(bytes) {
  const m = Array.from(bytes)
  if (m[0] !== 0xf0 || m.at(-1) !== 0xf7 || ID.some((b, i) => m[i + 1] !== b)) return null
  const d = m.slice(5, -1)
  switch (m[4] - REPLY) {
    case CMD.hello:
      return { type: 'hello', version: d[0], count: readU14(d.slice(1)), hash: decodeI32(d.slice(3)), name: String.fromCharCode(...d.slice(8)) }
    case CMD.get:
      return { type: 'value', id: readU14(d), value: decodeI32(d.slice(2)) }
    case CMD.dump:
      return { type: 'dumpEnd' }
    case CMD.save:
      return { type: 'saved', ok: !!d[0] }
    case CMD.calibrate:
      return { type: 'calibrated', ok: !!d[0] }
    case CMD.monitor:
      return {
        type: 'status',
        pitchPresent: !!(d[0] & 1),
        volPresent: !!(d[0] & 2),
        gate: !!(d[0] & 4),
        pitchOk: !!(d[0] & 8),
        volOk: !!(d[0] & 16),
        zeroing: !!(d[0] & 32),
        pitchRaw: decodeI32(d.slice(1)),
        volRaw: decodeI32(d.slice(6)),
        position: readU14(d.slice(11)) / 16383,
        volume: readU14(d.slice(13)) / 16383,
        note: readU14(d.slice(15)) / 100
      }
  }
  return null
}

// Splits a serial byte stream into MIDI messages. Text and other noise from a
// booting board is skipped.
export class MidiStream {
  constructor(onMessage) {
    this.onMessage = onMessage
    this.buf = []
  }

  feed(bytes) {
    for (const b of bytes) {
      if (b >= 0xf8) continue
      if (b === 0xf7 && this.buf[0] === 0xf0) {
        this.emit([...this.buf, b])
      } else if (b & 0x80) {
        this.buf = b > 0xf0 ? [] : [b]
      } else if (this.buf.length) {
        this.buf.push(b)
        const kind = this.buf[0] >> 4
        if (kind !== 0xf && this.buf.length === (kind === 0xc || kind === 0xd ? 2 : 3)) this.emit(this.buf)
        else if (this.buf.length > 256) this.buf = []
      }
    }
  }

  emit(message) {
    this.buf = []
    this.onMessage(message)
  }
}

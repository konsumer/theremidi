import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { execFileSync } from 'node:child_process'
import { test } from 'node:test'
import { CMD, MidiStream, decodeI32, encodeI32, flatParams, limits, parseReply, schemaHash, setMessage, sysex } from '../../web/protocol.js'
import { PRESETS } from '../../web/presets.js'
import { Synth } from '../../web/synth.js'

const root = new URL('../../', import.meta.url)
const schema = JSON.parse(readFileSync(new URL('web/params.json', root)))
const params = flatParams(schema)

test('the schema hash matches the firmware', () => {
  execFileSync('python3', ['scripts/gen_params.py'], { cwd: root })
  const header = readFileSync(new URL('lib/theremin/params_gen.h', root), 'utf8')
  assert.equal(schemaHash(params), parseInt(header.match(/SCHEMA_HASH 0x(\w+)/)[1], 16))
})

test('numbers survive encoding', () => {
  for (const v of [0, 1, -1, -50, 127, 128, 5003000, 100000000, -(2 ** 31), 2 ** 31 - 1]) assert.equal(decodeI32(encodeI32(v)), v)
  // the same bytes are checked in test/test_core/test_main.cpp
  assert.deepEqual(encodeI32(-50), [0x4e, 0x7f, 0x7f, 0x7f, 0x0f])
})

test('messages hold only 7-bit data', () => {
  for (const b of setMessage(300, -1).slice(1, -1)) assert.ok(b < 0x80)
})

test('replies are parsed', () => {
  assert.deepEqual(parseReply(sysex(0x42, 5, 0, ...encodeI32(-7))), { type: 'value', id: 5, value: -7 })
  assert.equal(parseReply([0xf0, 0x41, 1, 0xf7]), null)
  assert.equal(parseReply(sysex(CMD.set)), null)
})

test('serial noise is skipped', () => {
  const got = []
  const s = new MidiStream((m) => got.push(m))
  s.feed(new TextEncoder().encode('ets Jun  8 2016 rst:0x1\r\n'))
  s.feed([0xff, 0x90, 60])
  s.feed([100, 0xf0, 1, 2, 0xf7, 0xd0, 5])
  assert.deepEqual(got, [
    [0x90, 60, 100],
    [0xf0, 1, 2, 0xf7],
    [0xd0, 5]
  ])
})

test('presets use real settings and allowed values', () => {
  const byKey = new Map(params.map((p) => [p.key, p]))
  for (const { name, values } of PRESETS) {
    for (const [key, value] of Object.entries(values)) {
      assert.ok(byKey.has(key), `${name}: ${key}`)
      const [lo, hi] = limits(byKey.get(key))
      assert.ok(value >= lo && value <= hi, `${name}: ${key}`)
    }
  }
})

test('the synth obeys the bend range it is sent', () => {
  const s = new Synth()
  for (const m of [
    [0xb0, 101, 0],
    [0xb0, 100, 0],
    [0xb0, 6, 48],
    [0xb0, 101, 127],
    [0xb0, 100, 127],
    [0xb0, 6, 2],
    [0x90, 60, 100],
    [0xe0, 0, 96]
  ])
    s.handle(m)
  assert.equal(s.range, 48)
  assert.equal(s.note + ((s.bend - 8192) / 8192) * s.range, 84)
  s.handle([0x80, 60, 0])
  assert.equal(s.note, null)
})

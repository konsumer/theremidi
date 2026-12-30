import assert from 'node:assert/strict'
import { existsSync, readFileSync } from 'node:fs'
import { test } from 'node:test'
import { BOARDS, boardFor, espFor, picoFor } from '../../web/boards.js'
import { defines, parseScad, presetValues, readLog } from '../../web/scad.js'
import { readStl } from '../../web/viewer.js'

const read = (path) => readFileSync(new URL(`../../${path}`, import.meta.url), 'utf8')
const groups = parseScad(read('web/case/theremidi.scad'))
const params = new Map(groups.flatMap((g) => g.params.map((p) => [p.key, p])))

test('every board has a PlatformIO env, and the other way round', () => {
  const envs = [...read('platformio.ini').matchAll(/^\[env:(.+)\]$/gm)].map((m) => m[1]).filter((e) => e !== 'native')
  assert.deepEqual(BOARDS.map((b) => b.env).sort(), envs.sort())
})

test('boards are recognised', () => {
  assert.equal(espFor('ESP32-S3', { usbVendorId: 0x303a }).env, 'esp32s3')
  assert.equal(espFor('ESP32', { usbVendorId: 0x10c4 }).env, 'esp32')
  assert.equal(espFor('ESP32-C3', { usbVendorId: 0x10c4 }).env, 'esp32c3')
  assert.equal(espFor('ESP32-C3', { usbVendorId: 0x303a }).env, 'esp32c3-native-usb')
  assert.equal(espFor('ESP32-H2', { usbVendorId: 0x303a }), undefined)
  assert.equal(picoFor({ usbVendorId: 0x2e8a, usbProductId: 0xf00f }).env, 'pico2w')
  assert.equal(picoFor({ usbVendorId: 0x2e8a, usbProductId: 5 }), undefined)
  assert.equal(picoFor({ usbVendorId: 0x303a, usbProductId: 0x000a }), undefined)
})

test('case options are read from the OpenSCAD file', () => {
  assert.equal(params.get('board').type, 'choice')
  assert.deepEqual(params.get('board').options[2], { value: 'pico', label: 'Raspberry Pi Pico or Pico 2' })
  assert.deepEqual(params.get('telescopic_bolt').options[0], { value: 2.5, label: '2.5' })
  assert.deepEqual(params.get('width'), { key: 'width', value: 210, help: '', type: 'number', min: 170, step: 1, max: 300 })
  assert.deepEqual(params.get('oscillator_size').value, [30, 40])
  assert.equal(params.get('oscillator_boards').type, 'bool')
  assert.match(params.get('fit').help, /Raise it/)
  assert.ok(!params.has('corner')) // hidden
  // a default that is not one of its own choices would show an empty list
  for (const p of params.values())
    if (p.options)
      assert.ok(
        p.options.some((o) => o.value === p.value),
        p.key
      )
})

test('case presets use real options', () => {
  for (const [name, preset] of Object.entries(JSON.parse(read('web/case/theremidi.json')).parameterSets)) {
    for (const [key, value] of Object.entries(presetValues(preset))) {
      const p = params.get(key)
      assert.ok(p, `${name}: ${key}`)
      if (p.options)
        assert.ok(
          p.options.some((o) => o.value === value),
          `${name}: ${key}`
        )
      else assert.equal(typeof value, typeof p.value, `${name}: ${key}`)
    }
  }
})

test('OpenSCAD is told and understood', () => {
  assert.deepEqual(defines({ board: 'pico', size: [30, 40], on: true }), ['-D', 'board="pico"', '-D', 'size=[30,40]', '-D', 'on=true'])
  assert.deepEqual(readLog(['ECHO: "Lid: 8 screws"', 'Status: NoError']), { error: undefined, notes: ['Lid: 8 screws'] })
  assert.equal(readLog([`ERROR: Assertion '(a < b)' failed: "Too high: lower it" in file /case.scad, line 159`]).error, 'Too high: lower it')
})

test('STL files are read', () => {
  const stl = new Uint8Array(84 + 50)
  const data = new DataView(stl.buffer)
  data.setUint32(80, 1, true)
  ;[0, 0, 0, 2, 0, 0, 0, 3, 0].forEach((v, i) => data.setFloat32(96 + i * 4, v, true))
  const mesh = readStl(stl)
  assert.equal(mesh.count, 3)
  assert.deepEqual(
    [mesh.min, mesh.max],
    [
      [0, 0, 0],
      [2, 3, 0]
    ]
  )
  assert.deepEqual([...mesh.data.slice(3, 6)], [0, 0, 1])
})

test('the pages have every element their code asks for', () => {
  const html = read('web/index.html')
  for (const file of ['app', 'install', 'case']) {
    for (const [, id] of read(`web/${file}.js`).matchAll(/\$\('([\w-]+)'\)/g)) assert.ok(html.includes(`id="${id}"`), `${file}.js: ${id}`)
  }
  assert.ok(existsSync(new URL('../../web/case/README.md', import.meta.url)))
  assert.equal(boardFor('nothing'), undefined)
})

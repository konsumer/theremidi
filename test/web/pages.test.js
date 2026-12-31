import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { test } from 'node:test'
import { BOARDS, boardFor, espFor, picoFor } from '../../web/boards.js'

const read = (path) => readFileSync(new URL(`../../${path}`, import.meta.url), 'utf8')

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

test('the pages have every element their code asks for', () => {
  const html = read('web/index.html')
  for (const file of ['app', 'install']) {
    for (const [, id] of read(`web/${file}.js`).matchAll(/\$\('([\w-]+)'\)/g)) assert.ok(html.includes(`id="${id}"`), `${file}.js: ${id}`)
  }
  assert.equal(boardFor('nothing'), undefined)
})

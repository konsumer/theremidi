// The boards there is firmware for. env is the PlatformIO env, and the folder
// in web/firmware. chip is what the ESP boot program calls itself.
export const BOARDS = [
  { env: 'esp32s3', name: 'ESP32-S3', chip: 'ESP32-S3' },
  { env: 'esp32s2', name: 'ESP32-S2', chip: 'ESP32-S2' },
  { env: 'esp32', name: 'ESP32 (original)', chip: 'ESP32' },
  { env: 'esp32c3', name: 'ESP32-C3 with a USB-serial chip', chip: 'ESP32-C3' },
  { env: 'esp32c3-native-usb', name: 'ESP32-C3 without one (such as the Super Mini)', chip: 'ESP32-C3' },
  { env: 'esp32c6', name: 'ESP32-C6', chip: 'ESP32-C6' },
  { env: 'pico', name: 'Raspberry Pi Pico', drive: 'RPI-RP2', usb: 0x000a },
  { env: 'picow', name: 'Raspberry Pi Pico W', drive: 'RPI-RP2', usb: 0xf00a },
  { env: 'pico2', name: 'Raspberry Pi Pico 2', drive: 'RP2350', usb: 0x000f },
  { env: 'pico2w', name: 'Raspberry Pi Pico 2 W', drive: 'RP2350', usb: 0xf00f }
]

export const ESPRESSIF = 0x303a
export const RASPBERRY = 0x2e8a
// the makers of boards, and of the USB-serial chips on them
export const USB_FILTERS = [ESPRESSIF, RASPBERRY, 0x10c4, 0x1a86, 0x0403].map((usbVendorId) => ({ usbVendorId }))

export const boardFor = (env) => BOARDS.find((b) => b.env === env)

// A Pico that runs this firmware, or anything else made with the same Arduino
// core, says which model it is. Other firmware does not.
export const picoFor = (usb) => BOARDS.find((b) => b.drive && usb.usbVendorId === RASPBERRY && b.usb === usb.usbProductId)

// The two kinds of ESP32-C3 board differ in what their USB socket leads to:
// the chip itself, or a separate USB-serial chip.
export function espFor(chip, usb) {
  if (chip === 'ESP32-C3') return boardFor(usb.usbVendorId === ESPRESSIF ? 'esp32c3-native-usb' : 'esp32c3')
  return BOARDS.find((b) => b.chip === chip)
}

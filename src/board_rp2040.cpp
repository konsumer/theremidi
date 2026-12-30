#ifdef ARDUINO_ARCH_RP2040
#include <Adafruit_TinyUSB.h>
#include <EEPROM.h>
#include <Wire.h>
#include <hardware/clocks.h>
#include <hardware/pio.h>
#include <hardware/pio_instructions.h>

#include "board.h"

const char* boardName() {
#ifdef PICO_RP2350
  return "rp2350";
#else
  return "rp2040";
#endif
}

bool boardPinOk(int pin) {
#if PICO_CYW43_SUPPORTED
  if ((pin >= 23 && pin <= 25) || pin == 29) {
    return false;  // wired to the radio
  }
#endif
  return pin >= 0 && pin < __GPIOCNT;
}

bool boardAnalogOk(int pin) {
  return pin >= A0 && pin <= A3 && boardPinOk(pin);
}

static const size_t EEPROM_SIZE = 4096;

bool boardStore(const uint8_t* data, size_t len) {
  if (len + 2 > EEPROM_SIZE) {
    return false;
  }
  EEPROM.begin(EEPROM_SIZE);
  EEPROM.write(0, len & 0xFF);
  EEPROM.write(1, len >> 8);
  for (size_t i = 0; i < len; i++) {
    EEPROM.write(i + 2, data[i]);
  }
  return EEPROM.end();
}

size_t boardLoad(uint8_t* data, size_t max) {
  EEPROM.begin(EEPROM_SIZE);
  size_t len = EEPROM.read(0) | EEPROM.read(1) << 8;
  if (len > max || len + 2 > EEPROM_SIZE) {
    len = 0;
  }
  for (size_t i = 0; i < len; i++) {
    data[i] = EEPROM.read(i + 2);
  }
  return len;
}

void boardRestart() {
  delay(50);
  rp2040.reboot();
}

bool boardButton() {
  return BOOTSEL;
}

bool boardI2C(int sda, int scl) {
  // only some pins can be I2C0; the calls refuse the others
  if (!Wire.setSDA(sda) || !Wire.setSCL(scl)) {
    return false;
  }
  Wire.setClock(400000);
  Wire.setTimeout(20);
  Wire.begin();
  return true;
}

static Adafruit_USBD_MIDI usbMidi;

void usbBegin() {
  TinyUSBDevice.setProductDescriptor("Theremidi");
  usbMidi.setCableName(1, "Theremidi");
  usbMidi.begin();
  // the core has already started USB for the serial port: enumerate again
  if (TinyUSBDevice.mounted()) {
    TinyUSBDevice.detach();
    delay(10);
    TinyUSBDevice.attach();
  }
}
bool usbReady() {
  return TinyUSBDevice.mounted() && !TinyUSBDevice.suspended();
}
bool usbWrite(uint8_t* packet) {
  return usbMidi.writePacket(packet);
}
bool usbRead(uint8_t* packet) {
  return usbMidi.readPacket(packet);
}

// The usual WS2812 program: 10 cycles per bit, line driven by side-set.
static const uint16_t ledCode[] = {0x6221, 0x1123, 0x1400, 0xA442};
static const pio_program_t ledProgram = {.instructions = ledCode, .length = 4, .origin = -1};

void boardLed(int pin, uint8_t a, uint8_t b, uint8_t c) {
  static PIO pio = nullptr;
  static uint sm;
  static bool failed = false;
  if (!pio) {
    uint offset;
    if (failed || !pio_claim_free_sm_and_add_program(&ledProgram, &pio, &sm, &offset)) {
      failed = true;
      pio = nullptr;
      return;
    }
    pio_gpio_init(pio, pin);
    pio_sm_set_consecutive_pindirs(pio, sm, pin, 1, true);
    pio_sm_config conf = pio_get_default_sm_config();
    sm_config_set_wrap(&conf, offset, offset + 3);
    sm_config_set_sideset(&conf, 1, false, false);
    sm_config_set_sideset_pins(&conf, pin);
    sm_config_set_out_shift(&conf, false, true, 24);
    sm_config_set_clkdiv(&conf, clock_get_hz(clk_sys) / 8000000.0f);
    pio_sm_init(pio, sm, offset, &conf);
    pio_sm_set_enabled(pio, sm, true);
  }
  if (!pio_sm_is_tx_fifo_full(pio, sm)) {
    pio_sm_put(pio, sm, (uint32_t)a << 24 | (uint32_t)b << 16 | (uint32_t)c << 8);
  }
}

uint32_t boardTouch(int) {
  return 0;
}

// A PIO serial port can use any pin.
static SerialPIO* trs = nullptr;

void trsBegin(int pin, bool invert) {
  trs = new SerialPIO(pin, NOPIN);
  if (invert) {
    trs->setInvertTX(true);
  }
  trs->begin(31250);
}
void trsWrite(const uint8_t* data, size_t len) {
  if (trs) {
    trs->write(data, len);
  }
}

// PIO program: add up 2-cycle ticks for CYCLES periods of the input, push the
// total, repeat without a gap. Each period costs 2 more cycles, each push 4.
static const uint32_t CYCLES = 512;
static uint16_t counterCode[9];
static const pio_program_t counterProgram = {.instructions = counterCode, .length = 9, .origin = -1};

struct Counter {
  PIO pio;
  uint sm;
  double cycles = 0, clocks = 0;
};

bool Antenna::begin(int pin) {
  counterCode[0] = pio_encode_mov(pio_y, pio_osr);
  counterCode[1] = pio_encode_mov_not(pio_x, pio_null);
  counterCode[2] = pio_encode_jmp_x_dec(3);  // input is high
  counterCode[3] = pio_encode_jmp_pin(2);
  counterCode[4] = pio_encode_jmp_pin(6);  // input is low
  counterCode[5] = pio_encode_jmp_x_dec(4);
  counterCode[6] = pio_encode_jmp_y_dec(2);  // rising edge
  counterCode[7] = pio_encode_mov_not(pio_isr, pio_x);
  counterCode[8] = pio_encode_push(false, false);

  Counter* c = new Counter;
  uint offset;
  if (!pio_claim_free_sm_and_add_program(&counterProgram, &c->pio, &c->sm, &offset)) {
    delete c;
    return false;
  }
  pinMode(pin, INPUT);
  pio_sm_config conf = pio_get_default_sm_config();
  sm_config_set_wrap(&conf, offset, offset + 8);
  sm_config_set_jmp_pin(&conf, pin);
  pio_sm_init(c->pio, c->sm, offset, &conf);
  pio_sm_put(c->pio, c->sm, CYCLES - 1);
  pio_sm_exec(c->pio, c->sm, pio_encode_pull(false, true));
  pio_sm_set_enabled(c->pio, c->sm, true);
  impl = c;
  return true;
}

bool Antenna::read(float minSeconds, float& hz) {
  Counter* c = (Counter*)impl;
  if (!c) {
    return false;
  }
  while (!pio_sm_is_rx_fifo_empty(c->pio, c->sm)) {
    c->clocks += 2.0 * pio_sm_get(c->pio, c->sm) + 2 * CYCLES + 4;
    c->cycles += CYCLES;
  }
  double clock = clock_get_hz(clk_sys);
  if (!c->cycles || c->clocks < minSeconds * clock) {
    return false;
  }
  hz = c->cycles * clock / c->clocks;
  c->cycles = c->clocks = 0;
  return true;
}
#endif

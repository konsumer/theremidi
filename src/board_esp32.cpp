#ifdef ARDUINO_ARCH_ESP32
#include <Preferences.h>
#include <Wire.h>
#include <driver/gpio.h>

#include "board.h"

const char* boardName() {
  return CONFIG_IDF_TARGET;
}

bool boardPinOk(int pin) {
  if (pin < 0 || pin >= SOC_GPIO_PIN_COUNT || !GPIO_IS_VALID_GPIO(pin) || pin == BOOT_PIN) {
    return false;
  }
  // flash, USB and serial console pins
#if CONFIG_IDF_TARGET_ESP32
  return !(pin >= 6 && pin <= 11) && pin != 1 && pin != 3;
#elif CONFIG_IDF_TARGET_ESP32S3
  return !(pin >= 26 && pin <= 32) && pin != 19 && pin != 20;
#elif CONFIG_IDF_TARGET_ESP32S2
  return !(pin >= 26 && pin <= 32) && pin != 19 && pin != 20;
#elif CONFIG_IDF_TARGET_ESP32C3
  return pin < 11;
#elif CONFIG_IDF_TARGET_ESP32C6
  return pin < 24 && pin != 12 && pin != 13 && pin != 16 && pin != 17;
#else
  return true;
#endif
}

bool boardAnalogOk(int pin) {
  return pin >= 0 && digitalPinToAnalogChannel(pin) >= 0;
}

bool boardStore(const uint8_t* data, size_t len) {
  Preferences nvs;
  if (!nvs.begin("theremidi")) {
    return false;
  }
  bool ok = nvs.putBytes("params", data, len) == len;
  nvs.end();
  return ok;
}

size_t boardLoad(uint8_t* data, size_t max) {
  Preferences nvs;
  if (!nvs.begin("theremidi", true)) {
    return 0;
  }
  size_t len = nvs.getBytesLength("params");
  len = len && len <= max ? nvs.getBytes("params", data, max) : 0;
  nvs.end();
  return len;
}

void boardRestart() {
  delay(50);
  ESP.restart();
}

bool boardButton() {
  static bool ready = false;
  if (!ready) {
    pinMode(BOOT_PIN, INPUT_PULLUP);
    ready = true;
  }
  return !digitalRead(BOOT_PIN);
}

bool boardI2C(int sda, int scl) {
  return Wire.begin(sda, scl, 400000);
}

#if HOST_IS_USB_MIDI
#include <USB.h>
#include <USBMIDI.h>

static USBMIDI usbMidi("Theremidi");

void usbBegin() {
  usbMidi.begin();
  USB.begin();
}
bool usbReady() {
  return tud_mounted() && !tud_suspended();
}
bool usbWrite(uint8_t* packet) {
  return usbMidi.writePacket((midiEventPacket_t*)packet);
}
bool usbRead(uint8_t* packet) {
  return usbMidi.readPacket((midiEventPacket_t*)packet);
}
#endif

#if HAS_BLE
#include <NimBLEDevice.h>
#include <ble.h>
#include <freertos/stream_buffer.h>

// The callbacks run in the Bluetooth task; the rest runs in the main loop.
static NimBLECharacteristic* bleIo = nullptr;
static StreamBufferHandle_t bleInbox = nullptr;
static volatile uint16_t blePeer = BLE_HS_CONN_HANDLE_NONE;

class BleServerEvents : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* server, NimBLEConnInfo& info) override {
    // ask for 11.25 to 15 ms between transfers, the fastest that Apple allows
    server->updateConnParams(info.getConnHandle(), 9, 12, 0, 400);
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
    blePeer = BLE_HS_CONN_HANDLE_NONE;
  }
};

class BleIoEvents : public NimBLECharacteristicCallbacks {
  void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo& info, uint16_t value) override {
    blePeer = value & 1 ? info.getConnHandle() : BLE_HS_CONN_HANDLE_NONE;
  }
  void onWrite(NimBLECharacteristic* io, NimBLEConnInfo&) override {
    NimBLEAttValue value = io->getValue();
    uint8_t packet[BLE_ATT_ATTR_MAX_LEN];
    size_t len = value.size() < sizeof(packet) ? value.size() : sizeof(packet);
    memcpy(packet, value.data(), len);
    xStreamBufferSend(bleInbox, packet, bleUnpack(packet, len), 0);
    io->setValue(nullptr, 0);  // reading it must return nothing
  }
};

void bleBegin() {
  static BleServerEvents serverEvents;
  static BleIoEvents ioEvents;
  bleInbox = xStreamBufferCreate(2048, 1);
  if (!bleInbox || !NimBLEDevice::init("Theremidi")) {
    return;
  }
  // Pairing is optional and never asks for a code. Windows wants it.
  NimBLEDevice::setSecurityAuth(true, false, true);
  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(&serverEvents, false);
  server->advertiseOnDisconnect(true);
  // these two ids are fixed by the Bluetooth MIDI standard
  NimBLEService* service = server->createService("03B80E5A-EDE8-4B33-A751-6CE34EC4C700");
  bleIo = service->createCharacteristic("7772E5DB-3868-4112-A1A9-F2669D106BF3", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::NOTIFY);
  bleIo->setCallbacks(&ioEvents);
  NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
  advertising->enableScanResponse(true);  // the name does not fit beside the id
  advertising->addServiceUUID(service->getUUID());
  advertising->setName("Theremidi");
  advertising->start();
}
bool bleReady() {
  return blePeer != BLE_HS_CONN_HANDLE_NONE;
}
size_t bleMax() {
  uint16_t mtu = NimBLEDevice::getServer()->getPeerMTU(blePeer);
  return mtu > 23 ? mtu - 3 : 20;
}
bool bleWrite(const uint8_t* data, size_t len) {
  uint16_t peer = blePeer;
  return peer != BLE_HS_CONN_HANDLE_NONE && bleIo->notify(data, len, peer);
}
size_t bleRead(uint8_t* data, size_t max) {
  return bleInbox ? xStreamBufferReceive(bleInbox, data, max, 0) : 0;
}
#endif

void boardLed(int pin, uint8_t a, uint8_t b, uint8_t c) {
  rgbLedWrite(pin, b, a, c);  // this call takes red, green, blue and sends green first
}

uint32_t boardTouch(int pin) {
#if SOC_TOUCH_SENSOR_SUPPORTED
  return pin >= 0 && digitalPinToTouchChannel(pin) >= 0 ? touchRead(pin) : 0;
#else
  return 0;
#endif
}

void trsBegin(int pin, bool invert) {
  Serial1.setTxBufferSize(256);
  Serial1.begin(31250, SERIAL_8N1, -1, pin);
  if (invert) {
    Serial1.setTxInvert(true);
  }
}
void trsWrite(const uint8_t* data, size_t len) {
  Serial1.write(data, len);
}

#if SOC_MCPWM_SUPPORTED
#include <driver/mcpwm_cap.h>

// The capture unit stamps every 128th edge with an 80 MHz (or faster) clock.
static const uint32_t PRESCALE = 128;

struct Capture {
  portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
  uint32_t first = 0, last = 0, edges = 0;
};
static mcpwm_cap_timer_handle_t capTimer = nullptr;
static uint32_t capHz = 0;

static bool IRAM_ATTR onCapture(mcpwm_cap_channel_handle_t, const mcpwm_capture_event_data_t* e, void* arg) {
  Capture* c = (Capture*)arg;
  portENTER_CRITICAL_ISR(&c->lock);
  if (!c->edges) {
    c->first = e->cap_value;
  }
  c->last = e->cap_value;
  c->edges++;
  portEXIT_CRITICAL_ISR(&c->lock);
  return false;
}

bool Antenna::begin(int pin) {
  if (!capTimer) {
    mcpwm_capture_timer_config_t t = {};
    t.clk_src = MCPWM_CAPTURE_CLK_SRC_DEFAULT;
    if (mcpwm_new_capture_timer(&t, &capTimer) != ESP_OK) {
      capTimer = nullptr;
      return false;
    }
    mcpwm_capture_timer_get_resolution(capTimer, &capHz);
    mcpwm_capture_timer_enable(capTimer);
    mcpwm_capture_timer_start(capTimer);
  }
  Capture* c = new Capture;
  mcpwm_cap_channel_handle_t channel;
  mcpwm_capture_channel_config_t conf = {};
  conf.gpio_num = (gpio_num_t)pin;
  conf.prescale = PRESCALE;
  conf.flags.pos_edge = true;
  mcpwm_capture_event_callbacks_t cb = {};
  cb.on_cap = onCapture;
  if (mcpwm_new_capture_channel(capTimer, &conf, &channel) != ESP_OK || mcpwm_capture_channel_register_event_callbacks(channel, &cb, c) != ESP_OK || mcpwm_capture_channel_enable(channel) != ESP_OK) {
    delete c;
    return false;
  }
  impl = c;
  return true;
}

bool Antenna::read(float minSeconds, float& hz) {
  Capture* c = (Capture*)impl;
  if (!c) {
    return false;
  }
  portENTER_CRITICAL(&c->lock);
  uint32_t ticks = c->last - c->first, edges = c->edges;
  bool ok = edges > 1 && ticks >= minSeconds * capHz;
  if (ok) {
    c->first = c->last;  // the next window starts where this one ended
    c->edges = 1;
  }
  portEXIT_CRITICAL(&c->lock);
  if (ok) {
    hz = (double)(edges - 1) * PRESCALE * capHz / ticks;
  }
  return ok;
}
#else
bool Antenna::begin(int) {
  return false;
}
bool Antenna::read(float, float&) {
  return false;
}
#endif
#endif

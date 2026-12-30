#include <ble.h>

#include "board.h"
#include "sensors.h"

// Queues outgoing bytes, so playing never waits for the computer.
class HostPort : public MidiSink {
 public:
  bool ready() override {
    return count < SIZE - 128;  // one update is under 100 bytes
  }
  void send(const uint8_t* data, size_t len) override {
    for (size_t i = 0; i < len; i++) {
#if HOST_IS_USB_MIDI
      if (packetizer.feed(data[i])) {
        push(packetizer.packet);
      }
#else
      push(&data[i]);
#endif
    }
  }
  void drain() {
#if HOST_IS_USB_MIDI
    while (count && usbWrite(queue[tail])) {
      pop();
    }
#else
    for (int room = Serial.availableForWrite(); count && room > 0; room--) {
      Serial.write(queue[tail][0]);
      pop();
    }
#endif
  }
  void clear() {
    count = 0;
    tail = head;
  }

 private:
#if HOST_IS_USB_MIDI
  static const size_t WIDTH = 4, SIZE = 256;
  UsbPacketizer packetizer;
#else
  static const size_t WIDTH = 1, SIZE = 1024;
#endif
  uint8_t queue[SIZE][WIDTH];
  size_t head = 0, tail = 0, count = 0;

  void push(const uint8_t* item) {
    if (count < SIZE) {
      memcpy(queue[head], item, WIDTH);
      head = (head + 1) % SIZE;
      count++;
    }
  }
  void pop() {
    tail = (tail + 1) % SIZE;
    count--;
  }
};

// Works out from the baud rate when the last byte will have left, and asks
// for new values only then. A full buffer would be 80 ms of lag.
class TrsPort : public MidiSink {
 public:
  bool active = false;
  bool ready() override {
    return active && backlog() < 500;
  }
  void send(const uint8_t* data, size_t len) override {
    if (!active) {
      return;
    }
    busyUntil = micros() + backlog() + len * 320;
    trsWrite(data, len);
  }

 private:
  uint32_t busyUntil = 0;
  // Microseconds until the line is idle. After a long silence the difference
  // wraps around, so anything over a second also means idle.
  uint32_t backlog() const {
    uint32_t left = busyUntil - micros();
    return left > 1000000 ? 0 : left;
  }
};

// Never connected on boards without Bluetooth.
class BlePort : public MidiSink {
 public:
  bool active = false, connected = false;
  bool ready() override {
    return connected && packer.size() < 100;  // more would be lag
  }
  void send(const uint8_t* data, size_t len) override {
    if (connected) {
      packer.push(data, len);
    }
  }
  void clear() {
    packer.clear();
    len = 0;
  }
#if HAS_BLE
  void drain() {
    while (connected) {
      if (!len) {
        size_t max = bleMax();
        len = packer.pack(packet, max < sizeof(packet) ? max : sizeof(packet), millis());
      }
      if (!len || !bleWrite(packet, len)) {
        return;  // a packet that did not go out is tried again next time
      }
      len = 0;
    }
  }
#endif

 private:
  BlePacker packer;
  uint8_t packet[128];
  size_t len = 0;
};

class Board : public Platform {
 public:
  const char* name() override {
    return boardName();
  }
  bool pinOk(int pin) override {
    return boardPinOk(pin);
  }
  bool save(const Params& p) override {
    p.serialize(blob);
    return boardStore(blob, sizeof(blob));
  }
  bool load(Params& p) override {
    return p.deserialize(blob, boardLoad(blob, sizeof(blob)));
  }
  void restart() override {
    host.drain();
#if HAS_BLE
    ble.drain();
#endif
    boardRestart();
  }
  HostPort host;
  BlePort ble;

 private:
  uint8_t blob[Params::BLOB_SIZE + 256];  // room for keys of other versions
};

static Board board;
static TrsPort trs;
static Device device(board, board.host, trs, board.ble);

static void hostBegin() {
#if HOST_IS_USB_MIDI
  usbBegin();
#else
  Serial.setTxBufferSize(1024);
  Serial.begin(460800);
#endif
}

static void hostPoll() {
#if HOST_IS_USB_MIDI
  static bool was = false;
  bool now = usbReady();
  if (now != was) {
    was = now;
    board.host.clear();
    device.hostConnected();
  }
  if (!now) {
    board.host.clear();
    return;
  }
  uint8_t packet[4];
  while (usbRead(packet)) {
    for (int i = 0; i < usbPacketLength(packet[0]); i++) {
      device.receive(packet[i + 1]);
    }
  }
#else
  while (Serial.available() > 0) {
    device.receive(Serial.read());
  }
#endif
  board.host.drain();
}

static void blePoll() {
#if HAS_BLE
  BlePort& ble = board.ble;
  if (!ble.active) {
    return;
  }
  bool now = bleReady();
  if (now != ble.connected) {
    ble.connected = now;
    ble.clear();
    device.bleConnected();
  }
  uint8_t in[64];
  while (size_t n = bleRead(in, sizeof(in))) {
    for (size_t i = 0; i < n; i++) {
      device.receiveBle(in[i]);
    }
  }
  ble.drain();
#endif
}

// Holding BOOT for five seconds restores the defaults, in case bad settings
// ever make the editor unreachable.
static void buttonPoll() {
  static uint32_t checked = 0, since = 0;
  uint32_t now = millis();
  if (now - checked < 100) {
    return;
  }
  checked = now;
  if (!boardButton()) {
    since = 0;
  } else if (!since) {
    since = now | 1;
  } else if (now - since > 5000) {
    device.factoryReset();
    board.save(device.params);
    boardRestart();
  }
}

static int ledPin = -1;

static void ledPoll() {
  static uint32_t last = 0;
  static uint8_t shown[3] = {1, 1, 1};
  if (ledPin < 0 || millis() - last < 30) {
    return;
  }
  last = millis();
  uint8_t c[3];
  device.light(micros(), c);
  if (!device.params[P_LED_ORDER]) {
    uint8_t red = c[0];
    c[0] = c[1];
    c[1] = red;
  }
  if (memcmp(c, shown, 3)) {
    memcpy(shown, c, 3);
    boardLed(ledPin, c[0], c[1], c[2]);
  }
}

void setup() {
  hostBegin();
  board.load(device.params);
  const Params& p = device.params;
  if (p[P_TRS_PIN] >= 0 && boardPinOk(p[P_TRS_PIN])) {
    trsBegin(p[P_TRS_PIN], p[P_TRS_INVERT]);
    trs.active = true;
  }
  if (boardPinOk(p[P_LED_PIN])) {
    ledPin = p[P_LED_PIN];
  }
#if HAS_BLE
  if (p[P_BLE_ON]) {
    bleBegin();
    board.ble.active = true;
  }
#endif
  bool pitchOk = false, volOk = false;
  sensorsBegin(p, pitchOk, volOk);
  device.begin(pitchOk, volOk);
}

void loop() {
  sensorsPoll(device.engine);
  device.update(micros());
  hostPoll();
  blePoll();
  buttonPoll();
  ledPoll();
  delay(1);
}

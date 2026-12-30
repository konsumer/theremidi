#pragma once
#include "encoder.h"
#include "sysex.h"

// What the device needs from the hardware.
class Platform {
 public:
  virtual ~Platform() {}
  virtual const char* name() = 0;
  virtual bool pinOk(int pin) = 0;
  virtual bool save(const Params& p) = 0;
  virtual bool load(Params& p) = 0;
  virtual void restart() = 0;
};

class Device {
 public:
  Device(Platform& platform, MidiSink& host, MidiSink& trs, MidiSink& ble) : engine(params), platform(platform), host(host), ble(ble), hostMidi(params, host), trsMidi(params, trs), bleMidi(params, ble) {}
  void begin(bool pitchOk, bool volOk);
  void update(uint32_t us);
  void receive(uint8_t b);     // from the host
  void receiveBle(uint8_t b);  // from Bluetooth
  void hostConnected();        // the host is new
  void bleConnected();
  void factoryReset();
  void light(uint32_t us, uint8_t rgb[3]) const;  // colour for the status LED

  Params params;
  Engine engine;

 private:
  Platform& platform;
  MidiSink &host, &ble;
  MidiSink* editor = &host;  // where the last command came from, and replies go
  MidiEncoder hostMidi, trsMidi, bleMidi;
  SysexParser hostParser, bleParser;
  bool pitchOk = false, volOk = false;
  bool started = false, zeroing = false, monitor = false;
  uint32_t startUs = 0, monitorUs = 0;
  int dumpNext = -1;

  void handle(const uint8_t* d, size_t len);
  void reply(SysexWriter& w) {
    editor->send(w.buf, w.finish());
  }
  void connected(MidiSink& port, MidiEncoder& midi);
  void sendValue(int id);
  void sendStatus();
  void setParam(int id, int32_t value);
  void silence();
  bool zero(Axis& axis, int farId, int nearId);
};

#pragma once
#include "engine.h"

class MidiSink {
 public:
  virtual ~MidiSink() {}
  // False while the port is still busy with earlier bytes. The encoder then
  // waits and sends newer values later, so a slow port never builds up lag.
  virtual bool ready() = 0;
  virtual void send(const uint8_t* data, size_t len) = 0;
};

// Turns the play state into MIDI for one port. Each port has its own, because
// each runs at its own rate.
class MidiEncoder {
 public:
  MidiEncoder(const Params& p, MidiSink& out) : p(p), out(out) {
    forget();
  }
  void tick(const PlayState& s, uint32_t us, int rateHz);
  void silence();  // end the sounding note, resend everything after that
  void panic();
  void forget();  // the receiver is new: assume it knows nothing

 private:
  const Params& p;
  MidiSink& out;
  bool on, greeted;
  uint8_t note, channel;
  int bend, lsb[128], msb[128], touch;
  uint32_t last = 0;

  uint8_t playChannel() const {
    return p[P_MPE] ? 1 : p[P_CHANNEL] - 1;
  }
  void msg(uint8_t status, uint8_t a, uint8_t b);
  void rpn(uint8_t ch, uint8_t number, uint8_t value);
  void greet();
  int bendFor(float pitch) const;
  uint8_t baseFor(float pitch) const;
  void startNote(uint8_t n, const PlayState& s, bool first);
  void endNote(uint8_t n);
  void sendBend(float pitch);
  void sendCC(int cc, float value, int lo, int hi, bool hires);
  void controllers(const PlayState& s);
  static float source(const PlayState& s, int src);
};

#pragma once
#include "dsp.h"
#include "params.h"

// What the player is doing right now.
struct PlayState {
  bool gate = false;
  float pitch = 60;    // MIDI note number with fraction
  float volume = 0;    // 0..1
  float position = 0;  // pitch hand, 0 far .. 1 near
  float speed = 0;     // pitch movement, 0..1
  float rise = 0;      // how fast volume is rising, full scales per second
};

// One hand: raw sensor readings in, smooth 0..1 position out.
class Axis {
 public:
  void sample(float raw, bool valid, uint32_t us, float farRaw, float nearRaw, int smooth, int respond);
  void update(uint32_t us, uint32_t holdUs);

  bool present = false;
  float x = 0;
  float raw = 0;       // latest reading
  float average = 0;   // slow average, used to calibrate
  bool fresh = false;  // readings are arriving

 private:
  // where the glide from the previous reading to the latest one has got to
  float at(uint32_t us) const {
    return from + (to - from) * clampf((float)(us - t0) / span, 0, 1);
  }
  OneEuro filter;
  float from = 0, to = 0;
  uint32_t t0 = 0, span = 1, lastField = 0, lastRaw = 0;
  bool started = false;
};

class Engine {
 public:
  explicit Engine(const Params& p) : p(p) {}
  void samplePitch(float raw, bool valid, uint32_t us);
  void sampleVolume(float raw, bool valid, uint32_t us);
  const PlayState& update(uint32_t us);

  Axis pitch, vol;
  bool hasVolume = true;  // false: play at full volume
  bool mute = false;
  PlayState state;

 private:
  const Params& p;
  uint32_t last = 0;
  bool started = false, known = false;
  float vibPhase = 0, lastPos = 0;
};

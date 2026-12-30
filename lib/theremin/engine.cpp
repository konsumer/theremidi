#include "engine.h"

void Axis::sample(float r, bool valid, uint32_t us, float farRaw, float nearRaw, int smooth, int respond) {
  if (!valid || farRaw == nearRaw) {
    if (valid) {
      raw = average = r;
      lastRaw = us;
      fresh = started = true;
    }
    return;
  }
  average = fresh ? average + 0.1f * (r - average) : r;
  raw = r;
  lastRaw = us;
  fresh = true;
  float pos = (r - farRaw) / (nearRaw - farRaw);
  // a little hysteresis, so a hand resting on the edge does not chatter
  if (pos < (present ? -0.02f : 0.005f)) {
    return;
  }
  float c = clampf(pos, 0, 1);
  if (!present || !started) {
    filter.reset(c);
    from = to = x = c;
    present = started = true;
  } else {
    uint32_t dt = us - t0;
    dt = dt < 500 ? 500 : dt > 100000 ? 100000
                                      : dt;
    float cutoff = 30 * powf(0.5f / 30, smooth / 100.0f);
    from = at(us);
    to = filter(c, dt * 1e-6f, cutoff, respond * 0.5f);
    span = dt;
  }
  t0 = us;
  lastField = us;
}

void Axis::update(uint32_t us, uint32_t holdUs) {
  if (fresh && us - lastRaw > 500000) {
    fresh = false;
  }
  if (present && us - lastField > holdUs + span) {
    present = false;
  }
  // Slow sensors give 50 readings a second. Gliding from one to the next
  // turns the staircase into a line, for one reading's worth of lag.
  x = at(us);
}

void Engine::samplePitch(float raw, bool valid, uint32_t us) {
  pitch.sample(raw, valid, us, p[P_PITCH_FAR], p[P_PITCH_NEAR], p[P_PITCH_SMOOTH], p[P_PITCH_RESPOND]);
}

void Engine::sampleVolume(float raw, bool valid, uint32_t us) {
  vol.sample(raw, valid, us, p[P_VOL_FAR], p[P_VOL_NEAR], p[P_VOL_SMOOTH], p[P_VOL_RESPOND]);
}

const PlayState& Engine::update(uint32_t us) {
  float dt = started ? (us - last) * 1e-6f : 0.001f;
  if (started && dt <= 0) {
    return state;
  }
  last = us;
  uint32_t hold = p[P_DROPOUT] * 1000;
  pitch.update(us, hold);
  vol.update(us, hold);

  if (pitch.present) {
    float x = pitch.x;
    known = true;
    state.position = x;
    x = curve(p[P_PITCH_INVERT] ? 1 - x : x, p[P_PITCH_CURVE]);
    float lo = p[P_NOTE_LOW], hi = p[P_NOTE_HIGH], note;
    if (p[P_FIELD]) {
      // the audible pitch is the difference between two oscillators, so it
      // is frequency, not note number, that follows the sensor
      float ratio = exp2f((hi - lo) / 12);
      note = lo + 12 * log2f(1 + x * (ratio - 1));
    } else {
      note = lo + x * (hi - lo);
    }
    state.pitch = scaleSnap(note + p[P_TRANSPOSE], p[P_SCALE], p[P_ROOT], p[P_SNAP]) + p[P_TUNE] / 100.0f;
  }
  float moved = started ? fabsf(state.position - lastPos) / dt * abs(p[P_NOTE_HIGH] - p[P_NOTE_LOW]) : 0;
  lastPos = state.position;
  state.speed += lowpassAlpha(8, dt) * (clampf(moved / 48, 0, 1) - state.speed);

  // The vibrato is added at the end and not fed back into state.pitch.
  vibPhase = fmodf(vibPhase + dt * p[P_VIB_RATE] / 10.0f, 1);

  float v = 1;
  if (hasVolume) {
    // vol.x stays where the hand was last seen
    float x = vol.present || p[P_VOL_LOST] == 1 ? vol.x : 0;
    v = curve(p[P_VOL_DIR] ? x : 1 - x, p[P_VOL_CURVE]);
    if (!vol.present && p[P_VOL_LOST] == 2) {
      v = 0;
    }
  }
  float before = state.volume;
  state.volume += started ? lowpassAlpha(20, dt) * (v - state.volume) : v - state.volume;
  state.rise += lowpassAlpha(20, dt) * ((state.volume - before) / dt - state.rise);

  bool audible = pitch.present || (p[P_PITCH_LOST] && known);
  if (p[P_GATE_MODE] == 0) {
    float level = p[P_GATE_LEVEL] / 100.0f;
    audible = audible && state.volume > (state.gate ? level / 2 : level);
  }
  state.gate = audible && !mute;
  started = true;

  if (p[P_VIB_DEPTH] && pitch.present) {
    state.pitch += p[P_VIB_DEPTH] / 100.0f * sinf(vibPhase * 6.2831853f);
  }
  return state;
}

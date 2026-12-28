#include "encoder.h"

void MidiEncoder::forget() {
  on = greeted = false;
  bend = touch = -1;
  for (int i = 0; i < 128; i++) {
    msb[i] = lsb[i] = -1;
  }
}

void MidiEncoder::msg(uint8_t status, uint8_t a, uint8_t b) {
  uint8_t m[3] = {(uint8_t)(status | channel), a, b};
  uint8_t kind = status & 0xF0;
  out.send(m, kind == 0xC0 || kind == 0xD0 ? 2 : 3);
}

void MidiEncoder::rpn(uint8_t ch, uint8_t number, uint8_t value) {
  uint8_t saved = channel;
  channel = ch;
  msg(0xB0, 101, 0);
  msg(0xB0, 100, number);
  msg(0xB0, 6, value);
  msg(0xB0, 38, 0);
  // deselect, so a stray data entry cannot change it
  msg(0xB0, 101, 127);
  msg(0xB0, 100, 127);
  channel = saved;
}

void MidiEncoder::greet() {
  greeted = true;
  channel = playChannel();
  if (p[P_MPE]) {
    rpn(0, 6, 1);  // MPE configuration: lower zone with one member channel
  }
  if (p[P_PROGRAM] >= 0) {
    msg(0xC0, p[P_PROGRAM], 0);
  }
  if (p[P_BEND_RPN] == 1) {
    rpn(channel, 0, p[P_BEND_RANGE]);
  }
}

int MidiEncoder::bendFor(float pitch) const {
  return (int)clampf(roundf(8192 + (pitch - note) / p[P_BEND_RANGE] * 8192), 0, 16383);
}

// Start on the nearest semitone, but if some other note can reach the whole
// playing range by bending alone, move toward it. Then no glide ever has to
// restart the note.
uint8_t MidiEncoder::baseFor(float pitch) const {
  int n = (int)lroundf(pitch);
  if (p[P_NOTE_MODE] == 0) {
    int lo = (p[P_NOTE_LOW] < p[P_NOTE_HIGH] ? p[P_NOTE_LOW] : p[P_NOTE_HIGH]) + p[P_TRANSPOSE];
    int hi = (p[P_NOTE_LOW] < p[P_NOTE_HIGH] ? p[P_NOTE_HIGH] : p[P_NOTE_LOW]) + p[P_TRANSPOSE];
    int a = hi - p[P_BEND_RANGE], b = lo + p[P_BEND_RANGE];
    if (a <= b) {
      n = n < a ? a : n > b ? b
                            : n;
    }
  }
  return n < 0 ? 0 : n > 127 ? 127
                             : n;
}

void MidiEncoder::sendBend(float pitch) {
  int b = bendFor(pitch);
  if (b != bend) {
    bend = b;
    msg(0xE0, b & 0x7F, b >> 7);
  }
}

void MidiEncoder::endNote(uint8_t n) {
  msg(0x80, n, 0);
}

void MidiEncoder::startNote(uint8_t n, const PlayState& s, bool first) {
  note = n;
  if (p[P_NOTE_MODE] == 0) {
    if (first && p[P_BEND_RPN] == 2) {
      rpn(channel, 0, p[P_BEND_RANGE]);
    }
    // pitch goes first, so the note does not start with a chirp
    sendBend(s.pitch);
  } else {
    sendBend(n);
  }
  int velocity = p[P_VELOCITY];
  if (p[P_VEL_MODE]) {
    velocity = 1 + (int)(126 * (first ? clampf(s.rise / 5, 0, 1) : s.volume));
  }
  msg(0x90, n, velocity);
}

void MidiEncoder::sendCC(int cc, float value, int lo, int hi, bool hires) {
  if (cc < 0) {
    return;
  }
  float scaled = lo + clampf(value, 0, 1) * (hi - lo);
  if (hires && cc < 32) {
    int v = (int)clampf(scaled * 128 + (scaled >= 127 ? 127 : 0), 0, 16383);
    // receivers clear the fine value when a coarse one arrives
    if (msb[cc] != v >> 7) {
      msb[cc] = v >> 7;
      lsb[cc] = -1;
      msg(0xB0, cc, v >> 7);
    }
    if (lsb[cc] != (v & 127)) {
      lsb[cc] = v & 127;
      msg(0xB0, cc + 32, v & 127);
    }
    return;
  }
  int v = (int)lroundf(scaled);
  if (msb[cc] != v) {
    msb[cc] = v;
    msg(0xB0, cc, v);
  }
}

float MidiEncoder::source(const PlayState& s, int src) {
  switch (src) {
    case SRC_VOLUME:
      return s.volume;
    case SRC_PITCH:
      return s.position;
    case SRC_SPEED:
      return s.speed;
  }
  return 0;
}

void MidiEncoder::controllers(const PlayState& s) {
  sendCC(p[P_VOL_CC], s.volume, p[P_VOL_MIN], p[P_VOL_MAX], p[P_VOL_HIRES]);
  static const int SLOTS[] = {P_M1_SRC, P_M2_SRC, P_M3_SRC};
  for (int i : SLOTS) {  // source, cc, min, max, hires
    if (p[i] != SRC_OFF) {
      sendCC(p[i + 1], source(s, p[i]), p[i + 2], p[i + 3], p[i + 4]);
    }
  }
}

void MidiEncoder::tick(const PlayState& s, uint32_t us, int rateHz) {
  bool sounding = s.gate && p[P_NOTE_MODE] != 2;
  bool due = us - last >= 1000000u / rateHz;
  // starts and stops do not wait for the next update
  if ((!due && sounding == on) || !out.ready()) {
    return;
  }
  last = us;
  if (!greeted) {
    greet();
  }
  if (!sounding) {
    if (on) {
      endNote(note);
      on = false;
      touch = -1;
    }
    controllers(s);
    return;
  }
  // volume goes before the note, so it does not start too loud
  controllers(s);
  if (!on) {
    startNote(baseFor(s.pitch), s, true);
    on = true;
  } else {
    bool stepped = p[P_NOTE_MODE] == 1;
    float off = fabsf(s.pitch - note);
    bool leave = stepped ? off > 0.5f + p[P_STEP_HYST] / 100.0f : off > p[P_BEND_RANGE];
    uint8_t next = leave ? baseFor(s.pitch) : note;
    if (next != note) {
      uint8_t old = note;
      if (p[P_LEGATO] == 1) {
        endNote(old);
        startNote(next, s, false);
      } else {
        startNote(next, s, false);
        endNote(old);
      }
      touch = -1;
    } else if (!stepped) {
      sendBend(s.pitch);
    }
  }
  if (p[P_AT_MODE] && p[P_AT_SRC]) {
    int v = (int)lroundf(127 * clampf(source(s, p[P_AT_SRC]), 0, 1));
    if (v != touch) {
      touch = v;
      if (p[P_AT_MODE] == 1) {
        msg(0xD0, v, 0);
      } else {
        msg(0xA0, note, v);
      }
    }
  }
}

void MidiEncoder::silence() {
  if (on) {
    endNote(note);
  }
  forget();
}

void MidiEncoder::panic() {
  silence();
  channel = playChannel();
  msg(0xB0, 123, 0);
  msg(0xB0, 120, 0);
}

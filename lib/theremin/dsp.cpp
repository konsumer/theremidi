#include "dsp.h"

// bit n = semitone n above the root
static const uint16_t SCALES[] = {
    0xFFF,  // chromatic
    0xAB5,  // major
    0x5AD,  // natural minor
    0x9AD,  // harmonic minor
    0x295,  // major pentatonic
    0x4A9,  // minor pentatonic
    0x4E9,  // blues
    0x555,  // whole tone
    0x6AD,  // dorian
    0x6B5,  // mixolydian
};

static bool inScale(int note, uint16_t mask, int root) {
  return mask >> (((note - root) % 12 + 12) % 12) & 1;
}

// Bends the path between two scale notes into an S shape, so pitch lingers on
// the notes but never jumps, whatever the amount.
float scaleSnap(float note, int scale, int root, int amount) {
  if (amount <= 0) {
    return note;
  }
  uint16_t mask = SCALES[scale];
  int a = (int)floorf(note);
  while (!inScale(a, mask, root)) {
    a--;
  }
  int b = (int)floorf(note) + 1;
  while (!inScale(b, mask, root)) {
    b++;
  }
  float t = (note - a) / (b - a);
  float k = 1 / (1 - 0.95f * amount / 100);
  t = t < 0.5f ? 0.5f * powf(2 * t, k) : 1 - 0.5f * powf(2 * (1 - t), k);
  return a + t * (b - a);
}

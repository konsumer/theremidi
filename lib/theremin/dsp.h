#pragma once
#include <math.h>
#include <stdint.h>

inline float clampf(float x, float lo, float hi) {
  return x < lo ? lo : x > hi ? hi
                              : x;
}

inline float lowpassAlpha(float cutoffHz, float dt) {
  float r = 6.2831853f * cutoffHz * dt;
  return r / (r + 1);
}

// One Euro filter (Casiez et al. 2012): heavy smoothing while the hand is
// still, little lag while it moves. This is what keeps a held note steady
// without erasing vibrato.
class OneEuro {
 public:
  void reset(float x) {
    y = x;
    dy = 0;
  }
  float operator()(float x, float dt, float minCutoff, float beta) {
    float speed = (x - y) / dt;
    dy += lowpassAlpha(5, dt) * (speed - dy);
    y += lowpassAlpha(minCutoff + beta * fabsf(dy), dt) * (x - y);
    return y;
  }

 private:
  float y = 0, dy = 0;
};

// amount -100..100; above zero spreads out the low end.
inline float curve(float x, int amount) {
  return amount ? powf(x, exp2f(amount / 50.0f)) : x;
}

float scaleSnap(float note, int scale, int root, int amount);

#include "params.h"

#include <string.h>

static const uint32_t MAGIC = 0x3144494D;  // "MID1"

static uint32_t keyHash(const char* s) {
  uint32_t h = 0x811C9DC5;
  while (*s) {
    h = (h ^ (uint8_t)*s++) * 0x01000193;
  }
  return h;
}

void Params::reset() {
  for (int i = 0; i < P_COUNT; i++) {
    v[i] = PARAM_DEFS[i].def;
  }
}

void Params::set(int id, int32_t value) {
  if (id < 0 || id >= P_COUNT) {
    return;
  }
  const ParamDef& d = PARAM_DEFS[id];
  v[id] = value < d.min ? d.min : value > d.max ? d.max
                                                : value;
}

void Params::serialize(uint8_t* out) const {
  uint32_t head[2] = {MAGIC, P_COUNT};
  memcpy(out, head, 8);
  for (int i = 0; i < P_COUNT; i++) {
    uint32_t h = keyHash(PARAM_DEFS[i].key);
    memcpy(out + 8 + i * 8, &h, 4);
    memcpy(out + 12 + i * 8, &v[i], 4);
  }
}

bool Params::deserialize(const uint8_t* in, size_t len) {
  uint32_t head[2];
  if (len < 8) {
    return false;
  }
  memcpy(head, in, 8);
  if (head[0] != MAGIC || head[1] > (len - 8) / 8) {
    return false;
  }
  for (uint32_t n = 0; n < head[1]; n++) {
    uint32_t h;
    int32_t value;
    memcpy(&h, in + 8 + n * 8, 4);
    memcpy(&value, in + 12 + n * 8, 4);
    for (int i = 0; i < P_COUNT; i++) {
      if (keyHash(PARAM_DEFS[i].key) == h) {
        set(i, value);
        break;
      }
    }
  }
  return true;
}

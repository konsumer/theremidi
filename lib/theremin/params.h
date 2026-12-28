#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef ESP_PLATFORM
#include <sdkconfig.h>
#endif

enum ParamFlags {
  PF_PIN = 1,   // checked against the pins this board can use
  PF_NOTE = 2,  // changing it ends the sounding note
};

struct ParamDef {
  const char* key;
  int32_t min, max, def;
  uint8_t flags;
};

#include "params_gen.h"

enum SensorType {
  SENSOR_OFF,
  SENSOR_SIM,
  SENSOR_VL53L0X,
  SENSOR_VL53L1X,
  SENSOR_ANTENNA,
  SENSOR_ANALOG,
  SENSOR_TOUCH
};
enum Source {
  SRC_OFF,
  SRC_VOLUME,
  SRC_PITCH,
  SRC_SPEED
};

class Params {
 public:
  static const size_t BLOB_SIZE = 8 + P_COUNT * 8;

  Params() {
    reset();
  }
  void reset();
  int32_t operator[](int id) const {
    return v[id];
  }
  // Clamps to the allowed range.
  void set(int id, int32_t value);

  // Saved settings are matched by a hash of their key, so they survive
  // firmware updates that add, remove or reorder parameters.
  void serialize(uint8_t* out) const;
  bool deserialize(const uint8_t* in, size_t len);

 private:
  int32_t v[P_COUNT];
};

#include "sensors.h"

#include <VL53L0X.h>
#include <VL53L1X.h>
#include <Wire.h>

namespace {

struct Reading {
  float raw;
  bool valid;
};

class Sensor {
 public:
  virtual ~Sensor() {}
  virtual bool poll(Reading& r) = 0;  // true when there is a new reading
};

// Sweeps slowly up and down with a hand-like vibrato, and swells.
class Simulator : public Sensor {
 public:
  Simulator(const Params& p, bool vol) : p(p), vol(vol) {}
  bool poll(Reading& r) override {
    if (millis() - last < 10) {
      return false;
    }
    last = millis();
    float t = last / 1000.0f;
    float x = vol ? 0.5f - 0.5f * sinf(t * 1.1f) : 0.5f + 0.4f * sinf(t * 0.5f) + 0.006f * sinf(t * 36);
    float far = p[vol ? P_VOL_FAR : P_PITCH_FAR], near = p[vol ? P_VOL_NEAR : P_PITCH_NEAR];
    r = {far + x * (near - far), true};
    return true;
  }

 private:
  const Params& p;
  bool vol;
  uint32_t last = 0;
};

class TofL0X : public Sensor {
 public:
  bool begin(uint8_t address, int budgetMs) {
    dev.setTimeout(100);
    if (!dev.init()) {
      return false;
    }
    dev.setAddress(address);
    dev.setMeasurementTimingBudget(budgetMs * 1000);
    dev.startContinuous();
    return true;
  }
  bool poll(Reading& r) override {
    // the library's own read waits for the sensor; this only looks
    if (!(dev.readReg(VL53L0X::RESULT_INTERRUPT_STATUS) & 7)) {
      return false;
    }
    uint16_t mm = dev.readReg16Bit(VL53L0X::RESULT_RANGE_STATUS + 10);
    dev.writeReg(VL53L0X::SYSTEM_INTERRUPT_CLEAR, 1);
    r = {(float)mm, mm > 0 && mm < 8000};
    return dev.last_status == 0;
  }

 private:
  VL53L0X dev;
};

class TofL1X : public Sensor {
 public:
  bool begin(uint8_t address, int budgetMs) {
    dev.setTimeout(100);
    if (!dev.init()) {
      return false;
    }
    dev.setAddress(address);
    dev.setDistanceMode(VL53L1X::Short);
    dev.setMeasurementTimingBudget(budgetMs * 1000);
    dev.startContinuous(budgetMs);
    return true;
  }
  bool poll(Reading& r) override {
    if (!dev.dataReady() || dev.last_status) {
      return false;
    }
    dev.read(false);
    r = {(float)dev.ranging_data.range_mm, dev.ranging_data.range_status == VL53L1X::RangeValid};
    return true;
  }

 private:
  VL53L1X dev;
};

class AntennaSensor : public Sensor {
 public:
  explicit AntennaSensor(int windowMs) : seconds(windowMs / 1000.0f) {}
  bool begin(int pin) {
    return antenna.begin(pin);
  }
  bool poll(Reading& r) override {
    float hz;
    if (!antenna.read(seconds, hz)) {
      return false;
    }
    r = {hz * 10, true};
    return true;
  }

 private:
  Antenna antenna;
  float seconds;
};

class Analog : public Sensor {
 public:
  explicit Analog(int pin) : pin(pin) {
    analogReadResolution(12);
  }
  bool poll(Reading& r) override {
    sum += read();
    if (++count < 8) {
      return false;
    }
    r = {sum / count, true};
    sum = count = 0;
    return true;
  }

 private:
  int pin, count = 0;
  float sum = 0;
  float read() {
#ifdef ARDUINO_ARCH_ESP32
    return analogReadMilliVolts(pin);
#else
    return analogRead(pin) * 3300.0f / 4095;
#endif
  }
};

// A bare rod or loop on a touch pin. The chip's own touch sensor measures its
// capacitance, which changes as a hand gets near.
class Touch : public Sensor {
 public:
  explicit Touch(int pin) : pin(pin) {}
  bool poll(Reading& r) override {
    sum += boardTouch(pin);
    if (++count < 8) {
      return false;
    }
    r = {sum / count, sum > 0};
    sum = count = 0;
    return true;
  }

 private:
  int pin, count = 0;
  float sum = 0;
};

Sensor* sensors[2];

bool isTof(int type) {
  return type == SENSOR_VL53L0X || type == SENSOR_VL53L1X;
}

// Both kinds start at address 0x29. After a restart without a power cycle
// they may still have the address we gave them, so send it back.
void restoreAddress(uint8_t address) {
  for (int kind = 0; kind < 2; kind++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission()) {
      return;
    }
    Wire.beginTransmission(address);
    if (kind == 0) {
      Wire.write(0x8A);  // VL53L0X
    } else {
      Wire.write(0x00);  // VL53L1X
      Wire.write(0x01);
    }
    Wire.write(0x29);
    Wire.endTransmission();
  }
}

Sensor* startTof(int type, uint8_t address, int budgetMs) {
  if (type == SENSOR_VL53L0X) {
    TofL0X* s = new TofL0X;
    if (s->begin(address, budgetMs)) {
      return s;
    }
    delete s;
  } else {
    TofL1X* s = new TofL1X;
    if (s->begin(address, budgetMs)) {
      return s;
    }
    delete s;
  }
  return nullptr;
}

}  // namespace

void sensorsBegin(const Params& p, bool& pitchOk, bool& volOk) {
  const int type[2] = {(int)p[P_PITCH_SENSOR], (int)p[P_VOL_SENSOR]};
  const int pin[2] = {(int)p[P_PITCH_PIN], (int)p[P_VOL_PIN]};

  if ((isTof(type[0]) || isTof(type[1])) && boardI2C(p[P_I2C_SDA], p[P_I2C_SCL])) {
    // XSHUT low keeps a sensor off the bus while the other gets its address
    for (int i = 0; i < 2; i++) {
      if (isTof(type[i]) && boardPinOk(pin[i])) {
        pinMode(pin[i], OUTPUT);
        digitalWrite(pin[i], LOW);
      }
    }
    delay(10);
    restoreAddress(0x30);
    restoreAddress(0x31);
    // a sensor without XSHUT cannot be held back, so it has to go first
    int first = isTof(type[1]) && !boardPinOk(pin[1]) ? 1 : 0;
    for (int n = 0; n < 2; n++) {
      int i = n ? !first : first;
      if (isTof(type[i])) {
        if (boardPinOk(pin[i])) {
          pinMode(pin[i], INPUT);  // the module pulls it up to its own voltage
          delay(10);
        }
        sensors[i] = startTof(type[i], 0x30 + i, p[P_TOF_BUDGET]);
        if (!sensors[i] && boardPinOk(pin[i])) {
          // still at the shared address, where it would block the other sensor
          pinMode(pin[i], OUTPUT);
          digitalWrite(pin[i], LOW);
        }
      }
    }
  }

  for (int i = 0; i < 2; i++) {
    if (type[i] == SENSOR_SIM) {
      sensors[i] = new Simulator(p, i == 1);
    } else if (type[i] == SENSOR_ANALOG && boardAnalogOk(pin[i])) {
      sensors[i] = new Analog(pin[i]);
    } else if (type[i] == SENSOR_TOUCH && boardPinOk(pin[i]) && boardTouch(pin[i])) {
      sensors[i] = new Touch(pin[i]);
    } else if (type[i] == SENSOR_ANTENNA && boardPinOk(pin[i])) {
      AntennaSensor* s = new AntennaSensor(p[P_ANT_WINDOW]);
      if (s->begin(pin[i])) {
        sensors[i] = s;
      }
    }
  }
  pitchOk = sensors[0];
  volOk = sensors[1];
}

void sensorsPoll(Engine& engine) {
  Reading r;
  if (sensors[0] && sensors[0]->poll(r)) {
    engine.samplePitch(r.raw, r.valid, micros());
  }
  if (sensors[1] && sensors[1]->poll(r)) {
    engine.sampleVolume(r.raw, r.valid, micros());
  }
}

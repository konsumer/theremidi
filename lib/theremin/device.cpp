#include "device.h"

static const uint32_t ZERO_US = 2000000;
// Bluetooth sends about 70 to 90 times a second, whatever we give it
static const int BLE_RATE = 100;

static bool drifts(int sensor) {
  return sensor == SENSOR_ANTENNA || sensor == SENSOR_TOUCH;
}

void Device::begin(bool pitch, bool vol) {
  pitchOk = pitch;
  volOk = vol;
  engine.hasVolume = vol;
  zeroing = params[P_ANT_ZERO] && ((pitch && drifts(params[P_PITCH_SENSOR])) || (vol && drifts(params[P_VOL_SENSOR])));
  engine.mute = zeroing;
}

bool Device::zero(Axis& axis, int farId, int nearId) {
  if (!axis.fresh) {
    return false;
  }
  // an antenna drifts as a whole, so both ends move together
  int32_t shift = (int32_t)lroundf(axis.average) - params[farId];
  params.set(farId, params[farId] + shift);
  params.set(nearId, params[nearId] + shift);
  return true;
}

void Device::update(uint32_t us) {
  if (!started) {
    started = true;
    startUs = us;
  }
  const PlayState& s = engine.update(us);
  if (zeroing && us - startUs > ZERO_US) {
    if (drifts(params[P_PITCH_SENSOR])) {
      zero(engine.pitch, P_PITCH_FAR, P_PITCH_NEAR);
    }
    if (drifts(params[P_VOL_SENSOR])) {
      zero(engine.vol, P_VOL_FAR, P_VOL_NEAR);
    }
    zeroing = engine.mute = false;
  }
  if (params[P_USB_ON]) {
    hostMidi.tick(s, us, params[P_USB_RATE]);
  }
  if (params[P_TRS_ON]) {
    trsMidi.tick(s, us, params[P_TRS_RATE]);
  }
  bleMidi.tick(s, us, BLE_RATE);  // does nothing until something connects
  // a few at a time, so a dump does not hold up the music
  for (int i = 0; i < 4 && dumpNext >= 0 && editor->ready(); i++) {
    if (dumpNext < P_COUNT) {
      sendValue(dumpNext++);
    } else {
      SysexWriter w(SX_DUMP_END);
      reply(w);
      dumpNext = -1;
    }
  }
  if (monitor && us - monitorUs > 40000 && editor->ready()) {
    monitorUs = us;
    sendStatus();
  }
}

void Device::sendValue(int id) {
  SysexWriter w(SX_VALUE);
  w.u14(id);
  w.i32(params[id]);
  reply(w);
}

void Device::sendStatus() {
  const PlayState& s = engine.state;
  SysexWriter w(SX_STATUS);
  w.u7(engine.pitch.present | engine.vol.present << 1 | s.gate << 2 | (pitchOk && engine.pitch.fresh) << 3 | (volOk && engine.vol.fresh) << 4 | zeroing << 5);
  w.i32((int32_t)engine.pitch.raw);
  w.i32((int32_t)engine.vol.raw);
  w.u14((uint16_t)(s.position * 16383));
  w.u14((uint16_t)(clampf(s.volume, 0, 1) * 16383));
  w.u14((uint16_t)clampf(s.pitch * 100, 0, 16383));
  reply(w);
}

void Device::silence() {
  hostMidi.silence();
  trsMidi.silence();
  bleMidi.silence();
}

void Device::setParam(int id, int32_t value) {
  if (value == params[id]) {
    return;
  }
  uint8_t flags = PARAM_DEFS[id].flags;
  if ((flags & PF_PIN) && value >= 0 && !platform.pinOk(value)) {
    return;
  }
  if (flags & PF_NOTE) {
    silence();  // while the old channel and outputs still apply
  }
  params.set(id, value);
}

void Device::light(uint32_t us, uint8_t rgb[3]) const {
  const PlayState& s = engine.state;
  float c[3] = {0, 0, 0.15f};  // ready
  if (zeroing) {
    bool lit = us / 250000 % 2;
    c[0] = lit ? 0.6f : 0;
    c[1] = lit ? 0.25f : 0;
    c[2] = 0;
  } else if (s.gate) {
    // around the colour wheel from red (low) to violet (high)
    float hue = s.position * 4.8f, level = 0.05f + 0.95f * s.volume * s.volume;
    for (int i = 0; i < 3; i++) {
      float d = fabsf(hue - 2 * i);
      d = d > 3 ? 6 - d : d;
      c[i] = level * clampf(2 - d, 0, 1);
    }
  } else if ((params[P_PITCH_SENSOR] && !pitchOk) || (params[P_VOL_SENSOR] && !volOk)) {
    c[0] = 0.5f;
    c[2] = 0;
  }
  for (int i = 0; i < 3; i++) {
    rgb[i] = (uint8_t)(c[i] * 2.55f * params[P_LED_LEVEL] + 0.5f);
  }
}

void Device::connected(MidiSink& port, MidiEncoder& midi) {
  midi.forget();
  if (editor == &port) {
    monitor = false;
    dumpNext = -1;
  }
}

void Device::hostConnected() {
  connected(host, hostMidi);
}

void Device::bleConnected() {
  connected(ble, bleMidi);
}

void Device::factoryReset() {
  silence();
  params.reset();
}

void Device::receive(uint8_t b) {
  if (hostParser.feed(b)) {
    editor = &host;
    handle(hostParser.data, hostParser.len);
  }
}

void Device::receiveBle(uint8_t b) {
  if (bleParser.feed(b)) {
    editor = &ble;
    handle(bleParser.data, bleParser.len);
  }
}

void Device::handle(const uint8_t* d, size_t len) {
  uint8_t cmd = d[0];
  int id = len >= 3 ? d[1] | d[2] << 7 : -1;
  SysexWriter w(cmd | SX_REPLY);
  switch (cmd) {
    case SX_HELLO:
      w.u7(SX_VERSION);
      w.u14(P_COUNT);
      w.i32(SCHEMA_HASH);
      w.text(platform.name());
      reply(w);
      break;
    case SX_GET:
      if (id >= 0 && id < P_COUNT) {
        sendValue(id);
      }
      break;
    case SX_SET:
      if (id >= 0 && id < P_COUNT && len >= 8) {
        setParam(id, readI32(d + 3));
        sendValue(id);  // what was really stored
      }
      break;
    case SX_DUMP:
      dumpNext = 0;
      break;
    case SX_SAVE:
      w.u7(platform.save(params));
      reply(w);
      break;
    case SX_RESET:
      factoryReset();
      dumpNext = 0;
      break;
    case SX_REVERT:
      factoryReset();
      platform.load(params);
      dumpNext = 0;
      break;
    case SX_CALIBRATE: {
      // axis: 0 pitch, 1 volume. end: 0 far, 1 near
      if (len < 3) {
        break;
      }
      bool vol = d[1], near = d[2];
      Axis& axis = vol ? engine.vol : engine.pitch;
      int target = vol ? (near ? P_VOL_NEAR : P_VOL_FAR) : (near ? P_PITCH_NEAR : P_PITCH_FAR);
      if (axis.fresh) {
        params.set(target, (int32_t)lroundf(axis.average));
        sendValue(target);
      }
      w.u7(axis.fresh);
      reply(w);
      break;
    }
    case SX_MONITOR:
      monitor = len > 1 && d[1];
      break;
    case SX_PANIC:
      hostMidi.panic();
      trsMidi.panic();
      bleMidi.panic();
      break;
    case SX_RESTART:
      silence();
      platform.restart();
      break;
  }
}

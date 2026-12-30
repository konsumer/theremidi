#include <ble.h>
#include <device.h>
#include <string.h>
#include <unity.h>

#include <vector>

typedef std::vector<uint8_t> Bytes;

struct Log : MidiSink {
  bool open = true;
  std::vector<Bytes> msgs;
  bool ready() override {
    return open;
  }
  void send(const uint8_t* d, size_t n) override {
    msgs.push_back(Bytes(d, d + n));
  }
  int count(uint8_t kind) {
    int n = 0;
    for (auto& m : msgs) {
      n += (m[0] & 0xF0) == kind && m[0] != 0xF0;
    }
    return n;
  }
};

struct FakePlatform : Platform {
  uint8_t blob[Params::BLOB_SIZE];
  bool saved = false, restarted = false;
  const char* name() override {
    return "fake";
  }
  bool pinOk(int pin) override {
    return pin != 6;
  }
  bool save(const Params& p) override {
    p.serialize(blob);
    return saved = true;
  }
  bool load(Params& p) override {
    return saved && p.deserialize(blob, sizeof(blob));
  }
  void restart() override {
    restarted = true;
  }
};

struct Rig {
  FakePlatform platform;
  Log host, trs, ble;
  Device dev{platform, host, trs, ble};
  uint32_t us = 1000;
  Rig() {
    dev.begin(true, true);
  }
  // hands at 0 far .. 1 near; negative is absent
  void run(float seconds, float pitch, float vol, float vibrato = 0) {
    Params& p = dev.params;
    for (uint32_t end = us + seconds * 1e6f; us < end; us += 1000) {
      if (us % 20000 < 1000) {
        float x = pitch + vibrato * sinf(us * 1e-6f * 6.2831853f * 6);
        dev.engine.samplePitch(p[P_PITCH_FAR] + x * (p[P_PITCH_NEAR] - p[P_PITCH_FAR]), pitch >= 0, us);
        dev.engine.sampleVolume(p[P_VOL_FAR] + vol * (p[P_VOL_NEAR] - p[P_VOL_FAR]), vol >= 0, us);
      }
      dev.update(us);
    }
  }
  void sysex(Bytes body) {
    Bytes m = {0xF0, 0x7D, 0x54, 0x4D};
    m.insert(m.end(), body.begin(), body.end());
    m.push_back(0xF7);
    for (uint8_t b : m) {
      dev.receive(b);
    }
  }
};

// What a synth would play after these messages.
struct Synth {
  int note = -1, range = 2, bend = 8192, rpn = -1;
  float worstJump = 0, last = -1;
  void play(const std::vector<Bytes>& msgs) {
    for (auto& m : msgs) {
      uint8_t k = m[0] & 0xF0;
      if (k == 0x90) {
        note = m[1];
      } else if (k == 0x80 && m[1] == note) {
        note = -1;
        last = -1;
      } else if (k == 0xE0) {
        bend = m[1] | m[2] << 7;
      } else if (k == 0xB0 && m[1] == 100) {
        rpn = m[2];
      } else if (k == 0xB0 && m[1] == 6 && rpn == 0) {
        range = m[2];
      }
      if (note >= 0 && (k == 0x90 || k == 0xE0)) {
        float now = pitch();
        if (last >= 0) {
          worstJump = fmaxf(worstJump, fabsf(now - last));
        }
        last = now;
      }
    }
  }
  float pitch() const {
    return note + (bend - 8192) / 8192.0f * range;
  }
};

void setUp() {}
void tearDown() {}

void test_full_range_glide() {
  Rig r;
  r.run(0.3f, 0.01f, 0);
  for (float x = 0.01f; x <= 1; x += 0.01f) {
    r.run(0.02f, x, 0);
  }
  r.run(0.5f, 1, 0);
  Synth s;
  s.play(r.host.msgs);
  TEST_ASSERT_EQUAL(1, r.host.count(0x90));
  TEST_ASSERT_EQUAL(48, s.range);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 84, s.pitch());
  TEST_ASSERT_LESS_THAN_FLOAT(0.5f, s.worstJump);
}

void test_small_bend_range_picks_reachable_note() {
  Rig r;
  r.dev.params.set(P_BEND_RANGE, 24);
  r.run(0.3f, 0.01f, 0);
  r.run(1, 1, 0);
  Synth s;
  s.play(r.host.msgs);
  TEST_ASSERT_EQUAL(1, r.host.count(0x90));
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 84, s.pitch());
}

void test_tiny_bend_range_restarts_notes() {
  Rig r;
  r.dev.params.set(P_BEND_RANGE, 2);
  r.run(0.3f, 0.01f, 0);
  r.run(1, 1, 0);
  Synth s;
  s.play(r.host.msgs);
  TEST_ASSERT_GREATER_THAN(1, r.host.count(0x90));
  TEST_ASSERT_EQUAL(r.host.count(0x90) - 1, r.host.count(0x80));
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 84, s.pitch());
}

void test_vibrato_survives_smoothing() {
  Rig r;
  r.run(0.5f, 0.5f, 0);
  float lo = 200, hi = 0;
  for (int i = 0; i < 1000; i++) {
    r.run(0.001f, 0.5f, 0, 0.5f / 36);  // half a semitone each way
    if (i > 300) {
      lo = fminf(lo, r.dev.engine.state.pitch);
      hi = fmaxf(hi, r.dev.engine.state.pitch);
    }
  }
  TEST_ASSERT_GREATER_THAN_FLOAT(0.6f, hi - lo);
  TEST_ASSERT_LESS_THAN_FLOAT(1.05f, hi - lo);
}

void test_volume_hand_silences() {
  Rig r;
  r.run(0.5f, 0.5f, 0);
  TEST_ASSERT_EQUAL(1, r.host.count(0x90));
  r.run(0.5f, 0.5f, 1);
  TEST_ASSERT_EQUAL(1, r.host.count(0x80));
  r.run(0.5f, 0.5f, -1);  // hand gone: loudest
  TEST_ASSERT_EQUAL(2, r.host.count(0x90));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1, r.dev.engine.state.volume);
}

void test_volume_hand_leaving() {
  for (int dir = 0; dir < 2; dir++) {
    Rig hold;
    hold.dev.params.set(P_VOL_DIR, dir);
    hold.dev.params.set(P_VOL_LOST, 1);
    hold.run(0.5f, 0.5f, 0.4f);
    float before = hold.dev.engine.state.volume;
    hold.run(1, 0.5f, -1);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, dir ? 0.4f : 0.6f, before);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, before, hold.dev.engine.state.volume);
    TEST_ASSERT_EQUAL(0, hold.host.count(0x80));

    // the volume hand starts and stops notes while the pitch hand stays
    Rig silent;
    silent.dev.params.set(P_VOL_DIR, dir);
    silent.dev.params.set(P_VOL_LOST, 2);
    silent.run(0.5f, 0.5f, -1);
    TEST_ASSERT_EQUAL(0, silent.host.count(0x90));
    silent.run(0.5f, 0.5f, 0.4f);
    TEST_ASSERT_EQUAL(1, silent.host.count(0x90));
    silent.run(0.5f, 0.5f, -1);
    TEST_ASSERT_EQUAL(1, silent.host.count(0x80));
  }
}

void test_pitch_hand_leaving() {
  Rig r;
  r.run(0.5f, 0.5f, 0);
  r.run(0.05f, -1, 0);  // a dropout shorter than the hold time
  TEST_ASSERT_EQUAL(0, r.host.count(0x80));
  r.run(0.5f, -1, 0);
  TEST_ASSERT_EQUAL(1, r.host.count(0x80));
}

void test_stepped_notes() {
  Rig r;
  r.dev.params.set(P_NOTE_MODE, 1);
  r.run(0.3f, 0.01f, 0);
  for (float x = 0.01f; x <= 1; x += 0.002f) {
    r.run(0.02f, x, 0);
  }
  TEST_ASSERT_EQUAL(1, r.host.count(0xE0));  // centred once
  TEST_ASSERT_INT_WITHIN(2, 36, r.host.count(0x90));
}

void test_controllers() {
  Rig r;
  Params& p = r.dev.params;
  p.set(P_AT_MODE, 1);
  p.set(P_VOL_HIRES, 1);
  p.set(P_M1_SRC, SRC_PITCH);
  p.set(P_M1_MIN, 127);
  p.set(P_M1_MAX, 0);
  r.run(0.5f, 1, 0);
  bool coarse = false, fine = false, mod = false, touch = false;
  for (auto& m : r.host.msgs) {
    coarse |= m == Bytes{0xB0, 11, 127};
    fine |= m == Bytes{0xB0, 43, 127};
    mod |= m == Bytes{0xB0, 74, 0};
    touch |= m == Bytes{0xD0, 127};
  }
  TEST_ASSERT_TRUE(coarse);
  TEST_ASSERT_TRUE(fine);
  TEST_ASSERT_TRUE(mod);
  TEST_ASSERT_TRUE(touch);
}

void test_rates() {
  Rig r;
  r.dev.params.set(P_USB_RATE, 250);
  r.dev.params.set(P_TRS_RATE, 50);
  r.run(0.5f, 0.5f, 0);
  r.host.msgs.clear();
  r.trs.msgs.clear();
  r.run(1, 0.5f, 0, 0.02f);
  TEST_ASSERT_INT_WITHIN(30, 250, r.host.count(0xE0));
  TEST_ASSERT_INT_WITHIN(5, 50, r.trs.count(0xE0));
}

void test_busy_port_keeps_note_off() {
  Rig r;
  r.run(0.5f, 0.5f, 0);
  r.host.open = false;
  r.run(0.5f, 0.5f, 1);
  TEST_ASSERT_EQUAL(0, r.host.count(0x80));
  r.host.open = true;
  r.run(0.01f, 0.5f, 1);
  TEST_ASSERT_EQUAL(1, r.host.count(0x80));
}

void test_snap() {
  TEST_ASSERT_EQUAL_FLOAT(61.3f, scaleSnap(61.3f, 1, 0, 0));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 60, scaleSnap(60.6f, 1, 0, 100));
  float before = scaleSnap(48, 1, 0, 100);
  for (float n = 48; n < 72; n += 0.001f) {
    float now = scaleSnap(n, 1, 0, 100);
    TEST_ASSERT_TRUE(now >= before - 1e-3f && now - before < 0.05f);
    before = now;
  }
}

void test_heterodyne() {
  Rig r;
  r.dev.params.set(P_FIELD, 1);
  r.run(0.5f, 0.5f, 0);
  // halfway in Hz between note 48 and 84
  float hz = (exp2f(48 / 12.0f) + exp2f(84 / 12.0f)) / 2;
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 12 * log2f(hz), r.dev.engine.state.pitch);
}

void test_mpe() {
  Rig r;
  r.dev.params.set(P_MPE, 1);
  r.run(0.5f, 0.5f, 0);
  TEST_ASSERT_TRUE((r.host.msgs[1] == Bytes{0xB0, 100, 6}));
  int notes = 0;
  for (auto& m : r.host.msgs) {
    if ((m[0] & 0xF0) == 0x90) {
      TEST_ASSERT_EQUAL_HEX8(0x91, m[0]);  // channel 2
      notes++;
    }
  }
  TEST_ASSERT_EQUAL(1, notes);
}

void test_antenna_zero() {
  Rig r;
  Params& p = r.dev.params;
  p.set(P_PITCH_SENSOR, SENSOR_ANTENNA);
  p.set(P_PITCH_FAR, 5000000);
  p.set(P_PITCH_NEAR, 4950000);
  r.dev.begin(true, true);
  for (int i = 0; i < 2100; i++, r.us += 1000) {  // drifted by 300 Hz
    r.dev.engine.samplePitch(5003000, true, r.us);
    r.dev.engine.sampleVolume(p[P_VOL_FAR], true, r.us);
    r.dev.update(r.us);
  }
  TEST_ASSERT_INT_WITHIN(5, 5003000, p[P_PITCH_FAR]);
  TEST_ASSERT_INT_WITHIN(5, 4953000, p[P_PITCH_NEAR]);
  TEST_ASSERT_EQUAL(0, r.host.count(0x90));
}

void test_bare_antenna_zero() {
  Rig r;
  Params& p = r.dev.params;
  p.set(P_PITCH_SENSOR, SENSOR_TOUCH);
  p.set(P_PITCH_FAR, 30000);
  p.set(P_PITCH_NEAR, 33000);
  r.dev.begin(true, true);
  for (int i = 0; i < 2500; i++, r.us += 1000) {  // hand arrives after zeroing
    r.dev.engine.samplePitch(i < 2100 ? 41000 : 42500, true, r.us);
    r.dev.engine.sampleVolume(p[P_VOL_FAR], true, r.us);
    r.dev.update(r.us);
  }
  TEST_ASSERT_INT_WITHIN(5, 41000, p[P_PITCH_FAR]);
  TEST_ASSERT_EQUAL(1, r.host.count(0x90));
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 66, r.dev.engine.state.pitch);
}

void test_sysex_set_and_save() {
  Rig r;
  r.sysex({SX_SET, P_CHANNEL, 0, 5, 0, 0, 0, 0});
  TEST_ASSERT_EQUAL(5, r.dev.params[P_CHANNEL]);
  // the same bytes are checked in test/web/protocol.test.js
  r.sysex({SX_SET, P_TUNE, 0, 0x4E, 0x7F, 0x7F, 0x7F, 0x0F});
  TEST_ASSERT_EQUAL(-50, r.dev.params[P_TUNE]);
  r.sysex({SX_SET, P_CHANNEL, 0, 99, 0, 0, 0, 0});
  TEST_ASSERT_EQUAL(16, r.dev.params[P_CHANNEL]);
  r.sysex({SX_SET, P_TRS_PIN, 0, 6, 0, 0, 0, 0});  // a pin the board refuses
  TEST_ASSERT_EQUAL(DEF_TRS_PIN, r.dev.params[P_TRS_PIN]);
  r.sysex({SX_SAVE});
  r.sysex({SX_RESET});
  TEST_ASSERT_EQUAL(1, r.dev.params[P_CHANNEL]);
  r.sysex({SX_REVERT});
  TEST_ASSERT_EQUAL(16, r.dev.params[P_CHANNEL]);
}

void test_sysex_dump() {
  Rig r;
  r.dev.params.set(P_USB_ON, 0);
  r.sysex({SX_DUMP});
  r.run(0.1f, -1, 0);
  TEST_ASSERT_EQUAL(P_COUNT + 1, r.host.msgs.size());
  TEST_ASSERT_EQUAL_HEX8(SX_DUMP_END, r.host.msgs.back()[4]);
}

void test_sysex_rejects_junk() {
  Rig r;
  for (int i = 0; i < 100000; i++) {
    r.dev.receive((uint8_t)(i * 7919 >> 3));
  }
  r.sysex({SX_SET, 0x7F, 0x7F, 1, 0, 0, 0, 0});
  r.sysex({SX_SET, 1});
  r.sysex(Bytes(200, 1));
  Bytes other = {0xF0, 0x41, 0x54, 0x4D, SX_RESTART, 0xF7};
  for (uint8_t b : other) {
    r.dev.receive(b);
  }
  TEST_ASSERT_FALSE(r.platform.restarted);
}

void test_changing_channel_ends_note() {
  Rig r;
  r.run(0.5f, 0.5f, 0);
  r.sysex({SX_SET, P_CHANNEL, 0, 2, 0, 0, 0, 0});
  TEST_ASSERT_EQUAL(1, r.trs.count(0x80));
  TEST_ASSERT_EQUAL_HEX8(0x80, r.trs.msgs.back()[0]);
  r.run(0.1f, 0.5f, 0);
  TEST_ASSERT_EQUAL(2, r.trs.count(0x90));
}

void test_light() {
  Rig r;
  r.dev.params.set(P_LED_LEVEL, 100);
  uint8_t c[3];
  r.run(0.5f, 0.02f, 0);
  r.dev.light(r.us, c);
  TEST_ASSERT_TRUE(c[0] > 200 && c[2] == 0);  // low and loud: bright red
  r.run(0.5f, 0.02f, 0.8f);
  r.dev.light(r.us, c);
  TEST_ASSERT_TRUE(c[0] > 0 && c[0] < 40);  // quiet: dim
  r.run(0.5f, -1, 1);
  r.dev.light(r.us, c);
  TEST_ASSERT_TRUE(c[0] == 0 && c[2] > 0);  // ready: blue
  r.dev.begin(false, true);
  r.dev.light(r.us, c);
  TEST_ASSERT_TRUE(c[0] > 100 && c[2] == 0);  // broken sensor: red
}

void test_usb_packets() {
  UsbPacketizer u;
  Bytes in = {0xE3, 1, 2, 0xD0, 9, 0xF0, 1, 2, 3, 4, 0xF7}, out;
  for (uint8_t b : in) {
    if (u.feed(b)) {
      out.insert(out.end(), u.packet, u.packet + 4);
    }
  }
  Bytes want = {0x0E, 0xE3, 1, 2, 0x0D, 0xD0, 9, 0, 4, 0xF0, 1, 2, 7, 3, 4, 0xF7};
  TEST_ASSERT_TRUE(out == want);
}

void test_ble_replies_go_where_asked() {
  Rig r;
  r.run(0.5f, 0.5f, 0);
  TEST_ASSERT_EQUAL(1, r.ble.count(0x90));
  r.host.msgs.clear();
  r.ble.msgs.clear();
  Bytes hello = {0xF0, 0x7D, 0x54, 0x4D, SX_HELLO, 0xF7};
  for (uint8_t b : hello) {
    r.dev.receiveBle(b);
    r.dev.receive(0x01);  // the other port must not get mixed in
  }
  TEST_ASSERT_EQUAL(1, r.ble.msgs.size());
  TEST_ASSERT_EQUAL(0, r.host.msgs.size());
  r.sysex({SX_HELLO});
  TEST_ASSERT_EQUAL(1, r.ble.msgs.size());
  TEST_ASSERT_EQUAL(1, r.host.msgs.size());
  // a new listener is told about the sounding note
  r.ble.msgs.clear();
  r.dev.bleConnected();
  r.run(0.1f, 0.5f, 0);
  TEST_ASSERT_EQUAL(1, r.ble.count(0x90));
  TEST_ASSERT_EQUAL(0, r.host.count(0x90));
}

void test_ble_packets() {
  BlePacker p;
  uint8_t out[20];
  uint8_t bend[] = {0xE0, 1, 2}, touch[] = {0xD0, 9};
  TEST_ASSERT_EQUAL(0, p.pack(out, 20, 0));
  p.push(bend, 3);
  p.push(touch, 2);
  size_t n = p.pack(out, 20, 0x3FFF);  // the clock is 13 bits and wraps
  Bytes want = {0xBF, 0xFF, 0xE0, 1, 2, 0xFF, 0xD0, 9};
  TEST_ASSERT_TRUE(Bytes(out, out + n) == want);
  TEST_ASSERT_EQUAL(5, bleUnpack(out, n));

  // every length of sysex, so that each possible split is met
  for (int len = 0; len < 80; len++) {
    Bytes in = {0xE0, 1, 2, 0xF0};
    in.insert(in.end(), len, 0x55);
    in.push_back(0xF7);
    in.insert(in.end(), {0x90, 60, 100});
    p.push(in.data(), 3);
    p.push(in.data() + 3, len + 2);
    p.push(in.data() + len + 5, 3);
    Bytes back;
    while ((n = p.pack(out, 20, 1234))) {
      TEST_ASSERT_LESS_OR_EQUAL(20, n);
      n = bleUnpack(out, n);
      back.insert(back.end(), out, out + n);
    }
    TEST_ASSERT_TRUE(back == in);
  }

  // a full queue refuses whole messages
  while (p.push(bend, 3)) {
  }
  TEST_ASSERT_EQUAL(255, p.size());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_full_range_glide);
  RUN_TEST(test_small_bend_range_picks_reachable_note);
  RUN_TEST(test_tiny_bend_range_restarts_notes);
  RUN_TEST(test_vibrato_survives_smoothing);
  RUN_TEST(test_volume_hand_silences);
  RUN_TEST(test_volume_hand_leaving);
  RUN_TEST(test_pitch_hand_leaving);
  RUN_TEST(test_stepped_notes);
  RUN_TEST(test_controllers);
  RUN_TEST(test_rates);
  RUN_TEST(test_busy_port_keeps_note_off);
  RUN_TEST(test_snap);
  RUN_TEST(test_heterodyne);
  RUN_TEST(test_mpe);
  RUN_TEST(test_antenna_zero);
  RUN_TEST(test_bare_antenna_zero);
  RUN_TEST(test_sysex_set_and_save);
  RUN_TEST(test_sysex_dump);
  RUN_TEST(test_sysex_rejects_junk);
  RUN_TEST(test_changing_channel_ends_note);
  RUN_TEST(test_light);
  RUN_TEST(test_usb_packets);
  RUN_TEST(test_ble_replies_go_where_asked);
  RUN_TEST(test_ble_packets);
  return UNITY_END();
}

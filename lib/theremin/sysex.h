#pragma once
#include <stddef.h>
#include <stdint.h>

// F0 7D 54 4D <command> <data...> F7
// 7D is the manufacturer id for non-commercial use, then "TM". Details are in
// the README, and web/protocol.js is the other end.
enum SysexCommand {
  SX_HELLO = 0x01,
  SX_GET = 0x02,
  SX_SET = 0x03,
  SX_DUMP = 0x04,
  SX_SAVE = 0x05,
  SX_RESET = 0x06,
  SX_CALIBRATE = 0x07,
  SX_MONITOR = 0x08,
  SX_PANIC = 0x09,
  SX_RESTART = 0x0A,
  SX_REVERT = 0x0B,
  SX_REPLY = 0x40,  // added to the command in replies
  SX_VALUE = 0x42,
  SX_DUMP_END = 0x44,
  SX_STATUS = 0x48,
};
#define SX_VERSION 1

// Collects sysex from a MIDI byte stream.
class SysexParser {
 public:
  // Returns true when a message for us is complete; see data and len.
  bool feed(uint8_t b);
  uint8_t data[32];  // command and its data
  size_t len = 0;

 private:
  uint8_t buf[40];
  size_t n = 0;
  bool active = false, overflow = false;
};

class SysexWriter {
 public:
  explicit SysexWriter(uint8_t command);
  void u7(uint8_t v);
  void u14(uint16_t v);
  void i32(int32_t v);  // five 7-bit groups, lowest first
  void text(const char* s);
  size_t finish();
  uint8_t buf[80];

 private:
  size_t n = 0;
};

int32_t readI32(const uint8_t* d);

// Splits a MIDI byte stream into 4-byte USB-MIDI packets.
class UsbPacketizer {
 public:
  bool feed(uint8_t b);  // true when packet is ready
  uint8_t packet[4];

 private:
  uint8_t buf[3], n = 0, status = 0;
  bool sysex = false;
  bool emit(uint8_t cin);
};
// Number of MIDI bytes in a received packet, 0 if it holds none.
int usbPacketLength(uint8_t header);

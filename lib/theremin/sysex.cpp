#include "sysex.h"

#include <string.h>

static const uint8_t ID[] = {0x7D, 0x54, 0x4D};

bool SysexParser::feed(uint8_t b) {
  if (b >= 0xF8) {  // real-time bytes may appear anywhere
    return false;
  }
  if (b == 0xF0) {
    active = true;
    overflow = false;
    n = 0;
    return false;
  }
  if (b == 0xF7) {
    bool ok = active && !overflow && n > sizeof(ID) && !memcmp(buf, ID, sizeof(ID));
    active = false;
    if (ok) {
      len = n - sizeof(ID);
      memcpy(data, buf + sizeof(ID), len);
    }
    return ok;
  }
  if (b & 0x80) {
    active = false;
  } else if (active) {
    if (n < sizeof(ID) + sizeof(data)) {
      buf[n++] = b;
    } else {
      overflow = true;
    }
  }
  return false;
}

SysexWriter::SysexWriter(uint8_t command) {
  buf[n++] = 0xF0;
  memcpy(buf + n, ID, sizeof(ID));
  n += sizeof(ID);
  u7(command);
}

void SysexWriter::u7(uint8_t v) {
  if (n < sizeof(buf) - 1) {
    buf[n++] = v & 0x7F;
  }
}

void SysexWriter::u14(uint16_t v) {
  u7(v);
  u7(v >> 7);
}

void SysexWriter::i32(int32_t v) {
  uint32_t u = (uint32_t)v;
  for (int i = 0; i < 5; i++) {
    u7(u >> (7 * i));
  }
}

void SysexWriter::text(const char* s) {
  while (*s) {
    u7(*s++);
  }
}

size_t SysexWriter::finish() {
  buf[n++] = 0xF7;
  return n;
}

int32_t readI32(const uint8_t* d) {
  uint32_t u = 0;
  for (int i = 0; i < 5; i++) {
    u |= (uint32_t)(d[i] & 0x7F) << (7 * i);
  }
  return (int32_t)u;
}

bool UsbPacketizer::emit(uint8_t cin) {
  packet[0] = cin;
  for (int i = 0; i < 3; i++) {
    packet[i + 1] = i < n ? buf[i] : 0;
  }
  n = 0;
  return true;
}

bool UsbPacketizer::feed(uint8_t b) {
  if (b == 0xF0) {
    sysex = true;
    buf[0] = b;
    n = 1;
    return false;
  }
  if (sysex) {
    buf[n++] = b;
    if (b == 0xF7) {
      sysex = false;
      return emit(4 + n);  // 5, 6 or 7: ends with 1, 2 or 3 bytes
    }
    return n == 3 && emit(4);
  }
  if (b & 0x80) {
    status = b;
    n = 0;
  }
  buf[n++] = b;
  uint8_t kind = status >> 4;
  return n == (kind == 0xC || kind == 0xD ? 2 : 3) && emit(kind);
}

int usbPacketLength(uint8_t header) {
  static const uint8_t LEN[] = {0, 0, 2, 3, 3, 1, 2, 3, 3, 3, 3, 3, 2, 2, 3, 1};
  return LEN[header & 15];
}

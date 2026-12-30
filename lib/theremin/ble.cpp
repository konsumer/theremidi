#include "ble.h"

bool BlePacker::push(const uint8_t* msg, size_t len) {
  if (count + len > SIZE) {
    return false;  // never half a message
  }
  for (size_t i = 0; i < len; i++) {
    queue[(tail + count++) % SIZE] = msg[i];
  }
  return true;
}

uint8_t BlePacker::pop() {
  uint8_t b = queue[tail];
  tail = (tail + 1) % SIZE;
  count--;
  return b;
}

void BlePacker::clear() {
  count = 0;
  sysex = false;
}

size_t BlePacker::pack(uint8_t* out, size_t max, uint32_t ms) {
  const uint8_t stamp = 0x80 | (ms & 0x7F);
  size_t n = 0;
  out[n++] = 0x80 | (ms >> 7 & 0x3F);
  while (count) {
    uint8_t b = queue[tail];
    if (sysex) {  // the only kind of message that may continue in the next packet
      bool end = b == 0xF7;
      if (n + (end ? 2 : 1) > max) {
        break;
      }
      if (end) {
        out[n++] = stamp;
        sysex = false;
      }
      out[n++] = pop();
      continue;
    }
    uint8_t kind = b >> 4;
    size_t len = kind == 0xF ? 1 : kind == 0xC || kind == 0xD ? 2
                                                              : 3;
    if (n + 1 + len > max) {
      break;
    }
    sysex = b == 0xF0;
    out[n++] = stamp;
    while (len--) {
      out[n++] = pop();
    }
  }
  return n > 1 ? n : 0;
}

size_t bleUnpack(uint8_t* packet, size_t len) {
  size_t n = 0;
  bool stamped = false;
  for (size_t i = 1; i < len; i++) {
    uint8_t b = packet[i];
    if (b & 0x80 && !stamped) {
      stamped = true;  // a timestamp; a status byte may follow it
      continue;
    }
    stamped = false;
    packet[n++] = b;
  }
  return n;
}

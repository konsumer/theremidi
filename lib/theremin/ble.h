#pragma once
#include <stddef.h>
#include <stdint.h>

// Bluetooth MIDI packets: a header byte, then each message with a timestamp in
// front of it. Both hold parts of a 13-bit millisecond clock.

// Queues whole MIDI messages and packs as many as fit into each packet.
class BlePacker {
 public:
  bool push(const uint8_t* msg, size_t len);  // false when full
  // Moves queued bytes into a packet of at most max bytes (20 or more).
  // Returns its length, 0 if there is nothing to send.
  size_t pack(uint8_t* out, size_t max, uint32_t ms);
  size_t size() const {
    return count;
  }
  void clear();

 private:
  static const size_t SIZE = 256;
  uint8_t queue[SIZE];
  size_t tail = 0, count = 0;
  bool sysex = false;  // the last packet ended inside one
  uint8_t pop();
};

// Strips the header and timestamps from a received packet, in place. Returns
// the number of MIDI bytes left.
size_t bleUnpack(uint8_t* packet, size_t len);

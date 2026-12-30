#pragma once
#include <Arduino.h>
#include <device.h>

// Everything that differs between chips. Implemented once per chip family in
// board_esp32.cpp and board_rp2040.cpp.

#if defined(ARDUINO_ARCH_RP2040)
#define HOST_IS_USB_MIDI 1
#else
#include <soc/soc_caps.h>
#if SOC_USB_OTG_SUPPORTED && !ARDUINO_USB_MODE
#define HOST_IS_USB_MIDI 1
#else
#define HOST_IS_USB_MIDI 0
#endif
#endif

// ESP32 uses NimBLE-Arduino, Pico W uses BTstack; see platformio.ini
#if (defined(ARDUINO_ARCH_ESP32) && SOC_BLE_SUPPORTED) || (defined(ARDUINO_ARCH_RP2040) && CYW43_ENABLE_BLUETOOTH)
#define HAS_BLE 1
#else
#define HAS_BLE 0
#endif

const char* boardName();
bool boardPinOk(int pin);
bool boardAnalogOk(int pin);
bool boardStore(const uint8_t* data, size_t len);
size_t boardLoad(uint8_t* data, size_t max);
void boardRestart();
bool boardButton();  // the BOOT / BOOTSEL button is down
bool boardI2C(int sda, int scl);

#if HOST_IS_USB_MIDI
void usbBegin();
bool usbReady();
bool usbWrite(uint8_t* packet);  // false when full
bool usbRead(uint8_t* packet);
#endif

#if HAS_BLE
void bleBegin();
bool bleReady();                                 // something is connected and listening
size_t bleMax();                                 // longest packet it takes
bool bleWrite(const uint8_t* data, size_t len);  // false when busy
size_t bleRead(uint8_t* data, size_t max);       // MIDI bytes, already unpacked
#endif

// Capacitance of whatever is wired to the pin, 0 if this pin cannot tell.
uint32_t boardTouch(int pin);

// Sets a WS2812 LED. The bytes go out in the order given.
void boardLed(int pin, uint8_t a, uint8_t b, uint8_t c);

void trsBegin(int pin, bool invert);
void trsWrite(const uint8_t* data, size_t len);

// Measures the frequency of an antenna oscillator by timing many whole cycles
// with a hardware clock. Counting cycles for 10 ms would only resolve 100 Hz;
// this resolves about 1 Hz at 500 kHz.
class Antenna {
 public:
  bool begin(int pin);
  // Cycles and seconds since the last call that returned true.
  bool read(float minSeconds, float& hz);

 private:
  void* impl = nullptr;
};

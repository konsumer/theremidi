# theremidi

A theremin that speaks MIDI. It runs on ESP32 and RP2040 boards, sends USB MIDI, Bluetooth MIDI and TRS (type A) MIDI, and is set up from a web page over the same cable.

| Board                        | PlatformIO env                  | MIDI to the computer | Bluetooth MIDI | Antenna: oscillator / bare |
| ---------------------------- | ------------------------------- | -------------------- | -------------- | -------------------------- |
| ESP32-S3                     | `esp32s3`                       | USB MIDI             | yes            | yes / yes                  |
| ESP32-S2                     | `esp32s2`                       | USB MIDI             | no             | no / yes                   |
| Raspberry Pi Pico (RP2040)   | `pico`                          | USB MIDI             | no             | yes / no                   |
| Raspberry Pi Pico W          | `picow`                         | USB MIDI             | yes            | yes / no                   |
| Raspberry Pi Pico 2 (RP2350) | `pico2`                         | USB MIDI             | no             | yes / no                   |
| Raspberry Pi Pico 2 W        | `pico2w`                        | USB MIDI             | yes            | yes / no                   |
| ESP32 (original)             | `esp32`                         | USB serial           | yes            | yes / yes                  |
| ESP32-C6                     | `esp32c6`                       | USB serial           | yes            | yes / no                   |
| ESP32-C3                     | `esp32c3`, `esp32c3-native-usb` | USB serial           | yes            | no / no                    |

The last three have no USB hardware that can be a MIDI device. They send the same bytes over USB serial, which the web editor understands. To play a DAW from one, use Bluetooth, the TRS output, or a serial-to-MIDI bridge set to 460800 baud.

## Quick start

Open **https://konsumer.js.org/theremidi** in Chrome or Edge on a computer. It has three pages:

- **Install firmware** finds out which board you have and installs the right version. It keeps your saved settings. ESP32 boards are recognised by themselves. A Pico is only recognised if it already runs Theremidi: otherwise choose it from the list, and copy the downloaded file onto it.
- **Play and settings** is the editor.
- **3D-printed case** makes a [case](case/README.md) for your board and sensors, and gives you the STL files.

If you would rather build it yourself:

```sh
pio run -e pico -t upload     # or esp32s3, esp32, ...
```

The first time, macOS may ask whether to allow the accessory.

Plug an ESP32-S3 or ESP32-S2 in through its **native USB** port, not the one marked UART.

Nothing wired yet? Connect in the editor, set both sensors to **Simulator**, then press **Save and restart**. The board then plays by itself. **Turn sound on** in the editor plays what the board sends.

## Bluetooth

On an ESP32, ESP32-S3, ESP32-C3, ESP32-C6, Pico W or Pico 2 W, Bluetooth MIDI is already on. Power the board from anything, such as a USB battery, and connect to **Theremidi**. There is no code to enter.

- **iPhone, iPad:** connect inside your music app, not in the Settings app. In GarageBand it is under Settings > Advanced > Bluetooth MIDI Devices.
- **Mac:** open Audio MIDI Setup, choose Window > Show MIDI Studio, click the Bluetooth button, then **Connect**.
- **Android:** connect inside your music app if it supports Bluetooth MIDI. If not, connect with a helper app such as MIDI BLE Connect first.
- **Windows:** pair it in Settings > Bluetooth & devices. Not every music app can use Bluetooth MIDI, so check yours.

Good to know:

- It talks to one device at a time. If it is missing from the list, disconnect it from the last one you used.
- If you paired it and it stops connecting after a firmware update, remove Theremidi from that device's Bluetooth list and pair again.
- On a Pico W or Pico 2 W, use the `picow` or `pico2w` firmware. The plain `pico` and `pico2` ones run there too, but without Bluetooth.
- With USB and Bluetooth both connected to one computer, pick only one of them in your DAW, or every note plays twice.
- Once a Mac is connected, **Connect MIDI** in the editor works over Bluetooth too.
- Bluetooth adds a little delay. For the tightest feel, use USB or TRS.
- Anyone in range can connect and change settings. To prevent that, turn off **Bluetooth MIDI** under Outputs in the editor, then press **Save and restart**.

## Making it sound like a theremin

MIDI carries no sound, only instructions. How real it sounds depends on two things.

**The gestures, which this firmware handles.** A theremin has no notes, just one tone that never stops moving. So by default:

- One note is held, and all pitch movement is pitch bend. With a range of ±48 semitones, each bend step is 0.6 cents, too small to hear as a step.
- The bend range is sent to the synth (RPN 0) before each note.
- If your synth has a smaller bend range, the starting note is chosen so that bending can still cover your whole playing range when possible. ±24 covers the default three octaves with no restarts.
- Pitch and volume are sent before the note starts, so it does not chirp.
- Volume is expression (CC 11), and gets quiet as your hand approaches, like the real loop.
- Smoothing adapts: strong when your hand is still, light when it moves. Your own vibrato gets through.

**The sound, which your synth handles.** Set it up like this:

- **Pitch bend range ±48.** If the synth ignores RPN 0, set it by hand. If the two do not match, everything plays out of tune.
- **Mono, legato, no glide.** The glide is already in the bend.
- **Oscillator:** one triangle, or a sine with soft saturation. For an RCA-like tone, add a gentle boost near 500 Hz and 1.5 kHz.
- **Envelope:** attack 10–30 ms, full sustain, release 50–100 ms.
- **CC 11 controls volume**, with no velocity sensitivity.
- **No LFO vibrato.** Use your hand.
- A little room reverb.

The voice in the web editor is built this way, so use it as a reference.

## Hardware

[HARDWARE.md](HARDWARE.md) has wiring and setup for every option: bare antennas, antennas with oscillators, distance sensors, analog sensors, TRS MIDI out, and the status LED. Each hand has its own sensor setting, and you can switch at any time in the editor.

There is a sturdy [3D-printable case](case/README.md) that adapts to your board and sensors.

## If you get locked out

Hold BOOT (BOOTSEL on a Pico) for five seconds **while it is running** to restore the defaults.

## SysEx

All messages are `F0 7D 54 4D <command> <data> F7`. A setting's number is its position in `web/params.json`, as two 7-bit bytes, low first. Values are 32-bit signed, as five 7-bit bytes, low first.

| Command                    | Data                               | Reply                                                       |
| -------------------------- | ---------------------------------- | ----------------------------------------------------------- |
| `01` hello                 |                                    | `41` version, setting count (2), schema hash (5), chip name |
| `02` get                   | setting (2)                        | `42` setting (2), value (5)                                 |
| `03` set                   | setting (2), value (5)             | `42` with the value now in use                              |
| `04` dump                  |                                    | `42` for every setting, then `44`                           |
| `05` save                  |                                    | `45` 1 if it worked                                         |
| `06` load defaults         |                                    | as dump                                                     |
| `07` calibrate             | 0 pitch / 1 volume, 0 far / 1 near | `42`, then `47` 1 if it worked                              |
| `08` monitor               | 1 on / 0 off                       | `48` status, 25 times a second                              |
| `09` stop all notes        |                                    |                                                             |
| `0A` restart               |                                    |                                                             |
| `0B` reload saved settings |                                    | as dump                                                     |

Settings take effect at once but are lost at power off unless saved. Pins, sensor types and bus timing change after a restart.

## Development

- `web/params.json` defines every setting. The firmware header is generated from it on each build, and the editor builds its form from it.
- `lib/theremin` is the instrument itself, with no hardware code. `src` is the hardware: one `board_*.cpp` per chip family.
- `npm start` serves your own copy of the page at http://localhost:8080. To install firmware from it, run `npm run firmware` first, which builds every board, or `npm run firmware -- pico esp32s3` for just some.
- The page at konsumer.js.org is built from `main`, with its firmware, so the two always match.
- The Case page reads its options from the Customizer comments in `case/theremidi.scad`.
- `npm test` runs the editor and firmware tests on your computer. `npm run fmt` formats everything.

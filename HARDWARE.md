# Hardware guide

Each hand has its own sensor, chosen in the web editor. You can mix them, for example a rod for pitch and a distance sensor for volume.

| Option                                              | Extra parts                   | Works on                                           | Feel                         |
| --------------------------------------------------- | ----------------------------- | -------------------------------------------------- | ---------------------------- |
| [Simulator](#simulator)                             | none                          | every board                                        | plays by itself, for testing |
| [Bare antenna](#bare-antenna)                       | metal rod and loop            | original ESP32, ESP32-S2, ESP32-S3                 | simple, short reach          |
| [Antenna with oscillator](#antenna-with-oscillator) | rod, loop, small circuit      | original ESP32, ESP32-S3, ESP32-C6, RP2040, RP2350 | closest to a real theremin   |
| [Distance sensor](#distance-sensors)                | VL53L0X or VL53L1X modules    | every board                                        | easy, a little loose         |
| [Analog voltage](#analog-voltage)                   | anything that outputs 0–3.3 V | every board                                        | depends on the sensor        |

**Every pin on these boards is 3.3 V only.** Unplug USB while you wire.

## Default pins

All of these can be changed in the editor. Numbers are GPIO numbers.

|               | ESP32-S3, ESP32-S2 | ESP32 (original) | ESP32-C3 | ESP32-C6 | Pico, Pico 2 (and W) |
| ------------- | ------------------ | ---------------- | -------- | -------- | -------------------- |
| Pitch sensor  | 4                  | 32               | 3        | 2        | 26                   |
| Volume sensor | 5                  | 33               | 4        | 3        | 27                   |
| I2C SDA       | 8                  | 21               | 5        | 6        | 4                    |
| I2C SCL       | 9                  | 22               | 6        | 7        | 5                    |
| TRS MIDI out  | 17                 | 17               | 7        | 18       | 0                    |
| Status LED    | none               | none             | none     | none     | none                 |

**Waveshare ESP32-S3-Zero:** go by the labels printed on the board. Some GPIOs, including 14 to 16, are only solder pads on the back. If 17 is awkward to reach, set **TRS pin** to one on the edge, such as 7. Set **LED pin** to 21.

## Changing sensor

1. Wire the new sensor with USB unplugged.
2. Open the editor, connect, and choose the sensor for that hand.
3. Press **Save and restart**. Pins and sensor types only change after a restart.
4. [Calibrate](#calibrating).

## Simulator

Nothing to wire. Set both sensors to **Simulator**. The board sweeps the pitch up and down with a little vibrato, and swells the volume. Use it to check MIDI and your synth first.

## Bare antenna

The chip's own touch sensor measures the capacitance of a piece of metal, which changes as your hand gets near. Works on the original ESP32, ESP32-S2 and ESP32-S3.

You need a rod or stiff wire 20–40 cm long for pitch, and a loop of thick wire about 15 cm across for volume. A coat hanger is fine if you scrape off the coating where you connect it.

```
rod  ───── pitch sensor pin    (ESP32-S3: GPIO 4)
loop ───── volume sensor pin   (ESP32-S3: GPIO 5)
```

- Cover the metal with tape or tubing. Touching bare metal can send static into the chip.
- Keep the connecting wires short, apart from each other, and away from the USB cable.
- Put the rod upright on one side and the loop flat on the other, at least 30 cm apart.
- Power from something grounded. A laptop on battery gives a weaker, less steady signal than one on its charger.

In the editor, set **Sensor** to **Bare antenna on a touch pin** and **Spacing** to **Heterodyne**, then calibrate. If pitch wobbles, raise **Smoothing**. For more reach, use more metal.

If you choose other pins, they must be touch pins: 1–14 on ESP32-S2 and ESP32-S3; 4, 12–15, 27, 32 or 33 on the original ESP32.

## Antenna with oscillator

How a real theremin works. Each antenna is part of an oscillator, and your hand lowers its frequency slightly. The board measures that frequency to about 1 Hz in 500,000, about 100 times a second. Works on the original ESP32, ESP32-S3, ESP32-C6, RP2040 and RP2350.

You need one oscillator per hand. Any circuit works if it gives a clean **3.3 V square wave** between 100 kHz and 1 MHz.

> This circuit is a calculated starting point. It has not been built and tested with this firmware yet.

Per hand, one 74HCU04 (the **U** matters: it is the unbuffered type) powered from 3.3 V:

```
                 L 1 mH
          ┌──────)))))))──────┬── R 1k ──┐
          │                   │          │
antenna ──┤    ┌─────────┐    │          │
          ├────┤ gate 1  ├────┼──────────┤
          │    └─────────┘    │          │
         C1                  C2       gate 2 ── 100 Ω ── sensor pin
          │                   │
         GND                 GND
```

Gate 1's output drives only R and gate 2's input. L runs from the antenna side to the point where R meets C2.

| Part             | Pitch   | Volume  |
| ---------------- | ------- | ------- |
| L                | 1 mH    | 1 mH    |
| C1 (C0G/NP0)     | 100 pF  | 150 pF  |
| C2 (C0G/NP0)     | 220 pF  | 220 pF  |
| Frequency, about | 580 kHz | 520 kHz |

- The two frequencies must differ, or the oscillators pull each other into step. Use a separate chip for each hand, and keep the coils well apart.
- Put 100 nF between 3.3 V and GND right at each chip, and tie the inputs of unused gates to GND.
- C0G/NP0 capacitors matter. Other types drift with temperature.
- Put a 1 nF capacitor between the circuit and the metal, and insulate the metal.
- Connect GND of the circuit to GND of the board.

In the editor, set **Sensor** to **Antenna with oscillator** and **Spacing** to **Heterodyne**. The Sensors panel should show a steady frequency that falls as your hand gets near. If it shows **No reading**, the oscillator is not running or its output does not swing to 3.3 V.

## Distance sensors

VL53L0X or VL53L1X laser modules, one per hand. Pick the matching type in the editor.

| Module | Pitch sensor goes to | Volume sensor goes to |
| ------ | -------------------- | --------------------- |
| VIN    | 3.3 V                | 3.3 V                 |
| GND    | GND                  | GND                   |
| SDA    | I2C SDA pin          | I2C SDA pin           |
| SCL    | I2C SCL pin          | I2C SCL pin           |
| XSHUT  | pitch sensor pin     | volume sensor pin     |

Both modules start with the same address, so XSHUT is how the board tells them apart. With only one module you can leave XSHUT unconnected and set its pin to -1.

Point them away from each other, and peel the film off the lens. They give about 50 readings a second and wander by a few millimetres. **Even** spacing suits them. On a Pico, SDA and SCL must be pins that support I2C0.

## Analog voltage

Anything that outputs 0–3.3 V: a potentiometer, a light sensor, or an infrared distance sensor. Check that its output **never goes over 3.3 V**.

```
sensor output ── sensor pin
sensor GND ───── GND
```

The pin must be an analog one: 1–10 on ESP32-S2 and ESP32-S3, 32–39 on the original ESP32, 0–4 on ESP32-C3, 0–6 on ESP32-C6, 26–28 on Pico. Readings are in mV.

## Calibrating

1. Hold your hand where the playing field should end, wait a second, and press **Set far**.
2. Hold it at the closest point you will play, wait a second, and press **Set near**.
3. Do the same for the other hand, then press **Save to device**.

Antennas drift with temperature and with whatever is around them, so the board zeroes them again at each start. Keep your hands away for the first two seconds, while the status LED blinks amber. The distance between far and near is kept.

## TRS MIDI out

A 3.5 mm stereo jack, wired as type A:

```
3.3 V on the board ─── 33 Ω ── ring
TRS pin (a GPIO) ───── 10 Ω ── tip
GND ────────────────────────── sleeve
```

The TRS pin is GPIO 17 on most boards; see [Default pins](#default-pins). It must not be a pin that a sensor uses.

If you are wiring a 5-pin DIN socket instead, or making an adapter, these are the matching contacts **on the DIN connector**. They are not GPIO numbers.

| Jack   | DIN connector contact |
| ------ | --------------------- |
| ring   | 4                     |
| tip    | 5                     |
| sleeve | 2                     |

For type B gear, swap tip and ring. If your output stage has an inverting transistor, turn on **Invert TRS signal**.

## Case

[case/](case/README.md) has a small 3D-printable case for an ESP32-S3-Zero, two distance sensors and a MIDI jack on a perfboard, and an older, larger one for other boards and antennas. Both suit particular parts, so expect to adjust them to yours.

## Status LED

One WS2812 (NeoPixel) LED. Many small boards have one built in: set **LED pin** to 21 on the Waveshare ESP32-S3-Zero, or 16 on the RP2040-Zero. If red and green are swapped, change **Colour order**. The plain green LED on a Pico is not this kind.

| Light                | Meaning                                                 |
| -------------------- | ------------------------------------------------------- |
| Colour that moves    | playing: red is low, violet is high, brighter is louder |
| Dim blue             | ready, no note sounding                                 |
| Blinking amber       | zeroing the antennas: keep your hands away              |
| Red, no note playing | a sensor did not start: check its type, pin and wiring  |

## Trouble

- **Mac does not see the board:** macOS may be waiting for you to allow the accessory. Look for the prompt, or unplug and plug in again.
- **Theremidi is not in the Bluetooth list:** see [Bluetooth](README.md#bluetooth). It is hidden while something else is connected to it.
- **A pin will not change on a Pico W or Pico 2 W:** GPIO 23, 24, 25 and 29 are wired to the radio, so the board refuses them.
- **Upload cannot find the board:** hold BOOT (BOOTSEL on a Pico) while plugging in, then upload.
- **Settings went wrong:** hold BOOT or BOOTSEL for five seconds while it is running to restore the defaults.

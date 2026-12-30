# Case

A thick-walled case in OpenSCAD that adapts to your board and sensors.

![Case with a rod and a loop](case.png)

- 4 mm walls, floor and lid. Eight lid screws go into pillars that are part of the walls.
- The rod is held by a solid block for nearly the full height of the case, and again by the lid, so knocks do not fall on a thin wall.
- The board is clamped against the back wall, so plugging in USB does not push on its solder joints.
- Nothing needs support material.

The default is 210 × 110 × 50 mm, so check that it fits your printer. The smallest is 170 × 90 mm, but more distance between the antennas works better.

> The design has been checked on the computer: every board and sensor option makes printable parts that do not collide. It has not been printed yet, so print the [test piece](#print-a-test-first) first.

## Make the files

The easiest way is the **3D-printed case** page at https://konsumer.js.org/theremidi/#case. Choose your options, look at the result, and download the STL files.

Or, with [OpenSCAD](https://openscad.org) 2025 or newer, either open `theremidi.scad` and pick options in the Customizer (**Window → Customizer**), or use a preset:

```sh
npm run case                        # list the presets
npm run case -- s3-zero-rod-loop    # files go in case/stl/s3-zero-rod-loop
```

All of them also list the screws you need. In the Customizer, set **part** to `body`, `lid`, then `clamps`, and export each one.

## Options

| Option                          | Choices                                                                                                                                                                                            |
| ------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `board`                         | ESP32-S3-Zero, RP2040-Zero, Pico / Pico 2, ESP32-S3-DevKitC-1, ESP32-C6-DevKitC-1, ESP32-C3-DevKitM-1, ESP32-DevKitC V4, Lolin S2 Mini, ESP32-C3 SuperMini, or `custom` with your own measurements |
| `pitch_sensor`, `volume_sensor` | rod, loop (volume only), telescopic, distance sensor, panel hole for an analog sensor, or none                                                                                                     |
| `rod_d`, `loop_wire_d`          | thickness of your metal, **measured with its insulation on**                                                                                                                                       |
| `oscillator_boards`             | adds two holders for oscillator circuits, 30 × 40 mm by default                                                                                                                                    |
| `module_type`                   | generic GY-VL53L0X (25 × 10.7 mm), `small` (VL53L0/1XV2 with a screw ear at each end, 24.8 × 10.2 mm, often sold as 0.79 × 0.39 in), Pololu, Adafruit, or `custom`                                 |
| `midi_jack`                     | 3.5 mm panel jack, 5-pin DIN socket, or none                                                                                                                                                       |
| `led_window`                    | `thin` lets the board's own LED shine through a thin spot in the lid (use a light-coloured plastic), `hole` fits a 5 mm LED                                                                        |
| `board_lift`                    | space under the board: 12 for header pins pointing down, 20 if jumper wires plug onto them                                                                                                         |
| `screw_holes`                   | `insert` for heat-set M3 inserts (strongest, 4.1 mm hole), `thread` to drive M3 screws straight into the plastic                                                                                   |
| `width`, `depth`, `height`      | outside size. OpenSCAD stops with a message if something no longer fits                                                                                                                            |
| `fit`                           | gap around parts, 0.3 mm. Raise it if your prints come out tight                                                                                                                                   |

Clone boards vary. Measure yours, and use `custom` if it differs from the original. Sizes come from the makers' drawings, except the SuperMini, the generic, `small` and Adafruit distance modules, and how far the S2 Mini's port sticks out.

## Print a test first

`test` is a small piece with just the board's holder, the USB opening and the clamp, plus one sensor holder if you use distance sensors. Check that everything fits and the plug goes all the way in before you print the body.

## Printing

- Print the parts as they come: body floor-down, lid outside-down, clamps flat. No supports.
- PETG or ASA is tougher than PLA, which can crack when hit.
- Use 5 walls, 5 top and bottom layers, and 30–40% infill.
- **Do not use carbon-fibre or metal-filled plastic with antennas.** It can conduct, and spoils the sensing.

## Assembly

1. Melt the inserts into the body, and into the lid if you use distance sensors.
2. Slide an M3 nut into each slot in the antenna blocks.
3. Lower the board in and slide its USB port into the back wall. Put 1–2 mm foam tape under the middle of the clamp, push the clamp up against the board, and tighten it.
4. Fit the MIDI jack and [wire everything](../HARDWARE.md).
5. Fit the antennas, or strap the distance sensors into the lid with the sensor facing the opening.
6. Close the lid. The rod passes through it, so put the rod in last.

**Rod and loop.** On one screw for each antenna, put a ring terminal with its wire, then an extra nut, and tighten that nut up against the screw head. Then screw it in until it presses on the metal. Scrape any coating off where the screw touches. The remaining screws only grip.

- Rod: 24–44 cm long, of which 4 cm is inside the case.
- Loop: about 60 cm of wire, bent into a 15 cm circle with two parallel legs 30 mm apart and 5–6 cm long. The legs go 3 cm into the case, and the rest keeps the loop away from it. This puts the middle of the loop about 29 cm from the rod in the default case.
- Bend a small curl or fit a cap on the tip of the rod, so it cannot poke anyone.

**Telescopic antennas** need a threaded hole in the base. Set `telescopic_d` and `telescopic_bolt` to match. For pitch, the bolt comes up from underneath: drop the ring terminal into the socket first and lead the wire out of the slot. For volume, the bolt goes in from inside the case, with the ring terminal under its head. Antennas with a flat, hinged base do not fit.

**Distance sensors** lean 8 degrees away from each other. Peel the film off the lens, and leave the opening uncovered. The header pins, if any, point into the case, away from the opening, and the strap runs between them. The `small` module only fits one way: its row of pins goes towards the back of the case (the USB side), so that the chip is over the opening. Its strap presses on the ears, and the wider side of the strap faces away from the pins. The holes in the ears are not used. On the Pololu board, trim the solder of the two end pins flat.

To hold BOOT for a settings reset, take the lid off.

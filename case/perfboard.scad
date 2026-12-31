// Small theremidi case: an ESP32-S3-Zero, two VL53L0X / VL53L1X modules,
// and a 3.5 mm MIDI jack, all soldered to one 3 x 7 cm perfboard.
//
// All sizes are mm. The USB port is at the back (+Y), the pitch hand is on the
// right (+X) and the volume hand is on the left (-X). See README.md.

/* [What to show] */
part = "assembly"; // [assembly, base, lid]

/* [Perfboard] */
board_size = [70, 30];
board_t = 1.6;
// Holes along and across the board
grid = [24, 10];
// Between the centres of the corner holes, and their size. Pins in the case go in them.
corner_holes = [66, 26];
corner_hole_d = 2;
// Space under it, for pins, solder and wires
under = 5; // [3:0.5:10]
// From the perfboard to the underside of the modules: the plastic of a pin header
header = 2.5; // [0:0.1:12]

/* [ESP32-S3-Zero] */
// Opening for the body of the USB plug
plug = [13, 8];

/* [Distance sensors] */
// Whole module, with its screw ears
module_size = [10.2, 24.8];
// From the pins to the edge of the module beside them
pin_edge = 1.3;
// From the middle of the module to the sensor chip, away from the pins
chip_offset = 2.1;

/* [MIDI jack] */
midi_jack = true;
// Width, depth and height of the body of a 3.5 mm jack that is soldered to the
// board, without its round nose
jack_body = [12, 11.5, 8];
// Diameter and length of the nose, which goes through the wall
jack_nose = [6, 2.5];
// From the perfboard to the middle of the nose
jack_nose_z = 4;
// How far to either side the jack may have to sit, to suit its pins
jack_play = 0.5;

/* [Case] */
wall = 3; // [2:0.2:5]
// Gap around the perfboard
fit = 0.4; // [0.1:0.05:1]
// Holes that M3 screws cut their own thread in
screw_d = 2.7; // [2.4:0.05:3]

/* [Hidden] */
$fn = 48;
e = 0.01;
pitch = 2.54;
bx = board_size[0] / 2 + fit;
iy = board_size[1] / 2 + fit; // inside half width

seat = wall + under; // underside of the perfboard
top = seat + board_t;
mod_t = 1.6;

// The S3-Zero's pins are 7 columns apart, so it sits half a column off centre,
// with its USB end over the row nearest the back edge.
esp_w = 18;
esp_l = 23.5;
esp_t = 1.2;
esp_x = pitch / 2;
esp_y = (grid[1] - 1) / 2 * pitch + 1.59 - esp_l / 2;
usb_z = top + header + esp_t + 1.6; // middle of the port

// The sensors' pins are in the outermost columns and the modules reach outwards
pins_x = (grid[0] - 1) / 2 * pitch;
mod_x = pins_x - pin_edge + module_size[0] / 2;
chip_x = mod_x + chip_offset;
chip_z = top + header + mod_t + 1.1;

pillar = 3.2;
pillar_x = bx + pillar;
pillar_y = iy - 2.2;
ix = max(pillar_x + 1, mod_x + module_size[0] / 2 + 1); // inside half length
ox = ix + wall;
oy = iy + wall;
rim = max(usb_z + plug[1] / 2, chip_z + 0.5); // top of the walls
height = rim + wall;

// Above the board, midway between the S3-Zero and the volume sensor
jack_x = (esp_x - esp_w / 2 - mod_x + module_size[0] / 2) / 2;
jack_wall = 2; // thinner here, so that the nose comes all the way through
jack_front = oy - jack_wall; // the front of the jack's body rests against the wall
jack_slot = jack_nose[0] + 2 * jack_play;
jack_top = top + jack_nose_z + jack_nose[0] / 2 + 0.5; // the lid closes the slot down to here
jack_tab = jack_body[0] / 2 + jack_play + 1.7; // lid tabs beside it

assert(module_size[1] < 2 * iy, "The sensor modules are too long for this board");
assert(mod_x - module_size[0] / 2 > esp_x + esp_w / 2 + 3, "The sensors are too close to the S3-Zero");
assert(!midi_jack || jack_body[2] + 1 < rim - top, "The MIDI jack is too tall to fit over the board");
assert(!midi_jack || jack_top + 0.5 < rim, "The nose of the MIDI jack is too high");

module rounded (x, y, r) {
  offset(r) square([2 * (x - r), 2 * (y - r)], center = true);
}

// Flat slab with a bevel on its bottom edge
module slab (h) {
  hull() {
    linear_extrude(e) rounded(ox - 0.8, oy - 0.8, 3.2);
    translate([0, 0, 0.8]) linear_extrude(h - 0.8) rounded(ox, oy, 4);
  }
}

module block (x0, x1, y0, y1, z0, z1) {
  translate([x0, y0, z0]) cube([x1 - x0, y1 - y0, z1 - z0]);
}

module four () {
  for (x = [-1, 1], y = [-1, 1]) scale([x, y, 1]) children();
}

module base () {
  difference() {
    union() {
      difference() {
        slab(rim);
        translate([0, 0, wall]) linear_extrude(rim) rounded(ix, iy, 1);
      }
      four() {
        // screw pillars, which also stop the board sliding endways
        translate([pillar_x, pillar_y, wall - e]) cylinder(r = pillar, h = rim - wall + e);
        block(bx, ix + e, pillar_y, iy + e, wall - e, rim);
        block(pillar_x, ix + e, pillar_y - pillar, iy + e, wall - e, rim);
        // the long edges of the board rest on these
        block(12, bx + 1, board_size[1] / 2 - 1.6, iy + e, wall - e, seat);
        // pins for its corner holes
        translate([corner_holes[0] / 2, corner_holes[1] / 2, 0]) {
          translate([0, 0, wall - e]) cylinder(r = 2.6, h = under + e);
          translate([0, 0, seat - e]) cylinder(d = corner_hole_d - 0.3, h = board_t - 0.6 + e);
          translate([0, 0, top - 0.6 - e]) cylinder(d1 = corner_hole_d - 0.3, d2 = corner_hole_d - 1, h = 0.6);
        }
      }
    }
    four() translate([pillar_x, pillar_y, rim]) {
      translate([0, 0, -11]) cylinder(d = screw_d, h = 11 + e);
      translate([0, 0, -0.6]) cylinder(d1 = screw_d, d2 = screw_d + 1, h = 0.6 + e);
    }
    // The plug's body goes in here, up to the port. The lid closes the top.
    block(esp_x - plug[0] / 2, esp_x + plug[0] / 2, iy - e, oy + 1, usb_z - plug[1] / 2, rim + 1);
    if (midi_jack) {
      // the jack's body sits in here, and its nose in the slot. Both are open at
      // the top, so that the board can be lowered in.
      block(jack_x - jack_body[0] / 2 - jack_play - 0.3, jack_x + jack_body[0] / 2 + jack_play + 0.3, iy - e, jack_front, top - 0.4, rim + 1);
      translate([jack_x, 0, top + jack_nose_z - 0.3]) hull() for (z = [0, 20]) translate([0, 0, z]) rotate([-90, 0, 0]) cylinder(d = jack_slot, h = oy + 1);
    }
  }
}

// Drawn in place
module lid () {
  difference() {
    union() {
      translate([0, 0, height]) mirror([0, 0, 1]) slab(wall);
      // closes the slot above the jack's nose
      if (midi_jack) block(jack_x - jack_slot / 2 + 0.2, jack_x + jack_slot / 2 - 0.2, jack_front + 0.1, oy - 0.1, jack_top, rim + e);
      // These hold the board down, and keep the lid in line
      for (x = [-1, 1], y = [-1, 1]) difference() {
        // beside the MIDI jack there is only room for narrow ones
        if (midi_jack && x < 0 && y > 0) for (a = [-1, 1]) block(jack_x + a * jack_tab - 1.1, jack_x + a * jack_tab + 1.1, iy - 2.4, iy - 0.2, top + 0.1, rim + e);
        else scale([x, y, 1]) block(13, 24, iy - 2.4, iy - 0.2, top + 0.1, rim + e);
        // easier to start
        translate([0, y * (iy - 0.2), top]) rotate([45, 0, 0]) cube([100, 0.8, 0.8], center = true);
      }
    }
    four() translate([pillar_x, pillar_y, 0]) {
      cylinder(d = 3.4, h = height + 1);
      translate([0, 0, height - 1.9]) cylinder(d1 = 3.4, d2 = 6.6, h = 1.6);
      translate([0, 0, height - 0.3 - e]) cylinder(d = 6.6, h = 1);
    }
    // openings, wider than the sensor's 25 to 27 degree beam
    for (s = [-1, 1]) translate([s * chip_x, 0, 0]) hull() for (z = [rim - 1, height + 1]) translate([0, 0, z]) linear_extrude(e) offset(1.5) square([1.5 + 2 * (z - chip_z) * tan(20), 4 + 2 * (z - chip_z) * tan(20)], center = true);
  }
}

// ---------- the real parts ----------

module header_pins (n) {
  color("black") block(-1.27, 1.27, -n * 1.27, n * 1.27, top, top + header);
  color("gold") for (i = [0:n - 1]) translate([0, (i - (n - 1) / 2) * pitch, 0]) block(-0.32, 0.32, -0.32, 0.32, top + header - 8.5, top + header + 2.8);
}

module mocks () {
  // for the check, as far to each side as it may sit
  if (midi_jack) for (x = part == "check-parts" ? [-jack_play, jack_play] : [0]) translate([jack_x + x, jack_front, top]) {
    color("dimgray") block(-jack_body[0] / 2, jack_body[0] / 2, -jack_body[1], 0, 0, jack_body[2]);
    color("silver") translate([0, 0, jack_nose_z]) rotate([-90, 0, 0]) cylinder(d = jack_nose[0], h = jack_nose[1]);
  }
  color("green") difference() {
    block(-board_size[0] / 2, board_size[0] / 2, -board_size[1] / 2, board_size[1] / 2, seat, top);
    four() translate([corner_holes[0] / 2, corner_holes[1] / 2, 0]) cylinder(d = corner_hole_d, h = height);
  }
  translate([esp_x, esp_y, 0]) {
    for (x = [-3, 3]) translate([x * pitch, 0, 0]) header_pins(9);
    translate([0, 0, top + header]) {
      color("dimgray") block(-esp_w / 2, esp_w / 2, -esp_l / 2, esp_l / 2, 0, esp_t);
      color("silver") block(-4.5, 4.5, esp_l / 2 - 6, esp_l / 2 + 1.3, esp_t, esp_t + 3.2);
    }
  }
  for (s = [0, 180]) rotate([0, 0, s]) {
    translate([pins_x, 0, 0]) header_pins(6);
    translate([mod_x, 0, top + header]) {
      color("purple") linear_extrude(mod_t) {
        square([module_size[0], 15.5], center = true);
        hull() for (y = [-1, 1]) translate([0, y * (module_size[1] / 2 - 2.4)]) circle(d = 4.8);
      }
      color("black") block(chip_offset - 1.4, chip_offset + 1.4, -2.4, 2.4, mod_t, mod_t + 1.1);
    }
  }
}

if (part == "assembly") {
  color("steelblue") base();
  color("lightsteelblue", 0.4) translate([0, 0, 25]) lid();
  mocks();
}
if (part == "base") base();
// prints with its outside face down
if (part == "lid") translate([0, 0, height]) rotate([180, 0, 0]) lid();
// used to check that nothing collides
if (part == "check-parts") mocks();
if (part == "check-lid") lid();
if (part == "check-beam") for (s = [-1, 1]) translate([s * chip_x, 0, chip_z]) cylinder(d1 = 1, d2 = 1 + 40 * tan(13.5), h = 20);
if (part == "check-usb") block(esp_x - 6, esp_x + 6, esp_y + esp_l / 2 + 1.4, 50, usb_z - 3.5, usb_z + 3.5);

echo(str("Outside: ", 2 * ox, " x ", 2 * oy, " x ", height));
echo(str("Between the sensors: ", 2 * chip_x));
if (midi_jack) echo("MIDI: 1 3.5 mm stereo jack for circuit boards");
echo("Screws: 4 M3x12 countersunk");

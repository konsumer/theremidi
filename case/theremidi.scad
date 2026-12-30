// theremidi case
//
// Open in OpenSCAD and choose options in the Customizer, or see README.md.
// All sizes are mm. The front is -Y, the USB port is in the back wall (+Y),
// the pitch hand is on the right (+X) and the volume hand is on the left (-X).

/* [What to show] */
part = "assembly"; // [assembly, body, lid, clamps, test: small pieces to test the fit, all: all parts laid out]
// Show the board, antennas and modules in the assembly
show_parts = true;

/* [Board] */
board = "esp32-s3-zero"; // [esp32-s3-zero: Waveshare ESP32-S3-Zero, rp2040-zero: Waveshare RP2040-Zero, pico: Raspberry Pi Pico or Pico 2, esp32-s3-devkitc: ESP32-S3-DevKitC-1, esp32-c6-devkitc: ESP32-C6-DevKitC-1, esp32-c3-devkitm: ESP32-C3-DevKitM-1, esp32-devkitc: ESP32-DevKitC V4, esp32-s2-mini: Lolin S2 Mini, esp32-c3-supermini: ESP32-C3 SuperMini, custom]
// Space under the board. Header pins pointing down need 12, jumper wires on them need 20.
board_lift = 12; // [4:1:22]

/* [Custom board] */
custom_width = 28.5;
// Without the USB port
custom_length = 51.5;
// How far the USB port sticks out past the board edge
custom_usb_overhang = 1;
// How far a radio module sticks out past the other end
custom_module_overhang = 0;
// Tallest part at the end away from the USB port
custom_part_height = 3.3;
// Distance from the long edge to the inside of the pin row
custom_pin_edge = 4;

/* [Pitch hand, right] */
pitch_sensor = "rod"; // [rod: Rod or stiff wire, telescopic: Telescopic antenna with threaded base, distance: Distance sensor, analog: Panel hole, none]
/* [Volume hand, left] */
volume_sensor = "loop"; // [loop: Loop with two legs, rod: Single rod out of the side, telescopic: Telescopic antenna with threaded base, distance: Distance sensor, analog: Panel hole, none]

/* [Antennas] */
// Measure yours. Coat hangers are often 2 to 2.5. Include any insulation.
rod_d = 2.5; // [1:0.1:8]
loop_wire_d = 2.5; // [1:0.1:8]
// Distance between the two legs of the loop
loop_gap = 30; // [16:1:36]
// Diameter of the antenna's base
telescopic_d = 8; // [4:0.1:10]
// Thread in the antenna's base
telescopic_bolt = 3; // [2.5, 3, 4]
// Clips for oscillator circuit boards
oscillator_boards = false;
// Width and depth of each oscillator board
oscillator_size = [30, 40];

/* [Distance sensors and panel holes] */
module_type = "gy"; // [gy: Generic GY-VL53L0X 25 x 10.7, small: VL53L0/1XV2 with two screw ears 24.8 x 10.2, pololu: Pololu, adafruit: Adafruit STEMMA QT, custom]
custom_module = [25.4, 17.8];
// Leans the two sensors away from each other
sensor_tilt = 8; // [0:1:12]
// 7.2 fits most potentiometers
analog_hole_d = 7.2;

/* [MIDI jack and status light] */
midi_jack = "trs"; // [trs: 3.5 mm panel jack, din: 5-pin DIN socket, none]
trs_hole_d = 6.3;
din_hole_d = 15.5;
// thin: the light shines through a thin spot. hole: for a 5 mm LED or a light pipe.
led_window = "thin"; // [thin, hole, none]

/* [Case] */
width = 210; // [170:1:300]
depth = 110; // [90:1:160]
height = 50; // [44:1:80]
wall = 4; // [3:0.5:8]
// insert: heat-set M3 inserts. thread: M3 screws cut straight into the plastic.
screw_holes = "insert"; // [insert, thread]
insert_d = 4.1;
// Gap added around parts that must fit. Raise it if your prints come out tight.
fit = 0.3; // [0.1:0.05:0.6]
// Diameter of stick-on rubber feet, or 0
feet_d = 10;

/* [Hidden] */
$fn = 48;
e = 0.01;
corner = 9;
lip_h = 3;
hb = height - wall; // top of the body, underside of the lid
ix = width / 2 - wall; // inside half width
iy = depth / 2 - wall; // inside half depth
m3 = 3.4;
nut_w = 5.8; // M3 nut, 5.5 across the flats
nut_h = 2.8;
screw_d = screw_holes == "insert" ? insert_d : 2.7;

// name, width, length, USB overhang, module overhang, USB port positions,
// part height at the far end, clear margin for pins at each long edge
boards = [
  ["esp32-s3-zero", 18, 23.5, 1.3, 0, [0], 1.5, 4],
  ["rp2040-zero", 18, 23.5, 1.3, 0, [0], 1.5, 4],
  ["pico", 21, 51, 1.3, 0, [0], 1.5, 4],
  ["esp32-s3-devkitc", 25.4, 62.74, 0.9, 6.35, [-6.7, 6.7], 3.3, 4],
  ["esp32-c6-devkitc", 25.4, 51.8, 0.4, 6.35, [-7.2, 7.2], 3.3, 4],
  ["esp32-c3-devkitm", 25.4, 38.91, 0.7, 5.4, [0], 2.6, 4],
  ["esp32-devkitc", 27.94, 48.26, 0.8, 6.04, [0], 3.3, 4],
  ["esp32-s2-mini", 25.4, 34.3, 0.3, 0, [0], 1.5, 6.5],
  ["esp32-c3-supermini", 18, 22.52, 1, 0, [0], 1.5, 4],
  ["custom", custom_width, custom_length, custom_usb_overhang, custom_module_overhang, [0], custom_part_height, custom_pin_edge]
];
b = boards[search([board], boards)[0]];
bw = b[1];
bl = b[2];
b_over = b[3];
b_module = b[4];
b_ports = b[5];
b_parts = b[6];
b_edge = b[7];
pcb = 1.6;
bz = wall + board_lift; // underside of the board
bt = bz + pcb; // top of the board
by = iy - bl; // end of the board away from USB

// The clamp only presses in the middle, so wires can leave the pins beside it
clamp_drop = 4;
clamp_h = 5;
clamp_z = bt + b_parts + clamp_drop; // top of the clamp posts
clamp_x = bw / 2 + 7.5;

modules = [["gy", [25.2, 10.7]], ["small", [24.8, 10.2]], ["pololu", [17.8, 12.7]], ["adafruit", [25.4, 17.8]], ["custom", custom_module]];
sm = modules[search([module_type], modules)[0]][1];
sensor_x = ix - 27;
strap_x = sm[0] / 2 + 6;

// The small module has a screw ear at each end, its chip is off-centre, and it
// has parts on its back. Its pins go towards the back of the case (+Y).
eared = module_type == "small";
ear_body = 15.5; // width without the ears
ear_h = 4.8;
ear_holes = 19.8; // between the centres
chip_y = eared ? -2.13 : 0;
sm_pcb = eared ? 1.6 : 1.2;
// The strap's feet reach this much further than its ends, so thin boards are held too
strap_gap = eared ? 0.3 : 0;

is_side = volume_sensor == "loop" || volume_sensor == "rod" || volume_sensor == "telescopic";
is_up = pitch_sensor == "rod" || pitch_sensor == "telescopic";
mast_x = ix - 11;
mast_top = hb - lip_h - 0.4;
mast_d = pitch_sensor == "rod" ? rod_d : telescopic_d;
mast_floor = pitch_sensor == "rod" ? wall + 1 : wall + 6;
arm_l = 30;
arm_z = 23;
arm_d = volume_sensor == "loop" ? loop_wire_d : volume_sensor == "rod" ? rod_d : telescopic_d;
arms = volume_sensor == "loop" ? [-loop_gap / 2, loop_gap / 2] : [0];
arm_top = arm_z + arm_d / 2 + 9;

jack_x = -56;
jack_z = 23;
osc_x = 50;
osc_y = -18;

lid_screws = [for (x = [-1, 1], y = [-1, 1]) each [[x * (ix - 4.5), y * (iy - 4.5)], [x * 35, y * (iy - 3.5)]]];

assert(clamp_z + clamp_h + 4 < hb, "The board sits too high: lower board_lift or raise height");
assert(by - b_module > -iy + 14, "The board is too long: raise depth");
assert(bw / 2 + 13 < 30, "The board is too wide for its place");
assert(!is_side || arm_top + 2 < hb, "Raise height to fit the volume antenna");
assert(!oscillator_boards || (oscillator_size[0] <= 34 && oscillator_size[1] <= 42 + (depth - 110) && bw / 2 + 12.5 < osc_x - oscillator_size[0] / 2 - 2), "The oscillator boards are too big");
assert(mast_d < 10.1, "The antenna is too thick for its socket");

// ---------- shapes ----------

module rounded (w, d, r) {
  offset(r) square([w - 2 * r, d - 2 * r], center = true);
}

// A solid slab with a bevel on its bottom edge
module slab (w, d, h, r, bevel) {
  hull() {
    linear_extrude(e) rounded(w - 2 * bevel, d - 2 * bevel, r - bevel);
    translate([0, 0, bevel]) linear_extrude(h - bevel) rounded(w, d, r);
  }
}

module block (x0, x1, y0, y1, z0, z1) {
  translate([x0, y0, z0]) cube([x1 - x0, y1 - y0, z1 - z0]);
}

module nut () {
  cylinder(d = nut_w / cos(30), h = nut_h, $fn = 6);
}

// Hole for an M3 screw going down from z = 0
module screw_hole (h) {
  translate([0, 0, -h]) cylinder(d = screw_d, h = h + e);
  translate([0, 0, -0.6]) cylinder(d1 = screw_d, d2 = screw_d + 1.2, h = 0.6 + e);
}

// ---------- body ----------

module board_seat () {
  // rests under the middle of the board, clear of the pins and the USB solder
  block(-(bw / 2 - b_edge), bw / 2 - b_edge, by + 0.5, iy - 9, wall - e, bz);
  block(-2, 2, iy - 9 - e, iy + e, wall - e, bz);
  for (s = [-1, 1]) scale([s, 1, 1]) {
    // side guides
    block(bw / 2 + fit, bw / 2 + fit + 3, iy - 14, iy - 9, wall - e, bt + 1);
    // clamp posts
    block(bw / 2 + fit + 2.5, bw / 2 + 12.5, by - 7, by + 6, wall - e, clamp_z);
    block(bw / 2 + fit, bw / 2 + 4, by + 1, by + 6, wall - e, bt + 1);
  }
}

module board_cuts () {
  for (s = [-1, 1]) translate([s * clamp_x, by - 0.5, clamp_z]) screw_hole(9);
  skin = max(0.8, b_over + 0.2);
  for (x = b_ports) translate([x, 0, bt + 1.6]) {
    // connector
    rotate([90, 0, 0]) translate([0, 0, -iy - wall - 1]) linear_extrude(wall + 1 + e) rounded(10, 4.2, 1.2);
    // room for the plug's body
    rotate([90, 0, 0]) translate([0, 0, -iy - wall - 1]) linear_extrude(wall + 1 - skin) rounded(13, 9, 2);
  }
}

// Upright socket: the antenna is held for its whole height by the case
module mast () {
  block(ix - 26, ix + e, -12, 12, wall - e, mast_top);
}

module mast_cuts () {
  translate([mast_x, 0, mast_floor]) cylinder(d = mast_d + fit + 0.1, h = height);
  translate([mast_x, 0, mast_top - 1]) cylinder(d1 = mast_d + fit, d2 = mast_d + fit + 2, h = 1 + e);
  if (pitch_sensor == "rod") {
    for (z = [wall + 11, mast_top - 9]) translate([0, 0, z]) {
      translate([ix - 27, 0, 0]) rotate([0, 90, 0]) cylinder(d = m3, h = 27 - 11);
      // nut slides in from the front
      translate([ix - 20, 0, 0]) rotate([0, 90, 0]) rotate([0, 0, 30]) nut();
      block(ix - 20, ix - 20 + nut_h, -13, 0, -nut_w / 2, nut_w / 2);
    }
  } else {
    translate([mast_x, 0, -e]) cylinder(d = telescopic_bolt + 0.4, h = height / 2);
    translate([mast_x, 0, -e]) cylinder(d = 2 * telescopic_bolt + 1.5, h = telescopic_bolt + 1);
    block(ix - 27, mast_x, -2, 2, mast_floor, mast_floor + 5);
  }
}

// Sideways socket for the loop's legs or a single antenna
module arm () {
  y = max(arms) + max(arm_d / 2 + 5, 9);
  block(-ix - e, -ix + arm_l, -y, y, wall - e, arm_top);
}

module arm_cuts () {
  for (y = arms) translate([0, y, 0]) {
    len = volume_sensor == "telescopic" ? 22 : wall + arm_l - 3;
    translate([-ix - wall - 1, 0, arm_z]) rotate([0, 90, 0]) cylinder(d = arm_d + fit + 0.1, h = len + 1);
    if (volume_sensor == "telescopic") {
      translate([-ix, 0, arm_z]) rotate([0, 90, 0]) cylinder(d = telescopic_bolt + 0.4, h = arm_l + 1);
    } else {
      translate([-ix + arm_l - 8, 0, arm_z]) cylinder(d = m3, h = height);
      // nut slides in from the end
      translate([-ix + arm_l - 8, 0, arm_z + arm_d / 2 + 2]) {
        nut();
        block(0, 9, -nut_w / 2, nut_w / 2, 0, nut_h);
      }
    }
  }
}

// Holds a bare circuit board by its corners. Two screws with washers keep it down.
module tray () {
  w = oscillator_size[0] / 2 + fit;
  d = oscillator_size[1] / 2 + fit;
  for (x = [-1, 1], y = [-1, 1]) scale([x, y, 1]) difference() {
    block(w - 4, w + 2, d - 4, d + 2, wall - e, wall + 9);
    block(w - 5, w, d - 5, d, wall + 6, wall + 10);
  }
  for (x = [-1, 1]) translate([x * (w + 1.4), 0, 0]) difference() {
    block(x > 0 ? -1.2 : -5.5, x > 0 ? 5.5 : 1.2, -4.5, 4.5, wall - e, wall + 7.4);
    translate([x * 2.2, 0, wall + 7.4]) screw_hole(7);
  }
}

module midi_cuts () {
  translate([jack_x, iy, jack_z]) rotate([-90, 0, 0]) {
    if (midi_jack == "trs") {
      translate([0, 0, -e]) cylinder(d = trs_hole_d, h = wall + 1);
      // thinner here, so the jack's short thread reaches through
      translate([-7, -7, -e]) cube([14, 14, wall - 2.2]);
    }
    if (midi_jack == "din") {
      translate([0, 0, -e]) cylinder(d = din_hole_d, h = wall + 1);
      for (s = [-1, 1]) translate([s * 11.15, 0, -e]) cylinder(d = m3, h = wall + 1);
    }
  }
}

module body () {
  difference() {
    union() {
      difference() {
        slab(width, depth, hb, corner, 1.2);
        translate([0, 0, wall]) linear_extrude(height) rounded(2 * ix, 2 * iy, corner - wall);
      }
      intersection() {
        slab(width, depth, hb, corner, 1.2);
        union() {
          // lid screw pillars run the full height and are part of the walls
          for (p = lid_screws) hull() {
            translate([p[0], p[1], wall - e]) cylinder(r = 5.5, h = hb - wall + e);
            translate([p[0], sign(p[1]) * (iy + 1), wall - e]) cylinder(r = 5.5, h = hb - wall + e);
          }
          board_seat();
          if (is_up) mast();
          if (is_side) arm();
          if (oscillator_boards) for (s = [-1, 1]) translate([s * osc_x, osc_y, 0]) tray();
        }
      }
    }
    for (p = lid_screws) translate([p[0], p[1], hb]) screw_hole(10);
    board_cuts();
    if (is_up) mast_cuts();
    if (is_side) arm_cuts();
    midi_cuts();
    if (feet_d > 0) for (x = [-1, 1], y = [-1, 1]) translate([x * (width / 2 - 16 - feet_d / 2), y * (depth / 2 - 8 - feet_d / 2), -e]) cylinder(d = feet_d + 0.6, h = 1);
  }
}

// ---------- lid ----------
// Drawn with its outside face at z = 0 and the inside of the case upwards,
// which is also how it prints.

module sensor_frame (s) {
  h = wall + 2.5 + (strap_x + 4.5) * sin(sensor_tilt);
  translate([s * sensor_x, 0, h]) rotate([0, -s * sensor_tilt, 0]) children();
}

module sensor_seat (s) {
  intersection() {
    sensor_frame(s) {
      block(-strap_x - 4.5, strap_x + 4.5, -sm[1] / 2 - (eared ? 5.5 : 2.5), sm[1] / 2 + 2.5, -30, 0);
      // walls around the module, open at the sides for wires
      for (x = [-1, 1]) scale([x, 1, 1]) block(sm[0] / 2 + fit, strap_x + 4.5, -5, 5, -1, sm_pcb);
      for (x = [-1, 1], y = [-1, 1]) scale([x, y, 1]) block(eared ? ear_body / 2 - 2.5 : sm[0] / 2 - 3, eared ? ear_body / 2 : sm[0] / 2 + 2.5, sm[1] / 2 + fit, sm[1] / 2 + 2.5, -1, sm_pcb);
    }
    translate([-width, -depth, 0]) cube([2 * width, 2 * depth, 60]);
  }
}

module sensor_cuts (s) {
  sensor_frame(s) {
    if (eared) {
      // the face lies flat, with room for the solder of the pins and for the chip
      block(-ear_body / 2, ear_body / 2, 2.2, sm[1] / 2 + fit, -3.2, e);
      translate([0, chip_y, -1 - e]) linear_extrude(1 + 3 * e) rounded(10, 6, 2);
    } else difference() {
      // the parts on the module's face hang in here; its corners rest on ledges
      block(-sm[0] / 2 - fit, sm[0] / 2 + fit, -sm[1] / 2 - fit, sm[1] / 2 + fit, -3.2, e);
      for (x = [-1, 1], y = [-1, 1]) scale([x, y, 1]) block(sm[0] / 2 - 2.2, sm[0], sm[1] / 2 - 3, sm[1], -4, 0);
    }
    // opening, wider than the sensor's 25 to 27 degree beam
    open_y = eared ? 6 : 7;
    translate([0, chip_y, 0]) hull() {
      translate([0, 0, -1]) linear_extrude(e) rounded(10, open_y, 2);
      translate([0, 0, -31]) linear_extrude(e) rounded(10 + 60 * tan(18), open_y + 60 * tan(18), 6);
    }
    for (x = [-1, 1]) translate([x * strap_x, 0, sm_pcb]) screw_hole(6);
  }
}

module lid () {
  // the S3-Zero's LED is 8.7 from its USB edge, from Waveshare's CAD
  led_y = iy - (board == "esp32-s3-zero" ? 8.7 : bl * 0.55);
  difference() {
    union() {
      slab(width, depth, wall, corner, 1.2);
      difference() {
        union() {
          // lip that fits inside the walls
          translate([0, 0, wall - e]) linear_extrude(lip_h) difference() {
            rounded(2 * (ix - fit), 2 * (iy - fit), corner - wall);
            rounded(2 * (ix - fit - 3), 2 * (iy - fit - 3), 2);
          }
          // stiffening ribs
          for (y = [-22, 22]) block(-ix + 1, ix - 1, y - 2, y + 2, wall - e, wall + 5);
          if (pitch_sensor != "distance" && volume_sensor != "distance") for (x = [-40, 40]) block(x - 2, x + 2, -22, 22, wall - e, wall + 5);
        }
        for (p = lid_screws) hull() {
          translate([p[0], p[1], wall]) cylinder(r = 5.5 + fit, h = 10);
          translate([p[0], sign(p[1]) * (iy + 5), wall]) cylinder(r = 5.5 + fit, h = 10);
        }
      }
      if (pitch_sensor == "distance") sensor_seat(1);
      if (volume_sensor == "distance") sensor_seat(-1);
    }
    // countersunk M3
    for (p = lid_screws) translate([p[0], p[1], 0]) {
      translate([0, 0, -e]) cylinder(d = m3, h = 20);
      translate([0, 0, -e]) cylinder(d1 = 6.6, d2 = m3, h = 1.8);
    }
    if (is_up) translate([mast_x, 0, -e]) {
      cylinder(d = mast_d + fit + 0.3, h = 20);
      cylinder(d1 = mast_d + fit + 1.5, d2 = mast_d + fit + 0.3, h = 0.7);
    }
    if (pitch_sensor == "distance") sensor_cuts(1);
    if (volume_sensor == "distance") sensor_cuts(-1);
    if (pitch_sensor == "analog") translate([sensor_x, 0, -e]) cylinder(d = analog_hole_d, h = 20);
    if (volume_sensor == "analog") translate([-sensor_x, 0, -e]) cylinder(d = analog_hole_d, h = 20);
    if (led_window == "thin") translate([0, led_y, 0.6]) cylinder(d = 12, h = 20);
    if (led_window == "hole") translate([0, led_y, -e]) cylinder(d = 5.2, h = 20);
  }
}

// ---------- clamps ----------

// Holds the board down and against the back wall. Drawn in place.
module board_clamp () {
  difference() {
    union() {
      block(-bw / 2 - 12.5, bw / 2 + 12.5, by - 7, by + 5, clamp_z, clamp_z + clamp_h);
      // middle pad, with 1 mm left for foam tape
      block(-(bw / 2 - b_edge), bw / 2 - b_edge, by, by + 5, bt + b_parts + 1, clamp_z + e);
      // stops the board sliding back when you push a plug in
      for (s = [-1, 1]) scale([s, 1, 1]) block(bw / 2 - 3, bw / 2, by - 5, by, bz + 0.3, clamp_z + e);
    }
    // slots, so it can be pushed up tight before tightening
    for (s = [-1, 1]) hull() for (y = [-1.5, 1.5]) translate([s * clamp_x, by - 0.5 + y, 0]) cylinder(d = m3, h = height);
  }
}

module sensor_strap () {
  difference() {
    union() {
      for (x = [-1, 1]) translate([x * strap_x, 0, 0]) linear_extrude(3.5) {
        rounded(8.5, 8, 2);
        if (eared) translate([-4.25, -4]) square([8.5, 4]);
      }
      // narrow, to pass between header pins, and tall, to stay stiff
      // With ears it is wider on the side without pins, flush with the ends, to print on that side.
      block(-strap_x + 3, strap_x - 3, eared ? -4 : -2, 2, 0, eared ? 6 : 5.5);
      // feet that press on the ears
      if (eared) for (x = [-1, 1]) scale([x, 1, 1]) block(ear_body / 2 + 0.6, sm[0] / 2 - 0.2, -4, 2, -strap_gap, e);
    }
    // room for the parts on the module's back
    if (eared) block(-ear_body / 2 - 0.6, ear_body / 2 + 0.6, -5, 3, -1, 2.2);
    for (x = [-1, 1]) translate([x * strap_x, 0, 0]) {
      translate([0, 0, -e]) cylinder(d = m3, h = 10);
      // room for the screw head
      translate([0, 0, 3.5]) cylinder(d = 7, h = 10);
    }
  }
}

// On its flush side if it has feet, so nothing hangs in the air
module strap_to_print () {
  if (eared) translate([0, 3, 4]) rotate([90, 0, 0]) sensor_strap();
  else sensor_strap();
}

module clamps () {
  translate([0, by, clamp_z + clamp_h]) rotate([180, 0, 0]) board_clamp();
  n = (pitch_sensor == "distance" ? 1 : 0) + (volume_sensor == "distance" ? 1 : 0);
  if (n > 0) for (i = [1:n]) translate([0, -8 - 11 * i, 0]) strap_to_print();
}

// ---------- the real parts, for the assembly ----------

module mock_board () {
  color("green") block(-bw / 2, bw / 2, by, iy, bz, bt);
  // header pins pointing down
  if (board_lift >= 12) color("gold") for (s = [-1, 1]) scale([s, 1, 1]) block(bw / 2 - b_edge + 1, bw / 2 - 0.4, by + 0.4, iy - 0.4, bz - 11.5, bz);
  color("silver") for (x = b_ports) block(x - 4.5, x + 4.5, iy - 6, iy + b_over, bt, bt + 3.2);
  if (b_module > 0) color("silver") block(-9, 9, by - b_module, by + 18, bt, bt + b_parts);
}

module mock_antennas () {
  color("silver") {
    if (is_up) translate([mast_x, 0, mast_floor]) cylinder(d = mast_d, h = 300);
    if (volume_sensor == "loop") {
      for (y = arms) translate([-ix - wall - 20, y, arm_z]) rotate([0, 90, 0]) cylinder(d = arm_d, h = 20 + wall + arm_l - 4);
      a = asin(loop_gap / 150);
      translate([-ix - wall - 20 - 75 * cos(a), 0, arm_z]) rotate([0, 0, a]) rotate_extrude(angle = 360 - 2 * a, $fn = 96) translate([75, 0]) circle(d = arm_d);
    } else if (is_side) translate([-ix - wall - 250, 0, arm_z]) rotate([0, 90, 0]) cylinder(d = arm_d, h = volume_sensor == "rod" ? 250 + wall + arm_l - 4 : 250 + 21.5);
  }
}

module in_lid () {
  translate([0, 0, height]) mirror([0, 0, 1]) children();
}

module mock_modules () {
  for (s = [-1, 1]) if ((s > 0 ? pitch_sensor : volume_sensor) == "distance") in_lid() sensor_frame(s) {
    color("green") if (eared) linear_extrude(sm_pcb) difference() {
      union() {
        square([ear_body, sm[1]], center = true);
        hull() for (x = [-1, 1]) translate([x * (sm[0] - ear_h) / 2, 0]) circle(d = ear_h);
      }
      for (x = [-1, 1]) translate([x * ear_holes / 2, 0]) circle(d = 3.1);
    } else block(-sm[0] / 2, sm[0] / 2, -sm[1] / 2, sm[1] / 2, 0, sm_pcb);
    color("black") translate([0, chip_y, 0]) block(-2.4, 2.4, -1.4, 1.4, -1.2, 0);
    // tallest parts on the back
    if (eared) color("dimgray") block(-6.8, 6.8, -4.8, 2, sm_pcb, sm_pcb + 1.4);
    // six header pins along the long edge (either one, if there are no ears), and their solder on the other side
    for (y = eared ? [1] : [-1, 1]) scale([1, y, 1]) {
      color("black") block(-7.6, 7.6, sm[1] / 2 - 2.54, sm[1] / 2, sm_pcb, sm_pcb + 2.5);
      color("gold") block(-6.7, 6.7, sm[1] / 2 - 1.6, sm[1] / 2 - 0.95, sm_pcb, sm_pcb + 8.3);
      color("silver") block(-7.25, 7.25, sm[1] / 2 - 2.1, sm[1] / 2 - 0.4, -1.5, 0);
    }
  }
  if (oscillator_boards) color("green") for (s = [-1, 1]) translate([s * osc_x, osc_y, wall + 6]) translate([-oscillator_size[0] / 2, -oscillator_size[1] / 2, 0]) cube([oscillator_size[0], oscillator_size[1], 1.6]);
}

module mocks () {
  mock_board();
  mock_antennas();
  mock_modules();
}

module straps_in_place () {
  for (s = [-1, 1]) if ((s > 0 ? pitch_sensor : volume_sensor) == "distance") in_lid() sensor_frame(s) translate([0, 0, sm_pcb + strap_gap]) sensor_strap();
}

if (part == "assembly") {
  color("steelblue") body();
  color("orange") board_clamp();
  color("orange") straps_in_place();
  color("lightsteelblue", $preview ? 0.4 : 1) in_lid() lid();
  if (show_parts) mocks();
}
if (part == "body") body();
if (part == "lid") lid();
if (part == "clamps") clamps();
if (part == "test") {
  intersection() {
    body();
    block(-bw / 2 - 14, bw / 2 + 14, by - 9, depth, -1, clamp_z + 1);
  }
  // one sensor holder, cut from the lid, with its strap
  s = pitch_sensor == "distance" ? 1 : -1;
  if (pitch_sensor == "distance" || volume_sensor == "distance") translate([-s * sensor_x, by - 44, 0]) {
    intersection() {
      lid();
      block(s * sensor_x - strap_x - 6, s * sensor_x + strap_x + 6, -13, 13, -1, 40);
    }
    translate([s * sensor_x, -22, 0]) strap_to_print();
  }
  translate([0, 2 * by - 20, clamp_z + clamp_h]) rotate([180, 0, 0]) board_clamp();
}
if (part == "all") {
  body();
  translate([0, depth + 10, 0]) lid();
  translate([0, -depth / 2 - 20, 0]) clamps();
}
// used to check that nothing collides
if (part == "check-lid") in_lid() lid();
if (part == "check-clamp") {
  board_clamp();
  straps_in_place();
}
if (part == "check-parts") mocks();

// ---------- shopping list ----------

straps_n = (pitch_sensor == "distance" ? 1 : 0) + (volume_sensor == "distance" ? 1 : 0);
trays_n = oscillator_boards ? 2 : 0;
arm_n = volume_sensor == "loop" ? 2 : volume_sensor == "rod" ? 1 : 0;
mast_n = pitch_sensor == "rod" ? 2 : 0;
echo(str("Lid: ", len(lid_screws), " M3x", round(wall) + 8, " countersunk screws"));
echo("Board clamp: 2 M3x12 screws");
if (straps_n > 0) echo(str("Sensor straps: ", 2 * straps_n, " M3x8 screws"));
if (trays_n > 0) echo(str("Oscillator boards: ", 2 * trays_n, " M3x8 screws with washers"));
if (screw_holes == "insert") echo(str("Heat-set M3 inserts: ", len(lid_screws) + 2 + 2 * straps_n + 2 * trays_n));
if (mast_n > 0) echo(str("Pitch rod: ", mast_n, " M3x20 screws, ", mast_n + 1, " M3 nuts, 1 ring terminal"));
if (arm_n > 0) echo(str("Volume antenna: ", arm_n, " M3x16 screws, ", arm_n + 1, " M3 nuts, 1 ring terminal"));
if (pitch_sensor == "telescopic") echo(str("Pitch antenna: 1 M", telescopic_bolt, "x12 screw, 1 ring terminal"));
if (volume_sensor == "telescopic") echo(str("Volume antenna: 1 M", telescopic_bolt, "x20 screw, 1 ring terminal"));

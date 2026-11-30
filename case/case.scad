// Football Shot Timer — 3D-printable case
// ------------------------------------------------------------------
// Two power options (set `power` below):
//   "18650"      a loose 18650 cell + TP4056 USB-C charger + 5 V booster (see ../football_timer/BATTERY.md).
//                Smaller box, a charging hole in the back wall, and the on/off switch is cut open.
//   "powerbank"  a USB power bank inside, as the first boxes.
// Three parts:
//   box   the bottom shell: sensor hole, clip pockets, tripod nut pocket
//   lid   display window (knock-out), knob hole, buzzer holes, snap clips (no screws)
//   roof  sun roof above the sensor, slides onto a rail on the front wall (IR sensors hate sunlight)
//
// Export one part at a time (or use the Makefile-style commands in README):
//   openscad -D 'part="box"'  -o stl/box.stl  case.scad
//   openscad -D 'part="lid"'  -o stl/lid.stl  case.scad
//   openscad -D 'part="roof"' -o stl/roof.stl case.scad
// part = "assembly" shows everything in place with grey dummy parts.
//
// Change the numbers in the first block to match YOUR parts, then re-export.
// All sizes in millimetres.

part = "assembly";

/* ================= power ============================================ */
power = "18650";               // "18650" or "powerbank"

/* ================= what goes inside — MEASURE YOURS ================= */
breadboard  = [80, 50, 40];    // length, width, height incl. the tallest thing on it (ESP32, wires)
sensor_zone = 40;              // free space behind the front wall (sensor back end + cable)
// power bank version
powerbank   = [100, 64, 15];   // length, width, height
cable_zone  = 50;              // free space behind the power bank: USB plug + cable bend
// 18650 version: the cell, charger and booster lie on the floor; the breadboard sits above them
cell_holder = [78, 21, 19];    // 1 x 18650 holder with the cell in it
charger     = [28, 17.5, 6];   // TP4056 USB-C module, incl. the USB-C socket
booster     = [37, 17.5, 7];   // MT3608 boost module, incl. its trimmer
usbc_hole   = [13, 7.5];       // charging hole in the back wall (wide enough for the plug's sleeve)
usbc_z      = 3.3;             // centre of the USB-C socket above the charger's underside
inner_h     = power == "18650" ? 80 : 75;   // inside height of the box

/* ================= sensor (E18-D80NK, M18 thread) =================== */
sensor_hole = 18.6;
sensor_z    = 45;              // sensor centre above the ground

/* ================= lid layout ======================================= */
display_body   = [12.7, 19.1]; // 0.56" single digit, outside size
display_window = [10.6, 17.0]; // visible opening in the lid
display_x      = power == "18650" ? 70 : 85;   // centre, measured from the front (sensor) face
display        = "knockout";   // "knockout": window sealed, outlined by a groove from below,
                               //             cut it out with a hobby knife when you fit the display
                               // "open":     window cut through already
display_skin   = 0.4;          // what's left of the lid in the knock-out groove
encoder_hole   = 7.5;          // knob shaft / bushing
encoder_x      = power == "18650" ? 106 : 122;
buzzer_x       = 32;

/* ================= shell ============================================ */
wall     = 3;
floor_t  = 3;
lid_t    = 3;
lip_h    = 4;                  // lip on the lid that drops into the box
clear    = 0.4;                // gap between lip and walls (printer tolerance)
corner_r = 6;

/* ================= snap clips (lid ↔ box, no tools) ================= */
// One clip on each long side. To open: pull both finger tabs outward and lift.
clip_w     = 22;               // width of a clip arm
clip_t     = 1.8;              // arm thickness (thinner = easier to open)
clip_len   = 20;               // arm length below the lid
clip_hook  = 1.2;              // how far the hook reaches into the box wall
clip_catch = 13;               // hook's catch face, below the lid underside
clip_gap   = 0.3;              // gap between arm and box wall

/* ================= tripod mount (standard 1/4"-20 thread) =========== */
// A regular 1/4"-20 hex nut drops into a pocket in the floor, from the inside.
// The tripod screw comes up through the floor and pulls the nut down onto it.
// The power bank rests on the nut block and two rails, so it holds the nut in place.
tripod_mount = true;
tripod_nut_af = 11.5;          // across flats (nut is 11.1 = 7/16")
tripod_nut_h  = 5.8;           // pocket depth (nut is 5.6 = 7/32")
tripod_hole   = 6.9;           // screw passes freely (1/4" = 6.35)
tripod_block  = 5;             // block height above the floor = how far the power bank is raised

/* ================= on/off switch (KCD11 mini rocker) ================ */
// Sits in the side wall next to the sensor, where the box has free space.
//   "knockout"  a sealed placeholder: the wall is thin there, with the hole outlined from
//               the inside. Cut along the outline with a hobby knife when you add the switch.
//   "open"      the hole is cut through already
//   "none"      nothing
switch       = power == "18650" ? "open" : "knockout";   // a battery box needs its switch
switch_cut   = [19.2, 13.2];   // hole, horizontal × vertical
switch_x     = 24;             // centre, measured from the front (sensor) face
switch_z     = power == "18650" ? 22 : 45;   // centre above the ground (the 18650 box is narrower: below the sensor)
switch_panel = 2;              // wall thickness around the switch (its clips need a thin panel)
switch_skin  = 0.6;            // what's left of the wall in the knock-out groove

/* ================= sun roof ========================================= */
// A roof with two side cheeks, high on the front wall. It slides down onto a dovetail
// rail above the sensor, so it comes off for transport.
roof_len   = 50;               // how far the roof sticks out in front of the box
roof_t     = 2.5;              // roof and cheek thickness
roof_cheek = 30;               // side cheeks reach this far below the roof, at the wall
rail       = [8, 12, 4];       // dovetail rail: narrow width, wide width, depth
rail_z     = 64;               // rail bottom (above the sensor's outer nut)
rail_clear = 0.3;              // play in the slot

/* ==================================================================== */

$fn = 64;

bat   = power == "18650";
rib   = 2;                                         // stop that keeps the power parts out of the sensor zone
bay_len = max(cell_holder.x, charger.x + 2 + booster.x, breadboard.x);   // 18650: length of the power bay
inner = bat ? [sensor_zone + rib + 1 + bay_len + 1, breadboard.y + 4]
            : [sensor_zone + rib + powerbank.x + 2 + rib + cable_zone, powerbank.y + 7];  // +2: 1 mm gap at each end of the power bank
outer = [inner.x + 2 * wall, inner.y + 2 * wall];
box_h = floor_t + inner_h;
pb_lift = tripod_mount ? tripod_block : 0;          // power bank / power parts sit this much above the floor
pb_x0   = wall + sensor_zone + rib + 1;             // front end of the power bank / power bay
pb_y0   = wall + (inner.y - powerbank.y) / 2;
// 18650 layout: the cell along one long side, charger + booster along the other,
// the charger against the back wall so its USB-C socket lines up with the charging hole.
cell_y0    = wall + 5;
mod_y0     = wall + inner.y - 5 - charger.y;
charger_x0 = wall + inner.x - charger.x - 0.2;
booster_x0 = charger_x0 - 2 - booster.x;
deck_z     = floor_t + pb_lift + cell_holder.z + 1; // underside of the breadboard (on posts)
// tripod screw: middle of the box; on the 18650 box under the cell holder (the heaviest part)
mount   = bat ? [pb_x0 + cell_holder.x / 2, cell_y0 + cell_holder.y / 2] : [outer.x / 2, outer.y / 2];

module rrect(size, r, h) {
  linear_extrude(h) offset(r) offset(-r) square(size);
}

/* ------------------------------ box ------------------------------- */

module box() {
  difference() {
    box_body();
    if (tripod_mount) translate([mount.x, mount.y, 0]) {
      translate([0, 0, floor_t + tripod_block - tripod_nut_h]) cylinder(d = tripod_nut_af / cos(30), h = tripod_nut_h + 1, $fn = 6);
      translate([0, 0, -1]) cylinder(d = tripod_hole, h = floor_t + tripod_block + 2);
    }
  }
}

module box_body() {
  difference() {
    rrect(outer, corner_r, box_h);
    // cavity
    translate([wall, wall, floor_t]) rrect(inner, corner_r - wall, box_h);
    // sensor hole in the front wall
    translate([-1, outer.y / 2, sensor_z]) rotate([0, 90, 0]) cylinder(d = sensor_hole, h = wall + 2);
    // drain holes in the sensor zone
    for (y = [wall + 14, outer.y - wall - 14])
      translate([wall + 12, y, -1]) cylinder(d = 3, h = floor_t + 2);
    // on/off switch (in the front long wall, y = 0)
    if (switch != "none") translate([switch_x, 0, switch_z]) {
      // thinner panel around the switch, from the inside
      translate([-switch_cut.x / 2 - 3, switch_panel, -switch_cut.y / 2 - 3]) cube([switch_cut.x + 6, wall, switch_cut.y + 6]);
      if (switch == "open")
        translate([-switch_cut.x / 2, -1, -switch_cut.y / 2]) cube([switch_cut.x, wall + 2, switch_cut.y]);
      else   // knock-out: a groove along the outline, leaving a thin skin on the outside
        translate([0, switch_skin, 0]) difference() {
          translate([-switch_cut.x / 2, 0, -switch_cut.y / 2]) cube([switch_cut.x, wall, switch_cut.y]);
          translate([-switch_cut.x / 2 + 0.8, -1, -switch_cut.y / 2 + 0.8]) cube([switch_cut.x - 1.6, wall + 2, switch_cut.y - 1.6]);
        }
    }
    // charging hole in the back wall, in front of the charger's USB-C socket
    if (bat) translate([outer.x - wall - 1, mod_y0 + charger.y / 2, floor_t + pb_lift + usbc_z])
      rotate([0, 90, 0]) linear_extrude(wall + 2) offset(2.5) offset(-2.5) square([usbc_hole.y, usbc_hole.x], center = true);
    // pockets the clip hooks snap into (one in each long wall)
    for (side = [0, 1]) clip_side(side)
      translate([-(clip_w + 1) / 2, -1, box_h - clip_catch - 3.5]) cube([clip_w + 1, 1 + clip_hook + 0.4, 3.7]);
  }
  // stop at the front of the power parts
  translate([wall + sensor_zone, wall + 8, floor_t]) cube([rib, inner.y - 16, 6 + pb_lift]);
  if (bat) {
    // posts the breadboard rests on, above the cell and the modules (wires pass between them)
    for (x = [pb_x0, pb_x0 + bay_len / 2 - 2.5, pb_x0 + bay_len - 5], y = [wall + 2, wall + inner.y - 4.5])
      translate([x, y, floor_t - 0.01]) cube([5, 2.5, deck_z - floor_t + 0.01]);
    // supports under the charger and the booster, level with the cell holder
    for (m = [[charger_x0, charger.x], [booster_x0, booster.x]], y = [mod_y0 + 1, mod_y0 + charger.y - 3])
      translate([m[0], y, floor_t - 0.01]) cube([m[1], 2, pb_lift + 0.01]);
  } else {
    // two short posts behind the power bank (the USB plug goes between them)
    for (y = [wall, outer.y - wall - 8])
      translate([pb_x0 + powerbank.x + 1, y, floor_t]) cube([rib, 8, 6 + pb_lift]);
  }
  if (tripod_mount) tripod_block();
  // dovetail rail for the sun roof, on the front face above the sensor
  translate([0, outer.y / 2, rail_z]) linear_extrude(box_h - rail_z) dovetail(0);
}

// Dovetail profile in the x-y plane: narrow side at x = 0 (the wall), wide side at x = -depth.
module dovetail(c) {
  polygon([[0.01, -rail.x / 2 - c], [0.01, rail.x / 2 + c],
           [-rail.z - c, rail.y / 2 + c], [-rail.z - c, -rail.y / 2 - c]]);
}

module tripod_block() {   // nut block + two rails the power bank / cell holder rests on (holes are cut in box())
  top = floor_t + tripod_block;
  translate([mount.x, mount.y, 0]) cylinder(d = tripod_nut_af / cos(30) + 6, h = top);
  if (bat) for (y = [cell_y0 + 1, cell_y0 + cell_holder.y - 4])
    translate([pb_x0, y, 0]) cube([cell_holder.x, 3, top]);
  else for (y = [pb_y0 + 10, pb_y0 + powerbank.y - 13])
    translate([pb_x0 - 1, y, 0]) cube([powerbank.x + 1, 3, top]);
}

/* ------------------------------ clips ----------------------------- */
// Local frame of a clip: x along the wall (0 = middle), y = 0 is the box's outer wall
// face, +y points into the box. side 0 = front long wall, side 1 = back long wall.
module clip_side(side) {
  if (side == 0) translate([outer.x / 2, 0, 0]) children();
  else translate([outer.x / 2, outer.y, 0]) mirror([0, 1, 0]) children();
}

// One clip arm, hanging from the lid. z = 0 is the lid underside.
module clip_arm() {
  y0 = -clip_gap - clip_t;          // outside face of the arm
  rotate([90, 0, 90]) translate([0, 0, -clip_w / 2]) linear_extrude(clip_w)
    polygon([                       // (y, z) profile
      [y0, lid_t], [0.01, lid_t], [0.01, 0],                     // bridge to the lid plate
      [-clip_gap, 0],
      [-clip_gap, -clip_catch],                                   // inner face down to the hook
      [clip_hook, -clip_catch],                                   // flat catch face
      [clip_hook, -clip_catch - 0.6],
      [-clip_gap, -clip_catch - 0.6 - (clip_hook + clip_gap) * 1.5], // lead-in slope
      [-clip_gap, -clip_len],
      [y0 - 4, -clip_len],                                        // finger tab (45°, prints without support)
      [y0, -clip_len + 4],
    ]);
}

/* ------------------------------ lid ------------------------------- */
// Modelled in place: underside at z = 0, top at z = lid_t, lip hangs below.

module lid() {
  cy = outer.y / 2;
  difference() {
    union() {
      rrect(outer, corner_r, lid_t);
      for (side = [0, 1]) clip_side(side) clip_arm();
      // lip
      translate([0, 0, -lip_h]) difference() {
        translate([wall + clear, wall + clear]) rrect(inner - [2, 2] * clear, corner_r - wall - clear, lip_h);
        translate([wall + clear + 1.6, wall + clear + 1.6]) rrect(inner - [2, 2] * (clear + 1.6), 1, lip_h + 1);
      }
      // frame that holds the display from below
      translate([display_x, cy, -6]) linear_extrude(6)
        square(display_body + [0.3, 0.3] + [2.4, 2.4], center = true);
    }
    // display: window + pocket
    if (display == "open")
      translate([display_x, cy, -1]) linear_extrude(lid_t + 2) square(display_window, center = true);
    else   // knock-out: groove along the window outline, thin skin left on the top face
      translate([display_x, cy, -1]) linear_extrude(lid_t + 1 - display_skin) difference() {
        square(display_window, center = true);
        square(display_window - [1.6, 1.6], center = true);
      }
    translate([display_x, cy, -7]) linear_extrude(7 + lid_t - 0.8) square(display_body + [0.3, 0.3], center = true);
    // knob
    translate([encoder_x, cy, -1]) cylinder(d = encoder_hole, h = lid_t + 2);
    // buzzer sound holes
    translate([buzzer_x, cy, -1]) {
      cylinder(d = 2.2, h = lid_t + 2);
      for (a = [0 : 60 : 300]) rotate(a) translate([4.5, 0, 0]) cylinder(d = 2.2, h = lid_t + 2);
    }
    // label (engraved)
    translate([0, 0, lid_t - 0.6]) linear_extrude(1)
      translate([encoder_x, cy - 15]) text("-  SEC  +", size = 4, halign = "center", valign = "center",
                                           font = "Liberation Sans:style=Bold");
  }
}

/* ------------------------------ roof ------------------------------ */
// Modelled in place (x = 0 is the front face of the box). Printed roof-down.

roof_top  = box_h + lid_t;                // flush with the top of the lid
plate_t   = rail.z + 2.5;                 // back plate, holds the dovetail slot
plate_z0  = rail_z - 1;

module roof() {
  w = outer.y;
  difference() {
    union() {
      // back plate against the wall
      translate([-plate_t, 0, plate_z0]) cube([plate_t, w, roof_top - plate_z0]);
      // roof
      translate([-roof_len, 0, roof_top - roof_t]) cube([roof_len, w, roof_t]);
      // side cheeks: triangles from the roof tip down to the wall
      for (y = [0, w - roof_t]) translate([0, y + roof_t, 0]) rotate([90, 0, 0])
        linear_extrude(roof_t) polygon([[0, roof_top], [-roof_len, roof_top], [0, roof_top - roof_cheek]]);
    }
    // dovetail slot: open at the bottom, closed at the top (rests on the rail's top end)
    translate([0, w / 2, plate_z0 - 1]) linear_extrude(box_h - plate_z0 + 1) dovetail(rail_clear);
  }
}

/* ------------------------- dummy parts ---------------------------- */

module d_powerbank() {
  translate([pb_x0, pb_y0, floor_t + pb_lift]) cube(powerbank);
}
module d_cell()    { translate([pb_x0, cell_y0, floor_t + pb_lift]) cube(cell_holder); }
module d_charger() { translate([charger_x0, mod_y0, floor_t + pb_lift]) cube(charger); }
module d_booster() { translate([booster_x0, mod_y0, floor_t + pb_lift]) cube(booster); }
module d_power() {   // whatever powers the box, plus the room its cables need
  if (bat) { d_cell(); d_charger(); d_booster(); }
  else { d_powerbank(); d_cable(); }
}
module d_nut() {   // 1/4"-20 nut + the tripod screw (6 mm long) coming up through the floor
  if (tripod_mount) translate([mount.x, mount.y, 0]) {
    translate([0, 0, floor_t + tripod_block - tripod_nut_h]) cylinder(d = 11.1 / cos(30), h = 5.6, $fn = 6);
    translate([0, 0, -0.01]) cylinder(d = 6.3, h = 6);
  }
}
module d_breadboard() {   // breadboard + ESP32 + wires, on top of the power bank / on the posts
  if (bat) translate([pb_x0, wall + (inner.y - breadboard.y) / 2, deck_z]) cube(breadboard);
  else translate([pb_x0 + (powerbank.x - breadboard.x) / 2, wall + (inner.y - breadboard.y) / 2, floor_t + pb_lift + powerbank.z])
    cube(breadboard);
}
module d_cable() {   // USB plug + cable bend behind the power bank
  translate([pb_x0 + powerbank.x, outer.y / 2 - 10, floor_t + pb_lift])
    cube([cable_zone + 1, 20, powerbank.z + breadboard.z]);
}
module d_sensor() {
  translate([-33.5, outer.y / 2, sensor_z]) rotate([0, 90, 0]) cylinder(d = 18, h = 66);
  translate([wall + 0.01, outer.y / 2, sensor_z]) rotate([0, 90, 0]) cylinder(d = 31, h = 5, $fn = 6);  // inner nut
}
module d_display() { translate([display_x, outer.y / 2, box_h - 8 + lid_t - 0.8]) linear_extrude(8) square(display_body, center = true); }
module d_encoder() {
  translate([encoder_x - 13, outer.y / 2 - 9.5, box_h - 13]) cube([27, 19, 1.6]);   // PCB
  translate([encoder_x - 6.25, outer.y / 2 - 6.25, box_h - 11.4]) cube([12.5, 12.5, 11.4]);
}
module d_buzzer() { translate([buzzer_x - 11, outer.y / 2 - 6.5, box_h - 12]) cube([22, 13, 12]); }
module d_switch() {   // KCD11 body + soldered terminals behind the panel (only when fitted)
  if (switch != "none") translate([switch_x - 9, wall + 0.01, switch_z - 6.25]) cube([18, 18, 12.5]);
}

module dummies() {
  d_power(); d_breadboard(); d_sensor(); d_display(); d_encoder(); d_buzzer(); d_nut(); d_switch();
}
module lid_in_place() { translate([0, 0, box_h]) lid(); }
module roof_in_place() { roof(); }

/* ------------------------------ output ---------------------------- */

if (part == "box") box();
else if (part == "lid") translate([0, outer.y, lid_t]) rotate([180, 0, 0]) lid();   // print top-down
else if (part == "roof") translate([0, 0, roof_top]) rotate([180, 0, 0]) roof();   // print roof-down
else if (part == "assembly") {
  color("#2f7de1") box();
  color("#f2f2f2", 0.55) lid_in_place();
  color("#2f7de1") roof_in_place();
  color("#888888") dummies();
}
else if (part == "open") {   // lid lifted off, to see inside
  color("#2f7de1") box();
  color("#f2f2f2") translate([0, 0, 45]) lid_in_place();
  color("#2f7de1") roof_in_place();
  color("#888888") dummies();
}
else if (part == "bay") {   // the power parts on the floor, breadboard and lid left out
  color("#2f7de1") box();
  color("#888888") { d_power(); d_sensor(); d_nut(); d_switch(); }
}
// collision checks: each of these must render EMPTY
// (parts that rest on each other are moved 0.01 mm apart, so touching faces don't count)
else if (part == "check_box")    intersection() { box(); union() {
                                   translate([0, 0, 0.01]) dummies();
                                   translate([0, 0, 0.01]) lid_in_place();
                                   translate([-0.01, 0, 0.01]) roof_in_place(); } }
else if (part == "check_lid")    intersection() { lid_in_place(); union() { d_power(); d_breadboard(); d_sensor(); } }
else if (part == "check_inside") intersection() { union() { d_display(); d_encoder(); d_buzzer(); d_switch(); } union() { d_power(); d_breadboard(); d_sensor(); } }
// 18650: the cell, charger and booster must not touch each other or the breadboard
else if (part == "check_power")  if (bat) union() {
                                   intersection() { d_cell(); union() { d_charger(); d_booster(); d_breadboard(); } }
                                   intersection() { d_charger(); union() { d_booster(); d_breadboard(); } }
                                   intersection() { d_booster(); d_breadboard(); } }

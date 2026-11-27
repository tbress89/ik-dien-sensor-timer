# Case

A 3D-printable case for the shot timer. It's parametric: change a few numbers in
[`case.scad`](case.scad) and export new STL files.

![Assembled](preview/assembly.png)
![Opened, with grey dummy parts](preview/open.png)
![Bottom: tripod thread in the middle](preview/bottom.png)

## Parts

| File | What | Print orientation |
|---|---|---|
| [`stl/box.stl`](stl/box.stl) | Bottom shell: sensor hole, clip pockets, tripod nut pocket, switch placeholder, drain holes | as exported (opening up) |
| [`stl/lid.stl`](stl/lid.stl) | Lid with 2 snap clips: display window (knock-out), knob hole, buzzer holes, "- SEC +" label | as exported (**top face down**, clips pointing up) |
| [`stl/roof.stl`](stl/roof.stl) | Sun roof above the sensor, slides onto the rail on the front wall | as exported (**roof face down**) |

**No supports needed** for any part.

Outside size: **202 × 77 × 81 mm**.
That needs a print bed of at least 210 mm (most printers have 220 mm or more).

## Before you print: measure your parts

The box is sized around what goes inside. The defaults are measured from the prototype:

```
powerbank   = [100, 64, 15];   // length, width, height
breadboard  = [80, 50, 40];    // length, width, height incl. the tallest thing on it
cable_zone  = 50;              // USB plug + cable bend behind the power bank
```

Different parts? Put your numbers in the first lines of `case.scad` and export again.
The box grows or shrinks with them.

The power bank's USB port faces the **back** of the box (away from the sensor). The cable
comes out there, bends up and goes into the ESP32. Two short posts keep the power bank in
place and leave the middle free for the plug. With a 180° U-shaped USB-C adapter instead
of a cable bend, you can set `cable_zone` to about 20 and the box gets 3 cm shorter.

## Print settings

- **Material: PETG or ASA.** PLA goes soft in a car or in summer sun.
- Layer height 0.2 mm, 3 walls, 20 % infill.

## Also needed

| Item | For |
|---|---|
| 1× **1/4"-20 hex nut** (UNC, 7/16" / 11 mm across flats) | tripod thread; hardware or photo shop, often sold as "1/4 inch statiefmoer" |
| Hot glue | display, knob and buzzer under the lid |
| Velcro strip | power bank to the floor, breadboard on top of the power bank |

## Putting it together

1. **Sensor:** screw one nut onto the sensor, push it through the front hole from the
   inside, and tighten the second nut on the outside. The sensor's LED and sensitivity
   screw stay inside the box.
   **Sun roof:** slide it down onto the dovetail rail above the sensor until it stops.
   It sits flush with the lid and sticks out 5 cm over the sensor, with a side cheek on
   each side. Pull it up to take it off for transport.
2. **Tripod nut:** drop the 1/4" nut into the hexagon pocket in the middle of the floor.
3. **Power bank** on the two rails and the nut block, behind the ridge, with velcro. It
   covers the nut so the nut can't fall out. The ridge keeps it out of the sensor's space.
4. **Breadboard** on top of the power bank, with velcro.
5. **Lid, from below:**
   - **Display:** first open the window (see *Display window* below). Then push the
     display into the frame until it sits behind the window. Mount it so the
     digit reads the same way as the text on the lid. A drop of hot glue holds it.
   - **Knob:** push the shaft up through the hole and hot-glue the encoder board in place
     (this model has no thread for a nut).
   - **Buzzer:** glue it under the small hole pattern.
6. **Lid on:** press it down until both clips click.

## On a tripod

The bottom has a standard **1/4" camera thread** in the middle, so any phone tripod,
camera tripod or selfie stick fits. Take the phone clamp off the tripod and screw the
box on in its place.

The tripod screw comes up through the floor into the nut and pulls it down, so the
nut can't spin or come loose. Screws up to about 7.5 mm long fit (most are 5–6 mm);
a longer one would push against the power bank.

Turn the tripod head so the sensor points across the path the players dribble along.
Keep the tripod low: the sensor has to see the ball, so aim for **10–15 cm** above the
grass (the middle of a size-5 ball is about 11 cm up).

Don't need it? Set `tripod_mount = false`; the power bank then sits on the floor again.

## Opening the lid

No tools needed. Pull the **finger tabs** at the bottom of both clips (the middle of
each long side) outward and lift the lid.

Too stiff or too loose? Change `clip_t` (arm thickness, default 1.8 mm) or `clip_hook`
(how far the hook grips, default 1.2 mm) and print the lid again.

The front of the box (sensor side) faces the path the players dribble along. The sensor
sits 45 mm above the ground; change `sensor_z` if you want it higher.

## Display window: sealed until you need it

The display window is printed **closed**, like the switch placeholder: from the top the lid
is smooth, and from below a groove inside the display frame outlines the 10.6 × 17 mm
window, leaving only 0.4 mm (two layers) of plastic.

To open it, cut along the groove from below with a hobby knife and push the piece out.
Clean the edges with the knife.

Set `display = "open"` in `case.scad` to print the window already cut through.

## On/off switch: ready for later

The box comes with a **sealed placeholder** for a KCD11 mini rocker switch (hole
19 × 13 mm, the common small size). It sits in the long side wall, next to the sensor, at
the same height as the sensor. There's free space behind it there, and it's out of the
ball's way.

From the outside the wall looks closed. From the inside you see a thinner panel with the
switch hole outlined by a groove. Until you add a switch, the box stays watertight.

**Adding the switch later:**

1. Lid off. Cut along the groove from the inside with a hobby knife; only 0.6 mm is
   left there. Clean the edges with the knife or a small file.
2. Push the switch in from the outside until it clicks. The wall is thinned to 2 mm
   around the hole because these switches' clips grip thin panels. Loose? Add a drop of glue.
3. Wire it into the **5V line** between the power bank and the ESP32. Cut the plus wire
   (usually red) of a USB cable and solder its two ends to the switch's two pins, then insulate them with
   heat-shrink tubing. Then route the cable from the power bank to the switch (in the
   sensor zone) and on to the ESP32.

`switch` in `case.scad` takes `"knockout"` (default), `"open"` (hole already cut through,
if you know you'll fit the switch right away) or `"none"`.

## Editing and exporting

Open `case.scad` in [OpenSCAD](https://openscad.org) (free). The preview shows the
assembled case with grey dummy parts. To export:

```bash
openscad -D 'part="box"'  -o stl/box.stl  case.scad
openscad -D 'part="lid"'  -o stl/lid.stl  case.scad
openscad -D 'part="roof"' -o stl/roof.stl case.scad
```

### Checking that everything fits

After changing sizes, these three must each say **"Current top level object is empty"**
(nothing overlaps):

```bash
openscad -D 'part="check_box"'    -o /tmp/check.stl case.scad
openscad -D 'part="check_lid"'    -o /tmp/check.stl case.scad
openscad -D 'part="check_inside"' -o /tmp/check.stl case.scad
```

The dummy parts use typical sizes (sensor, M18 nut, breadboard, encoder board, buzzer
module). If yours are bigger, adjust the `d_…` modules at the bottom of the file.

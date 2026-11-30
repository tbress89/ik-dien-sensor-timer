# Battery box: an 18650 cell instead of a power bank

A power bank always gives a steady 5 V until it suddenly switches off, so the box can't tell
how full it is. With a loose 18650 cell, a small charger board and a 5 V booster, the box
measures the cell itself and the phone shows the charge in the header (for example **🔋 64%**),
on the Device card (**64 % · 3.91 V**), and warns below 15 %.

The box also gets smaller: **130 × 60 × 86 mm** instead of 202 × 77 × 81 mm (see
[`case/`](../case/README.md), `power = "18650"`), with a USB-C charging hole in the back wall.

## Parts

Look for these at Tinytronics or Otronic (search terms in *italics*). Each is a few euros.

| Part | What to look for | Why |
|---|---|---|
| 18650 Li-ion cell, ~3000 mAh | *18650 3000mAh*, a known brand (Samsung, LG, Sony/Murata, Molicel). Flat top or button top, both fit | The battery |
| 1 × 18650 holder with wires | *18650 batterijhouder 1x* | Holds the cell (about 78 × 21 × 19 mm) |
| TP4056 charger **with protection**, USB-C | *TP4056 USB-C* with 6 pads: IN+/IN−, B+/B−, **OUT+/OUT−** | Charges the cell and switches it off when empty, overloaded or shorted |
| MT3608 boost module | *MT3608 step-up* | Turns 3.0–4.2 V into a steady 5 V for the ESP32 and the sensor |
| KCD11 mini rocker switch | *KCD11* (19 × 13 mm hole) | On/off. The case has the hole for it |
| 2 × 100 kΩ resistor | 1 % if you can choose | Halve the cell voltage for the ESP32 pin |
| 1 × 100 nF capacitor | ceramic, "104" | Steadies the measurement |
| *(optional)* USB-C dust plug | *USB-C stofkap siliconen* | Keeps rain out of the charging hole |

Take the TP4056 board with the 6 pads: the cheaper 4-pad one has **no protection**.

## Wiring

```
                 TP4056 (USB-C)                        MT3608
18650 (+) ──── B+          OUT+ ──── switch ──┬──── VIN+        VOUT+ ──── 5V  (ESP32 5V pin,
18650 (−) ──── B−          OUT− ──────────────┼──── VIN−        VOUT− ──── GND  sensor brown/blue,
                                              │                                  buzzer + / −)
                                              │
                                    100 kΩ ───┴───┬─── GPIO 0  (ESP32)
                                                  │
                                    100 kΩ ───────┼─── GND
                                    100 nF ───────┘
```

- **The switch** sits between OUT+ and the booster, so it switches off the booster and the
  measuring resistors too: nothing drains the cell while the box is off.
- **The measuring resistors** go from the switched OUT+ to GPIO 0, and from GPIO 0 to GND,
  with the 100 nF capacitor next to the lower one. The pin then sees at most 2.1 V.
- **GPIO 0 used to drive display segment *a*.** That's the only change to the existing wiring:
  on a battery box with a display, segment *a* moves to **GPIO 8** (the onboard LED's pin).
  Without a display, nothing else changes.
- The 5 V side is wired exactly like the power bank's USB cable was: 5 V and GND to the
  breadboard rails.

## Set the booster to 5 V *before* connecting the ESP32

**Important:** an MT3608 often comes set to 12 V or more, and that destroys the ESP32 and the
sensor.

1. Connect only the cell, the charger, the switch and the booster. Nothing on VOUT yet.
2. Switch on and measure VOUT+ to VOUT− with a multimeter.
3. Turn the small brass screw on the booster until it reads **5.1 V**. Usually that's many
   turns **counter-clockwise**.
4. Switch off. Only now connect VOUT to the breadboard.

## Uploading the firmware

Build with `HAS_BATTERY=1`. Without a display also add `HAS_DISPLAY=0`, so the onboard LED
shows the state and the box skips the display self-test:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc --build-property "compiler.cpp.extra_flags=-DBOX_NUMBER=3 -DHAS_BATTERY=1 -DHAS_DISPLAY=0" football_timer
```

**Switch the box off before you plug a USB cable into the ESP32**, so the booster and the
computer don't both feed the 5 V line.

## Using it

- **Charging:** plug a USB-C cable into the hole in the back wall. The charger's LED is red
  while charging and turns blue or green when full (depending on the board). An empty cell
  takes about 3–4 hours. Charge with the box **switched off**: it's faster, and the charger
  knows when the cell is full.
- **Charge indoors.** A Li-ion cell may be used in the cold (it then holds a bit less), but it
  must **not be charged below 0 °C**.
- **How long it lasts:** the box uses about 0.85 W from the cell, so a 3000 mAh cell lasts
  about **13 hours**. A 2-hour training uses about 15 %.
- **The percentage** comes from the cell voltage. It moves slowly in the middle (the voltage
  is almost flat between 40 and 70 %) and drops faster near the end. While the cable is
  plugged in, the voltage is higher than the real charge, so the percentage reads too high
  until you unplug.
- **Empty:** below 15 % the phone warns once. If you keep going, the charger's protection
  switches the box off before the cell is damaged.

## Check before closing the lid

1. Booster set to 5.1 V (see above).
2. Switch on: the ESP32 starts and the phone page shows a battery percentage.
3. Measure the cell with the multimeter and compare with **Settings → Device → Battery**.
   More than 0.05 V off? Change `BATTERY_DIVIDER` in `config.h` slightly (2.0 = exactly
   half) and upload again.
4. Plug in the charging cable: the charger's LED lights up.
5. Switch off: everything goes dark.

## Safety

- Use a branded cell from a shop, not one taken out of an old laptop battery.
- Don't leave the box in a hot car, and don't charge a cell that's dented, swollen or warm.
- Insulate every soldered joint with heat-shrink tubing. A short circuit on the cell gets very
  hot, very fast.

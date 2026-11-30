# Football Timer

Three modes, picked on the phone page:

- **Shot clock:** a player dribbles past the sensor → a countdown starts → score before it hits zero.
- **Gate:** the sensor is both the start and the finish line. The first pass
  starts the clock, the next pass stops it. For a run around a cone and back, a dribble
  course, a sprint there and back.
- **Two boxes:** one box is the start line, a second box is the finish line. For sprints
  (10, 20, 30 m) and one-way courses. The boxes talk to each other by radio.

- **On the box:** a 1-digit display shows the seconds, a knob sets them, a buzzer beeps.
- **On the phone (optional):** live countdown, settings and a loud horn.
- **Case:** a 3D-printable case is in [`../case`](../case/README.md).

---

## Parts

| Part | Where |
|---|---|
| ESP32-C3 Super Mini | Otronic |
| E18-D80NK infrared sensor | Otronic |
| Active buzzer module | Otronic |
| 7-segment display, 1 digit, common anode, 0.56" | Otronic |
| Rotary encoder HW-040 | Otronic |
| **7× 220 Ω resistor** (display) | Otronic "10x weerstand 220 Ohm" |
| 3× 10 kΩ resistor (sensor divider) | Otronic "10x weerstand 10K Ohm" |
| Breadboard + jumper wires | Otronic |
| USB power bank + USB-C cable | any store (or an 18650 cell with charger, see [BATTERY.md](BATTERY.md)) |

---

## Wiring

> ⚠️ Everything that connects to an ESP32 pin must stay at **3.3 V or less**.
> Only the sensor gets 5 V, and its signal goes through the divider.

### Power

These rows are for a box on a USB power bank. On a **battery box** (18650 cell), the booster's
5 V output takes the place of the USB cable: see [BATTERY.md](BATTERY.md).

| From | To |
|---|---|
| ESP32 **5V** | sensor brown wire |
| ESP32 **3V3** | display common pins (both), encoder **+**, buzzer **VCC** |
| ESP32 **GND** | sensor blue wire, encoder **GND**, buzzer **GND**, bottom of the divider |

### Sensor (E18-D80NK) — via the voltage divider

```
sensor black wire ──[10k]──┬── GPIO 3
                           │
                         [10k]
                           │
                         [10k]
                           │
                          GND
```

### Buzzer

| Buzzer pin | ESP32 |
|---|---|
| S / I/O / signal | GPIO 4 |
| VCC (if it has one) | 3V3 |
| GND / – | GND |

### Rotary encoder (HW-040)

| Encoder pin | ESP32 |
|---|---|
| CLK | GPIO 10 |
| DT | GPIO 2 |
| SW | GPIO 9 |
| + | **3V3** (not 5V!) |
| GND | GND |

GPIO 9 is also the board's BOOT button. That's fine, just **don't hold the knob pressed while you plug in the power**, or the board starts in programming mode.

### 7-segment display (common anode)

Each segment gets its own **220 Ω resistor** between the display pin and the ESP32 pin.

```
     a
   f   b          display pins (seen from the front, dot bottom right)
     g
   e   c          top row:     10  9  8  7  6
     d                          g  f COM a  b
                  bottom row:   1  2  3  4  5
                                e  d COM c  dp
```

| Segment | Display pin | ESP32 (via 220 Ω) |
|---|---|---|
| a | 7 | GPIO 0 |
| b | 6 | GPIO 1 |
| c | 4 | GPIO 5 |
| d | 2 | GPIO 6 |
| e | 1 | GPIO 7 |
| f | 9 | GPIO 20 |
| g | 10 | GPIO 21 |
| COM (pin 3 **and** 8) | | 3V3 (no resistor) |
| dp | 5 | not connected |

**Not sure of the display's pinout?** Connect COM to 3V3 and touch each other pin to GND through a 220 Ω resistor. Note which segment lights up.

When the board starts, it lights **a, b, c, d, e, f, g one by one**, then all of them. If the order is wrong, swap the wires (or the numbers in `PIN_SEG` in the code).

---

## Uploading the code

1. Install the **Arduino IDE** (arduino.cc).
2. *Settings → Additional boards manager URLs:*
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. *Tools → Board → Boards Manager* → install **esp32 by Espressif**.
4. Open `football_timer/football_timer.ino` (keep all the other files in the same folder: the Arduino IDE shows them as tabs).
5. *Tools*:
   - Board: **ESP32C3 Dev Module**
   - USB CDC On Boot: **Enabled**
   - Port: the one that appears when you plug the board in
6. Click **Upload**.

**Upload doesn't start?** Unplug the board, hold the **BOOT** button, plug it in, release BOOT, then upload again.

No extra libraries are needed.

### How the code is organised

One job per file; `football_timer.ino` only starts everything and runs the main loop.

| File | What it does |
|---|---|
| `config.h` | pins, parts and timings: the things you might change |
| `settings` | settings saved in flash (seconds, mode, sounds) |
| `sensor` | the sensor and its interrupt: exactly when the beam broke |
| `timer` | shot clock and gate: ready, start, finish |
| `results` | runs, leaderboard, saving them in flash |
| `link` | two boxes: the radio link and clock sync |
| `knob`, `buzzer`, `display` | the parts on the box |
| `web` | the box's Wi-Fi and the phone page |
| `diag` | restart count and loop timing for the Device card |
| `page.h` | the phone page |

### Changed the phone page?

The page lives in `page.h`, but the box sends a compressed copy, `page_gz.h` (12 KB instead
of 40 KB, so the box is busy for a shorter time when a phone opens the page). After editing
`page.h`, run this once from the repository folder:

```bash
python3 tools/make_page.py
```

If you forget, the upload stops with *page.h changed: run python3 tools/make_page.py*.
(It checks the length of the page, so an edit that keeps the exact same length slips through.)

### Automatic tests

The timing logic (sensor, gate, shot clock, results, the two-box clock sync) can be tested
on the Mac without a box: the tests compile the real code with a fake clock, fake pins and a
fake radio, and play out situations like *"the beam breaks at 0 s, the box is busy for 200 ms,
the player passes in 6 ms"*. Run them from the repository folder:

```bash
test/run_tests.sh
```

It prints `ok` or `FAIL` per test and ends with e.g. `29 tests, 94 checks, 0 failed`. Run it
after every change to the firmware; it takes a few seconds. The tests are in
[`test/test_timing.cpp`](../test/test_timing.cpp), the fake hardware in `test/fakes/`.
They don't replace the pitch: range, sunlight, sound and Wi-Fi still need the real boxes.

### Settings in `config.h`

Pins, parts and timings are all in [`config.h`](config.h).

| Setting | When to change it |
|---|---|
| `BUZZER_ACTIVE_HIGH` | `true` for the Otronic buzzer. If it beeps all the time and goes quiet when it should beep, set `false`. |
| `SENSOR_USE_INTERNAL_PULLUP` | Leave `false` when you use the divider. |
| `ENCODER_REVERSE` | Turning right makes the number go down? Set `true`. |
| `BOX_NUMBER` | Building more than one box? Give each its own number before you upload: box 1 makes the Wi-Fi **FootballTimer**, box 2 **FootballTimer2**, box 3 **FootballTimer3** … The phone page shows the number in its title. |
| `AP_PASS` | The Wi-Fi password (the same for every box). |
| `HAS_BATTERY` | `1` for a box with an 18650 cell ([BATTERY.md](BATTERY.md)): the phone shows its charge. `0` (default) for a power bank. |
| `HAS_DISPLAY` | `0` when no 7-segment display is fitted: the onboard LED shows the state and the start-up is 1.5 s faster. Default `1`. |
| `BATTERY_DIVIDER` | Battery box shows a different voltage than your multimeter? Adjust this a little (2.0 = the resistors halve the voltage exactly). |

With arduino-cli you can also set the number without editing the code:

```
arduino-cli upload ... --build-property "compiler.cpp.extra_flags=-DBOX_NUMBER=2" football_timer
```

---

## Using it

### Choosing the mode

Open the phone page and tap **Shot clock**, **Gate** or **Two boxes** at the top.
The box remembers the mode, also after you turn it off.

### The box — shot clock

| Display | Meaning |
|---|---|
| `5` (steady) | **Ready.** Dribble past the sensor. |
| `-` | Waiting: something is in front of the sensor. Clear it for 1 second. |
| `4, 3, 2, 1` | Counting down. |
| `0` blinking | Time's up. |
| `G` | Goal! The coach tapped **Goal** on the phone. |
| `P` | Standby. The sensor does nothing. |
| digit blinking fast | You're turning the knob to set the seconds. |

| Knob | Does |
|---|---|
| Turn | Set the seconds (1–60). Saved 2 seconds after you stop turning. |
| Press | Standby ↔ ready |
| Hold 1 s | Start the timer by hand (handy for testing) |

After time runs out, the box is ready again by itself after 2.5 seconds, as soon as nothing is in front of the sensor.

**Beeps:** short beep = start, ticks on the last 3 seconds, long beep = time up. A tiny beep means the box is ready.

**Seconds to score: 1 to 60.** Set them on the phone (hold **+** or **−** to go fast) or
with the knob. The 1-digit display can't show more than 9: with a longer time it shows `9`
until fewer than 10 seconds are left, then counts down as usual. The phone always shows the
real time.

**Goal button (coach).** While the countdown runs, the phone shows a big green **⚽ Goal!**
button. Tap it when the ball goes in: the clock stops where it was, the time-up horn
doesn't sound, the box shows `G` and the phone shows how long the player took
("Scored in 3.4 s"). The phone plays a short goal tune (if phone sound is on); the box
stays quiet. After 2.5 s the box is ready for the next player. A tap that arrives after
time already ran out doesn't count.

### The box — gate

| Display | Meaning |
|---|---|
| `0` (steady) | **Ready.** Pass the sensor to start. |
| `-` | Waiting: something is in front of the sensor. Clear it for 1 second. |
| `1, 2, 3 …` | Running: the seconds count up (after 9 it goes on with 0, 1, 2 …). |
| `1`, `2`, pause … | Finished: the time in whole seconds, one digit after the other (here 12 s). The exact time is on the phone. |
| `P` | Standby. |

| Knob | Does |
|---|---|
| Turn | Set the **minimum time** (1–9 s, default 3). For that long after the start, the sensor is ignored, so the player passing through doesn't stop the clock right away. Set it shorter than the fastest possible run. |
| Press | Standby ↔ ready |
| Hold 1 s | Start the clock by hand |

The clock stops when the player breaks the beam again after the minimum time. It also only
stops once the sensor has been clear in between, so a player standing in the beam
doesn't count. After the finish the box shows the time for 4.5 s and is then ready again
by itself. Nobody back after 10 minutes? The run is cancelled.

**Beeps:** short beep = start, double beep = finish.

The phone shows the time to 0.01 s, the last 10 runs and the best time.

**Names and leaderboard.** Under **Next runner** on the phone, type the name of the player
who runs next, or tap a name you used before. The time of the next run is saved under that
name. The name stays for the runs after that, so one player can do several runs in a row.
You can already type the next name while someone is running: the running player keeps their
own name. Leave it empty (✕) for a run that doesn't count.

The **Leaderboard** shows each player's best time, fastest first, with the number of runs
(up to 20 players; "tim" and "Tim" are the same player).

**Saved in the box.** Runs, names and the leaderboard are saved in the box's flash memory,
so they are still there after you turn it off and on again. The box keeps the last 200
runs; after that the oldest ones drop off. **Clear all results** (it asks first) deletes
the list and the leaderboard for good. The name of the next runner is not saved.

**Invalid runs.** Did a player skip the cone, or did someone else walk through the gate?
Tap **Invalid** next to the run under **Last runs**. The run stays in the list, crossed
out, but no longer counts: the leaderboard and the best time are worked out again without
it. Tapping **Undo** counts it again. You can do this for the last 10 runs; the box
remembers the last 200 runs for the leaderboard.

After a firmware update, reload the page on the phone once.

### Two boxes: start and finish

You need two boxes with **different box numbers** (see `BOX_NUMBER`), for example box 1
and box 2. Both must have this firmware.

**Setting up (once; the boxes remember it):**

1. Connect your phone to the box that will be the **finish** (for example
   **FootballTimer2**). Tap **Two boxes**, then **Finish**.
2. Connect your phone to the other box (**FootballTimer**). Tap **Two boxes**, then **Start**.
3. Within a second or two the start box shows **"Finish box 2 connected"**. The phone stays
   on the start box from now on: the clock, names, leaderboard and invalid runs all live there.

**Running:**

- Pass the **start box** → the clock starts. Pass the **finish box** → the clock stops,
  the start box beeps twice and the phone shows the time.
- The **minimum time** works as in Gate mode: a finish earlier than that after the start
  is ignored (someone walking past the finish box). Set it below the fastest run.
- The start box only gets ready when the finish box is connected.

**What the displays show:**

| Start box | Finish box | Meaning |
|---|---|---|
| `0` | `0` | Both ready |
| `-` blinking | `-` blinking | The boxes can't hear each other |
| `-` | `-` | That box's sensor is blocked |
| seconds counting up | `0` | Running |
| the time, digit by digit | `F` | Finish! (`F` = finish sent to the start box) |

**How exact is it?** Each box notes the moment its own beam breaks, to the microsecond.
The boxes compare their clocks three times a second, and the finish box sends the exact
moment of the finish, repeating it until the start box confirms. So radio delays and lost
messages don't change the time: it's exact to about 1 ms.

**Range:** the small antennas and the low radio power (`WIFI_POWER_8_5dBm`, which keeps
these boards stable) give roughly 20–50 m in open space. Check on the field: the start box
page says if the finish box is connected and whether its sensor is clear, which also
helps you aim it. Bodies and the ground block radio, so put the boxes on tripods.

### Standby

Tap **Standby** on the phone (just below the big clock) to keep the box on without
starting runs: the sensor is ignored and the display shows `P`. Tap **Wake up** to get
ready again. Standby during a run stops the run without saving it. A short press on the
knob does the same as the button.

In **two-box mode**, standby on the start box puts the finish box in standby too: it
shows `P` and sends no finishes. Wake up the start box and both are ready again.

Standby isn't saved: after a restart the box is ready again.

### The phone

1. Connect to the Wi-Fi **FootballTimer** (password `goal12345`). A second box is
   **FootballTimer2**, a third **FootballTimer3**, and so on.
   Quicker: scan the **sticker** on the box with the phone camera and tap *Join*
   (see [stickers](../stickers/README.md)).
2. The timer opens by itself, like the sign-in page of hotel Wi-Fi.
   - **iPhone:** it opens in a small window. You can use the timer right there. To use it
     in Safari instead, tap **Cancel**, then **Use Without Internet**, and open
     **http://192.168.4.1**.
   - **Android:** tap the **Sign in to network** notification if the page doesn't open by
     itself. If the phone asks, choose to **stay connected** without internet.
   - Nothing opens? Go to **http://192.168.4.1** in the browser, or **http://timer.local**
     (box 2: **timer2.local**). Any other `http://` address takes you there too.
3. Tap **Start training** (this turns on the phone sound; on iPhone the ringer switch must be on).
4. Pick the mode, change the seconds or options, or tap **Start by hand** to test.

Several phones can be connected at the same time.

**As an app on your home screen:** open the timer in Safari (iPhone: tap **Share** →
**Add to Home Screen**) or Chrome (Android: **⋮** → **Add to Home screen**). It gets the
IK DIEN club icon and opens full screen. Your phone still has to be on the box's Wi-Fi.
Each box gets its own icon: *Timer* for box 1, *Timer 2* for box 2.

---

## Troubleshooting

| Problem | Fix |
|---|---|
| Display shows `-` all the time | The sensor always "sees" something: aim it away from the ground and turn its small screw (sensitivity) back. In the sun, put a short tube over it. On the phone, the pill at the top says *Clear* / *Blocked*. |
| Timer starts by itself | Same as above, or a loose wire on GPIO 3. |
| A player runs past but nothing happens | The sensor sees by reflected infrared light, so its range is much shorter for dark clothes and socks than for the white paper it's rated on (80 cm). Turn its small screw up a bit, aim it at knee height, and let players pass within about 50 cm. Low winter sun shining straight into the sensor can blind it: set the box up with the sun behind or beside it. Also check the box was ready: after each run it shows the result for a few seconds, then waits until the sensor has been clear for 1 s. In gate mode it also ignores a finish during the *Minimum time before finish*. The bottom line on the phone page shows *short passes caught*: passes so quick that only the interrupt saw them. |
| Segments light up wrong | Check the display pinout (see above). |
| Phone loses the Wi-Fi | Stay closer (the SuperMini has a small antenna), or check that the phone didn't switch back to your home Wi-Fi. |
| Power bank switches off by itself | Some power banks do this at low current. Try another one. |

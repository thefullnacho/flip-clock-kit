# Flip Clock

A mechanical flip clock, printed, built and tuned by hand as a gift. Plug it in and it tells the time. No WiFi, no app, no account, no cloud.

- **Mechanism:** [NotKuro's Flip Clock Mechanism](https://makerworld.com/en/models/908946-flip-clock-mechanism) (MakerWorld 908946)
- **Case:** [Tuny's case](https://makerworld.com/en/models/976040#profileId-948911), the **UPDATED SIZE** profile
- **Firmware:** rewritten standalone by Alex de Brantes (this repo). The stock firmware needs Home Assistant; this one needs nothing.

**What you're getting:** a finished clock, already set to the time and run for a full day before it was wrapped. Inside: an ESP32, a 28BYJ-48 stepper on a ULN2003 driver, and a DS3231 clock chip with a coin cell. It comes with a 5V power supply. The time is set with one small button inside the case.

---

## Living with it

### Plug it in

That's it. The coin cell keeps time while it's unplugged, so when power comes back the clock flips forward on its own to catch up. Catching up after a long outage can take several minutes of flipping. Let it finish.

### Setting the time

With the coin cell, you should rarely need to. When you do, take the back off: the button is the one marked **BOOT** on the ESP32 board, beside the USB port. Not the one marked **EN**: that just restarts the clock, which is harmless.

The button acts when you **let go**, depending on how long you held it. The small blue light on the same board blinks as you pass each point, so you know when to let go:

| Hold BOOT | What it does |
|---|---|
| Tap | Clock forward 1 minute |
| 1 second (one blink) | Clock forward 1 hour. Spring forward for daylight saving |
| 5 seconds (three blinks) | Nudge mode, see below |
| 10 seconds (light stays on) | Clock back 1 hour. Fall back for daylight saving: the flaps pause for an hour while the time catches up |

Don't hold BOOT while plugging the clock in: it starts in a programming mode and won't run. Unplug it and plug it back in.

### If the flaps disagree with the clock

Sometimes a flap hangs or a flip gets missed, and the clock knows the right time but the flaps show the wrong one. Hold **BOOT** for 5 seconds (three blinks) and let go: the light stays on, that's nudge mode. Now a tap turns only the flaps forward a minute, and a 1-second hold turns them forward an hour, without changing the time. Tap until the flaps match, then hold for 5 seconds again to leave (or wait a minute and it leaves on its own). Nudge only moves forward, so if the flaps are *ahead*, wait for the real time to catch up instead.

### If a flap hangs

The flaps fall by gravity, and once in a while one sticks halfway, most often just before the hour. A light tap on the case frees it. If it keeps happening, tell me and I'll take a look.

## Tinkering

The firmware is plain Arduino, one file, about 460 lines, no frameworks, no cloud. Open `firmware/flip_clock_kit/flip_clock_kit.ino` and it's all there.

**Flashing** (USB cable that carries data, not just charge):
- PlatformIO, from the repo root: `pio run -t upload`, then `pio device monitor` to watch it boot. The port is auto-detected.
- Arduino IDE: open `firmware/flip_clock_kit/flip_clock_kit.ino`, install **Adafruit RTClib** (it pulls in BusIO), board "ESP32 Dev Module".
- If the upload can't connect, hold the board's **BOOT** button while it says "Connecting...".
- After flashing a new build: set the flaps by hand, then in the serial monitor send `d HHMM` with what they show and `T HHMM` with the real time.

**Things worth knowing before you touch it:**
- The stepper drives the **minute drum** directly. The hour drum advances mechanically once per minute-drum revolution - the firmware only counts minutes.
- `STEPS_PER_FLIP` (default 136.5) is the per-build calibration constant. Every printed mechanism is slightly different: if flips land short or overshoot, tune this number. The fractional accumulator handles non-integer values without drift.
- **Gear alignment matters more than the code.** When assembling, line the gears up so the hour flips exactly on the hour - if the hour gear sits slightly ahead, it'll flip early and the catch won't stop the flap from falling. Get this right mechanically; no firmware fixes it.
- Don't panic if a minute occasionally doesn't flip a flap and the next one flips two: that's print tolerance, not a bug. It averages out.
- Coils de-energize between flips - no heat, no holding current, no buzz.
- The drum position is saved to flash after every flip (NVS is wear-levelled, so this is decades of flash life), so after a power outage the clock fast-forwards from exactly where it stopped.

**Gotchas from the first three builds** (check these on every build):
- **VIN, not VN.** The 5V pin is `VIN`, at the USB end of the header. `VN` (at the far end, next to `VP` and `EN`) is GPIO39, a 3.3V input. 5V on `VN` doesn't power the board and can damage the pin.
- **Never feed 5V into `3V3`.** `3V3` is an *output* that powers the RTC. The jack's 5V goes only to `VIN` and the ULN2003 `+`.
- **Share the ground.** Jack GND goes to the ULN2003 `−` *and* an ESP32 GND, or the control signals do nothing.
- **Motor direction depends on the build.** If the minute flaps get pulled backwards instead of falling forwards, set `MOTOR_REVERSE` at the top of the firmware (build #1 needed `true`). No rewiring needed.
- **Each of the two stepper mounting points needed two washers underneath** (4 per clock) to line the stepper gear up with the drum gear. Misaligned, the teeth jump under load. Check the mesh by hand before powering it: the drum should turn freely with the motor gear disengaged.
- **Unplug before rewiring.** Moving wires live caused brownout reset loops, and an RTC that drops out mid-run used to make the drums chase 00:00 (fixed: the firmware now restores the RTC to the drums' time).
- **The RTC keeps time only with a backup cell fitted.** Without one it forgets the time whenever power drops, and the clock resumes from the drums' last position.
- **Label SDA and SCL before you heat-shrink.** Builds #2 and #3 both had them swapped (matching wire colours, one end sleeved before the other was fitted). Swapped, the serial monitor says "RTC not found" with both lines HIGH and no I2C devices. SDA goes to D21, SCL to D22.
- **Use the 12-hour hour tiles, not the 24-hour set.** Over a 22-hour log, both 24h clocks lost about 10 hours, sticking on the same tiles (17 and 23) and not recovering. The 12h clock stayed within an hour or two and corrected itself. The minute drums held perfectly on all three. The firmware's `DISPLAY_CYCLE` is set to 720 to match: it knows the flaps repeat every 12 hours, so `d HHMM` works with either half of the day and a long outage never spins an extra 12 hours.
- **Breadboard power rails are often split halfway.** Plug power directly into the pin's column when in doubt.
- **The serial monitor (115200) tells you what's wrong:** a missing RTC prints an I2C scan and the SDA/SCL line levels; boot prints the RTC time and drum position. Commands: `p` status, `n`/`N` nudge drums 1/10, `m`/`H` clock +1 min/+1 h, `B` clock back 1 h, `t`/`s` motor test, `d HHMM` record what the flaps show, `T HHMM` set the time.

**Ideas, easiest first:**
1. **Night silence** - skip flips between midnight and 6 AM (the RTC knows the time; the drums just wait).
2. **WiFi + NTP** - add WiFiManager and NTP sync, keep the DS3231 as fallback. The `advanceClock()` function is the seam: point NTP at it.
3. **Chime** - a piezo on a free GPIO, one beep on the hour.
4. **ESPHome / Home Assistant port** - the stock Tuny firmware went this way. You'd regain network time and automations, and lose the gift-friendly simplicity. Your call.

### Point a coding agent at it

If you'd rather describe what you want than write it: this repo is written to be agent-legible. Paste the block below into your coding agent along with your request.

> **Hardware map - flip clock**
> - ESP32 dev board (Arduino framework). I2C: SDA=GPIO21, SCL=GPIO22.
> - DS3231 RTC on I2C (battery-backed). Source of truth for time. RTClib.
> - 28BYJ-48 stepper via ULN2003 driver: IN1=GPIO16, IN2=GPIO17, IN3=GPIO5, IN4=GPIO18. Half-step drive, 8-step sequence, de-energized between moves.
> - The ESP32's BOOT button (GPIO0) is the user interface, acting on release by hold length: tap +1 min, 1 s +1 h, 5 s toggles nudge mode (drums move, RTC doesn't; auto-exits after 60 s idle), 10 s clock back 1 h (flaps wait). Optional external buttons to GND: HOUR=GPIO32, MIN=GPIO33 (both held 2 s = nudge). Logic lives in `handleBootButton()` and `handleButtons()`.
> - Built-in LED on GPIO2 blinks per flip. 5V 2A barrel-jack supply.
> - `firmware/flip_clock_kit/flip_clock_kit.ino` is the entire firmware (~460 lines). `platformio.ini` at the repo root builds and flashes it.
> - Key functions: `flipMinute()` (one drum flip), `advanceClock(n)` (move RTC + drums n minutes), `stepMotor(steps, delayMs)` (raw drive with fractional-step drift correction).
> - Calibration constants at top of file: `MOTOR_REVERSE`, `STEPS_PER_FLIP`, `STEP_DELAY_MS`, `BOOT_STEP_DELAY_MS`, `MAX_BOOT_FLIPS`, `DISPLAY_CYCLE` (720 for 12h hour tiles), `AHEAD_WAIT_MIN`.
> - Assumption: hour drum is mechanically linked to the minute drum. If changing to independent hour drive, that assumption lives in `advanceClock()` and the boot fast-forward in `setup()`.
> - Constraints: keep it working with zero network dependency by default; any WiFi feature must degrade gracefully to the RTC.

---

## Attribution & license

- Flip mechanism by **NotKuro**, case by **Tuny** - printed under MakerWorld's Standard Digital File License for personal, non-commercial gifting, with credit. If you print your own: go boost their models.
- Firmware in this repo by **Alex de Brantes**, MIT licensed. Do what you want with it.
- Built as a Christmas 2026 gift. If you're reading this, it worked.

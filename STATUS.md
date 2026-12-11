# Status

## 2026-12-01

**Changed today**
- Firmware reviewed and fixed before first flash: three drum/RTC drift bugs (hour button, long catch-ups, position saved only every 15 min), RTC power loss now restores the RTC to the drums' time instead of spinning, never flips most of a day when flaps are ahead.
- Added: drum-only nudge mode (hold both buttons 2 s), debounced buttons, `MOTOR_REVERSE` per-build setting (build #1 needs `true`), serial bench commands (`p n N m H t s`, `d HHMM`, `T HHMM`), RTC diagnostics on serial (I2C scan, SDA/SCL levels, boot status).
- `platformio.ini` added; sketch moved to `firmware/flip_clock_kit/`. Flash with `pio run -t upload`.
- README: flashing steps, new-kit setup, "Gotchas from build #1" (VIN not VN, never 5V into 3V3, shared ground, 2 washers under each stepper mount, motor direction, RTC backup cell, split breadboard rails).
- Build #1 ran on real time: minute flips land on the minute, hour drive and middle-clip release work at :00.

**In flight**
- Build #1 has flap stickiness: the :50 to :59 minute flaps hang in pairs (drag on the middle clip) and the hour flap needed a tap after release. Fix is mechanical: light sanding of contact points, then dry PTFE lube.
- ESP32 is parked in its bootloader with the saved flap position erased, so the next power-up makes zero catch-up flips (first boot assumes flaps show the RTC time).
- Kits 2 and 3 are printing.
- Undecided: ship as DIY or pre-assemble and tune each mechanism. Plan either way: every kit runs a full day before it is gifted.

**Next concrete action**
- After sanding and lube on build #1: power up, set the flaps by hand, then over serial send `d HHMM` (what the flaps show) and `T HHMM` (real time). Start the 24-hour run and watch :50 to :00 and the hour drop.

**[non-production]**
- [ ] Sand flap contact points and apply dry PTFE lube on build #1 (when the spray arrives)
- [ ] Print 4 stepper-mount washers (or 2 double-thickness spacers) per kit for kits 2 and 3
- [ ] Wire the H+ (GPIO32) and M+ (GPIO33) buttons to GND on build #1
- [ ] Move the ESP32 VIN wire back onto the jack's 5V for standalone running
- [ ] Inspect build #1's minute-drum catch and flap edges for damage from the backward flips
- [ ] Check the RTC has a backup cell fitted (and, on a ZS-042 with a CR2032, remove the charging resistor)
- [ ] Run build #1 for 24 hours and watch the :50 to :00 flips and hour drops
- [ ] Time build #2, then decide DIY vs pre-assembled

## 2026-12-03

**Changed today**
- Decided: all three clocks are given fully assembled, not as DIY kits. The user assembles, tunes, flashes and burns in each one.
- Builds #2 and #3 assembled, flashed and set to real time. Both turn the same way as build #1 (`MOTOR_REVERSE = true`), so the firmware is identical across all three.
- Both new builds had SDA/SCL swapped on the RTC; README gotcha added. All three RTCs have coin cells fitted.
- Build #2 passed 14:00 and 15:00 during its catch-up with clean hour drops.

**In flight**
- Builds #2 and #3 running from 15:2x / 15:37 on 2026-12-03 (burn-in started).
- README still describes a DIY kit; needs rewording for an assembled gift.

**Next concrete action**
- Watch all three through a full day, especially :50 to :00 and the hour drops.

**[non-production]**
- [ ] Watch builds #2 and #3 through 24 hours (:50 to :00 flips and hour drops)
- [ ] Check the RTC boards for a charging resistor with a non-rechargeable CR2032 fitted (ZS-042), on all three
- [ ] Note which minutes hang on each clock (same minutes every hour = specific flaps to sand; random = general friction)
- [ ] When the PTFE spray arrives (Sat/Sun): apply, then compare against the notes
- [ ] If hours still drift after spray: mark one hour-drum hole at :00, count holes moved by the next :00 (should be 48 / number of hour flaps; double means 12h gearing with 24h tiles)

## 2026-12-04

**Changed today**
- First drift log, about 22 hours (2026-12-03 20:02 to 2026-12-04 18:38, hand-logged by the user).
- Minute drums: no drift on any clock. Each one held a constant offset all day (clock 1 about 16 behind, clock 2 within 1, clock 3 about 7 ahead). Firmware, motor and gears keep time; the offsets come from setup and hand adjustments.
- Hour drums: clock 3 (12h tiles) stayed 0 to 2 hours off and corrected itself (12 to 3 in one hour). Clocks 1 and 2 (24h tiles) each lost about 10 hours and did not recover, sticking on the same tiles on both clocks (17 and 23; also 00 on clock 1, 01 on clock 2). Clock 1 then ran 7 hours clean.

**Next concrete action**
- Spray all three this weekend; resync the minute offsets; log another day. If the 24h clocks still lose hours, swap them to 12h tiles.

**[non-production]**
- [ ] Print 12h hour tiles for clocks 1 and 2 (decided 2026-12-04: all three clocks use 12h tiles)
- [ ] After the spray: resync the minutes (clock 1 nudge forward ~16, clock 3 `d`/`T` over USB) and log another day, hours and minutes separately

## 2026-12-06

**Changed today**
- The ESP32's BOOT button now sets the time (tap +1 min, hold 1 s +1 h, 5 s nudge mode, 10 s clock back 1 h). The H+/M+ switches and their wiring are no longer needed. README and pin card updated.
- `DISPLAY_CYCLE = 720` for the 12h hour tiles. Power-up always catches up forward, at most 12 hours of flips (about 7 minutes), however long the clock was unplugged. Simulated outages of 11 to 83 hours all land on time.

**In flight**
- None of the three clocks has the new firmware yet. Flash each one at final assembly, then set the time.
- Two clocks ship to Arkansas (unplugged for days, Central time). The third goes across the street and can stay running until it's wrapped.

**[non-production]**
- [ ] Flash all three at assembly; set the two Arkansas clocks to Central time (one hour behind) before packing
- [ ] Reprint the pin card (now shows the BOOT button) before laminating
- [ ] Print the companion cards
- [ ] Clock 3: nudge +1 h +1 min to Eastern

**Timeline (set 2026-12-06)**
- Mon 2026-12-07, delivery 16:00 to 18:00: spray, assemble, flash all three, check the BOOT button by hand, `d`/`T` each clock, start the ~24-hour log that evening.
- During the log: unplug one clock for a few hours and plug it back in, to prove the power-up catch-up on real hardware (simulated only so far).
- Update 2026-12-07 evening: spray tested on a spare hour drum (no haze or softening after 10 min, audibly less drag), all three sprayed. One drum shaft broke during assembly and is reprinting; flashing moves to Tue 2026-12-08 morning, so everything below slips about 12 hours.
- Update 2026-12-08: all three clocks assembled. Flashing moves to early evening 2026-12-08 (watching grandkids during the day).
- 2026-12-08 19:38 to 20:00: all three flashed and set to real time. On clock 1, nudge mode (5 s hold, then 1 s holds) and a tap (+1 min) were checked on hardware. The 10 s hold isn't tested yet: it gets its first real use on the Arkansas clocks Wednesday. Lesson: opening the USB port on Linux restarts the board, and a restart while the flaps are ahead sends it round the 12h face (clock 1 did one 659-flip lap). Read the flaps before setting, and connect once.
- Log started 2026-12-08 20:00.
- 2026-12-09 morning log: Jackery cut out at 06:30, and at 07:53 all three had caught up with their minutes right (outage catch-up proven on hardware). Minutes steady overnight (+1 to +2, +1, 0). Clocks 1 and 2 sit exactly 1 h behind after hand-adjusting the hour flaps, so they go to Arkansas as Central (fix firmware with `d HHMM`, no 10 s hold). Clock 3's hour seemed to drop between :33 and :43, probably from the same hand-adjusting; hands off from now, then re-check.
- 2026-12-10 11:41: log closed after 24 h and three power failures; drum offsets unchanged throughout. All three show 1 h behind Eastern. Clocks 1 and 2 ship as they are: their clock chips stay on Eastern and the flaps' fixed 1 h offset is Central, which carries through any outage (power-up flips forward by elapsed time). No 10 s hold, no USB. Clock 3 (stays here) gets nudge mode +1 h +1 min.
- Wed 2026-12-09 evening: log done. Before unplugging the two Arkansas clocks, hold BOOT 10 s on each (clock back 1 h = Central time). Then enclose, wrap, ship. Target ship date stays about 2026-12-15, so there's about a week of slack.
- 2026-12-11: the Tuny case is now in two parts: the body plus a magnetic floor plate (`case/split.scad`), so the boards can sit in the hollow under the mechanism. The first two test plates wouldn't seat because they hit the rounded edge where the walls meet the floor. Plate v2 chamfers the lip and pads to clear it and fits perfectly. Two good bodies and one v2 plate are printed; two more v2 plates are needed, and a third body unless the first one (printed with the adhesion problem) is usable.

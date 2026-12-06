/*
 * Flip Clock Kit — standalone firmware
 * ------------------------------------
 * Drives the NotKuro flip-clock mechanism (MakerWorld 908946) in the Tuny
 * case with a single 28BYJ-48 stepper, no WiFi, no Home Assistant, no cloud.
 * Time comes from a DS3231 real-time clock (battery-backed, so it survives
 * power outages). The ESP32's own BOOT button sets the time (optional
 * external H+/M+ buttons still work). That's the whole product.
 *
 * Board: ESP32 dev board (Arduino framework)
 * RTC:   DS3231 on I2C (SDA=21, SCL=22), CR2032 backup cell
 * Motor: 28BYJ-48 via ULN2003 driver
 * Power: 5V 2A barrel jack -> screw-terminal split to ESP32 (VIN) and ULN2003
 *
 * Mechanism assumption: the stepper drives the MINUTE drum directly, and the
 * HOUR drum advances mechanically once per minute-drum revolution. The
 * firmware only ever counts minutes; the hardware handles hours.
 * If your mechanism variant drives the hour drum separately, see README.
 *
 * Written for the Christmas 2026 gift kits. Attribution:
 *   Mechanism: NotKuro · Case: Tuny · Firmware rewrite: Alex de Brantes
 */

#include <Wire.h>
#include <RTClib.h>
#include <Preferences.h>

// ---------------------------------------------------------------------------
// CALIBRATE PER BUILD — every printed mechanism is slightly different.
// ---------------------------------------------------------------------------
const float STEPS_PER_FLIP = 136.5; // half-steps of the 28BYJ-48 per 1-min flip
                                   // Tuny's reference used 136; community tuning
                                   // lands ~136.53 (8190 steps/hour). Start here,
                                   // calibrate per build -- see README.
const bool  MOTOR_REVERSE  = true;    // true if the drums turn the wrong way
                                      // (depends on how the motor is mounted;
                                      // same effect as swapping IN1<->IN4 and
                                      // IN2<->IN3, without rewiring)
const int   STEP_DELAY_MS  = 8;       // ms per half-step during normal flips
const int   BOOT_STEP_DELAY_MS = 4;   // faster during boot fast-forward
const int   MAX_BOOT_FLIPS = 1440;   // cap boot fast-forward at 24h of flips
const int   DISPLAY_CYCLE  = 720;    // minutes before the flaps repeat:
                                     // 720 for 12-hour hour tiles, 1440 for 24-hour
const int   AHEAD_WAIT_MIN = 90;     // flaps up to this far AHEAD of the clock:
                                     // wait for the time instead of flipping round
// ---------------------------------------------------------------------------

// ULN2003 inputs -> ESP32 pins (IN1..IN4). Labeled Dupont leads in the kit.
const int PIN_IN1 = 16;
const int PIN_IN2 = 17;
const int PIN_IN3 = 5;
const int PIN_IN4 = 18;

// The ESP32 board's BOOT button (GPIO0) is the clock's only required button.
const int PIN_BTN_BOOT = 0;

// Optional external time-set buttons, wired to GND, INPUT_PULLUP (press = LOW).
const int PIN_BTN_HOUR = 32;   // advances one hour per press
const int PIN_BTN_MIN  = 33;   // advances one minute per press

const int PIN_LED = 2;         // built-in LED: blinks on each flip

// 28BYJ-48 half-step sequence (8 steps). Forward = minute drum forward.
const uint8_t HALF_STEP[8][4] = {
  {1,0,0,0},
  {1,1,0,0},
  {0,1,0,0},
  {0,1,1,0},
  {0,0,1,0},
  {0,0,1,1},
  {0,0,0,1},
  {1,0,0,1},
};

RTC_DS3231 rtc;
Preferences prefs;

int      stepPhase = 0;      // current position in HALF_STEP table
float    stepCarry = 0.0;    // fractional-step accumulator (drift correction)
int      shownMinute = -1;   // last minute shown on the drums (0..1439)

// Button types live up here, before any function: the Arduino build inserts
// function prototypes above the first function, so types those prototypes
// mention must already be declared.
struct Button {
  int      pin;
  bool     raw = false, stable = false;   // true = pressed
  uint32_t rawSince = 0, downSince = 0, lastRepeat = 0;
  bool     repeating = false;             // repeats fired: release is not a tap
  bool     suppressed = false;            // part of a combo: ignore until released
};

Button btnMin{PIN_BTN_MIN};
Button btnHour{PIN_BTN_HOUR};
Button btnBoot{PIN_BTN_BOOT};

enum Press { NONE, TAP, REPEAT };

void motorPins(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
  digitalWrite(PIN_IN1, a);
  digitalWrite(PIN_IN2, b);
  digitalWrite(PIN_IN3, c);
  digitalWrite(PIN_IN4, d);
}

void motorOff() {
  motorPins(0, 0, 0, 0);     // de-energize: no heat, no holding current
}

// Step the motor N half-steps forward. Fractional carry keeps long-term
// drift at zero even when STEPS_PER_FLIP isn't an integer.
void stepMotor(float steps, int delayMs) {
  stepCarry += steps - (int)steps;
  int whole = (int)steps;
  if (stepCarry >= 1.0) { whole += 1; stepCarry -= 1.0; }

  for (int i = 0; i < whole; i++) {
    stepPhase = (stepPhase + (MOTOR_REVERSE ? 7 : 1)) % 8;   // 7 = one step back
    motorPins(HALF_STEP[stepPhase][0], HALF_STEP[stepPhase][1],
              HALF_STEP[stepPhase][2], HALF_STEP[stepPhase][3]);
    delay(delayMs);
  }
  motorOff();
}

void flipMinute(int delayMs) {
  stepMotor(STEPS_PER_FLIP, delayMs);
  digitalWrite(PIN_LED, HIGH); delay(60); digitalWrite(PIN_LED, LOW);
}

int minutesSinceMidnight(const DateTime& t) {
  return t.hour() * 60 + t.minute();
}

// Persist the drum position after EVERY flip. If NVS lags the drums, the
// boot fast-forward replays minutes already shown and the clock runs fast
// (and the drums can only go forward, so it stays fast). NVS is a
// wear-levelled log: 1440 small writes a day is decades of flash life.
void savePosition(int mins) {
  prefs.putInt("lastMin", mins);
}

// Flip the drums one minute and record it. The only place shownMinute
// moves forward, so the firmware's idea of the drums tracks real flips,
// never the RTC.
void flipOne(int delayMs) {
  flipMinute(delayMs);
  shownMinute = (shownMinute + 1) % 1440;
  savePosition(shownMinute);
}

// RTClib returns garbage fields if an I2C read fails; never act on those.
bool timeValid(const DateTime& t) {
  return t.hour() < 24 && t.minute() < 60;
}

// How many flips bring the flaps to `target`, or -1 if the flaps are a
// little AHEAD of it (clock set back an hour, or flaps recorded ahead):
// then the right move is to wait, never to flip all the way round.
// The flaps look identical every DISPLAY_CYCLE minutes, so shownMinute is
// re-labelled to the copy just behind target (12 h tiles: 03:00 == 15:00).
// At power-up (allowWait = false) the flaps can't be ahead after an outage,
// whatever its length, so it always catches up forward.
int flipsNeeded(int target, bool allowWait = true) {
  int gap = ((target - shownMinute) % DISPLAY_CYCLE + DISPLAY_CYCLE) % DISPLAY_CYCLE;
  if (allowWait && gap > DISPLAY_CYCLE - AHEAD_WAIT_MIN) return -1;
  int relabel = ((target - gap) % 1440 + 1440) % 1440;
  if (relabel != shownMinute) { shownMinute = relabel; savePosition(shownMinute); }
  return gap;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  motorOff();
  pinMode(PIN_BTN_HOUR, INPUT_PULLUP);
  pinMode(PIN_BTN_MIN, INPUT_PULLUP);
  pinMode(PIN_BTN_BOOT, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);

  Wire.begin();  // SDA=21, SCL=22
  prefs.begin("flipclock", false);

  if (!rtc.begin()) {
    // No RTC found: fast-blink the LED forever, and every few seconds print
    // what IS on the I2C bus to serial (115200) so wiring can be diagnosed.
    // A DS3231 answers at 0x68; ZS-042 boards also have an EEPROM at 0x57.
    uint32_t lastScan = 0;
    while (true) {
      if (millis() - lastScan > 3000) {
        lastScan = millis();
        // Idle I2C lines must sit HIGH (the RTC board's pull-ups). A line
        // reading LOW means it's shorted to GND, or the RTC is unpowered and
        // its pull-ups are dragging the bus down.
        Wire.end();
        pinMode(21, INPUT); pinMode(22, INPUT);
        delay(5);
        int sda = digitalRead(21), scl = digitalRead(22);
        pinMode(21, INPUT_PULLUP); pinMode(22, INPUT_PULLUP);
        delay(5);
        int sdaPU = digitalRead(21), sclPU = digitalRead(22);
        Serial.printf("Lines idle: SDA=%s SCL=%s (with ESP32 pull-up: SDA=%s SCL=%s)\n",
                      sda ? "HIGH" : "LOW", scl ? "HIGH" : "LOW",
                      sdaPU ? "HIGH" : "LOW", sclPU ? "HIGH" : "LOW");
        Wire.begin();
        Serial.print("RTC not found (expect 0x68 on SDA=21/SCL=22). I2C devices:");
        int found = 0;
        for (uint8_t a = 1; a < 127; a++) {
          Wire.beginTransmission(a);
          if (Wire.endTransmission() == 0) { Serial.printf(" 0x%02X", a); found++; }
        }
        Serial.println(found ? "" : " none (check power, GND, SDA/SCL)");
      }
      digitalWrite(PIN_LED, HIGH); delay(150);
      digitalWrite(PIN_LED, LOW);  delay(150);
    }
  }
  Serial.println("RTC found.");
  if (rtc.lostPower()) {
    // RTC lost its time (no/dead battery, or first boot). The drums' last
    // saved position is a far better guess than any fixed time: adopting
    // it means nothing spins, and the user corrects it with the buttons.
    int saved = prefs.getInt("lastMin", -1);
    int start = (saved >= 0 && saved < 1440) ? saved : 12 * 60;
    rtc.adjust(DateTime(2026, 12, 25, start / 60, start % 60, 0));
    Serial.printf("RTC had lost its time: set to %02d:%02d to match the drums.\n",
                  start / 60, start % 60);
  }

  // Boot fast-forward: drums may be behind after a power outage.
  // NVS remembers the last shown minute; step forward to RTC time.
  DateTime now = rtc.now();
  for (int tries = 0; !timeValid(now) && tries < 10; tries++) {
    delay(100);
    now = rtc.now();
  }
  int last = prefs.getInt("lastMin", -1);
  bool haveLast = (last >= 0 && last < 1440);
  if (!timeValid(now)) {
    // RTC still unreadable: don't guess. loop() catches up once it reads.
    shownMinute = haveLast ? last : -1;   // -1: adopt first good reading
    return;
  }
  int target = minutesSinceMidnight(now);
  int ff = 0;
  if (!haveLast) {
    // First boot: assume the drums were set to match the RTC.
    shownMinute = target;
    savePosition(shownMinute);
  } else {
    shownMinute = last;
    ff = flipsNeeded(target, false);       // outage: always catch up forward
    if (ff > MAX_BOOT_FLIPS) ff = MAX_BOOT_FLIPS;
  }
  Serial.printf("RTC time %02d:%02d. Drums %s %02d:%02d. Boot fast-forward: %d flips%s.\n",
                target / 60, target % 60,
                haveLast ? "saved at" : "assumed to show (first boot)",
                shownMinute / 60, shownMinute % 60, ff < 0 ? 0 : ff,
                ff < 0 ? " (flaps ahead: waiting)" : "");
  for (int i = 0; i < ff; i++) flipOne(BOOT_STEP_DELAY_MS);
  // Any minutes that ticked by during a long fast-forward are caught up
  // by loop(), which flips every missing minute.
}

// Advance the RTC by n minutes and drive the drums to match. shownMinute
// advances flip by flip, so if the real minute rolls over during the ~70 s
// an hour takes, loop() still sees the gap and flips it.
void advanceClock(int n) {
  DateTime now = rtc.now();
  if (!timeValid(now)) return;
  rtc.adjust(now + TimeSpan(n * 60));
  for (int i = 0; i < n; i++) flipOne(STEP_DELAY_MS);
}

// Clock back one hour (daylight saving ends). Nothing moves: the flaps are
// now an hour ahead, so loop() waits an hour for the time to catch up.
void fallBackHour() {
  DateTime now = rtc.now();
  if (!timeValid(now)) return;
  rtc.adjust(now - TimeSpan(3600));
  Serial.println("Clock back 1 hour: the flaps pause for an hour.");
}

// ---------------------------------------------------------------------------
// Buttons
//
// BOOT button (on the ESP32 board), acts on RELEASE by how long it was held.
// The LED blinks as each threshold passes, so you know when to let go:
//   tap           clock +1 minute        (nudge mode: flaps +1 minute)
//   hold 1 s      clock +1 hour          (nudge mode: flaps +1 hour)
//   hold 5 s      enter / leave nudge mode
//   hold 10 s     clock back 1 hour: the flaps pause for an hour
// Don't hold BOOT while plugging the clock in: the board starts in its
// programming mode instead. Unplug and plug back in to recover.
//
// Optional external buttons:
//
// Normal mode:  M+ = clock forward 1 minute, H+ = clock forward 1 hour.
//               Tap acts on release; hold to repeat.
// Nudge mode:   hold BOTH buttons ~2 s to enter (LED stays on). Now M+ / H+
//               turn the DRUMS ONLY, 1 minute / 1 hour, without touching the
//               time. Use it when the drums show the wrong time but the clock
//               is right (e.g. the motor slipped). Hold both again to leave,
//               or it leaves by itself after a minute of no presses.
// ---------------------------------------------------------------------------
const uint32_t DEBOUNCE_MS     = 30;
const uint32_t HOLD_MS         = 800;    // held this long alone: start repeating
const uint32_t REPEAT_MS       = 350;
const uint32_t COMBO_MS        = 2000;   // both held this long: toggle nudge mode
const uint32_t NUDGE_TIMEOUT_MS = 60000;
const uint32_t BOOT_HOUR_MS    = 1000;
const uint32_t BOOT_NUDGE_MS   = 5000;
const uint32_t BOOT_BACK_MS    = 10000;
int bootStage = 0;   // highest threshold passed during the current BOOT hold


// Debounce. Returns true when the settled state changed this call.
bool updateButton(Button& b, uint32_t t) {
  bool r = (digitalRead(b.pin) == LOW);
  if (r != b.raw) { b.raw = r; b.rawSince = t; }
  if (b.raw != b.stable && t - b.rawSince >= DEBOUNCE_MS) {
    b.stable = b.raw;
    if (b.stable) { b.downSince = t; b.repeating = false; }
    return true;
  }
  return false;
}

Press buttonEvent(Button& b, bool changed, uint32_t t) {
  if (changed && !b.stable) {             // released
    bool wasTap = !b.repeating && !b.suppressed;
    b.suppressed = false;
    return wasTap ? TAP : NONE;
  }
  // Repeat only while the pin reads pressed right now: an hour of flips
  // blocks ~69 s, and a release during that must not fire one more repeat
  // while the debounce catches up.
  if (b.suppressed || !b.stable || !b.raw) return NONE;
  if (t - b.downSince >= HOLD_MS && (!b.repeating || t - b.lastRepeat >= REPEAT_MS)) {
    b.repeating = true;
    b.lastRepeat = t;
    return REPEAT;
  }
  return NONE;
}

bool     nudgeMode = false;
uint32_t nudgeLastUse = 0;
uint32_t comboSince = 0;
bool     comboFired = false;
uint32_t lastTimeCheck = 0;

// Drums only: flip without touching the RTC or shownMinute. The flips
// correct a physical error, so the firmware's idea of the drums is unchanged.
void nudgeDrums(int n) {
  for (int i = 0; i < n; i++) flipMinute(STEP_DELAY_MS);
  nudgeLastUse = millis();
}

void setNudgeMode(bool on) {
  nudgeMode = on;
  nudgeLastUse = millis();
  // Three quick blinks on entry, one long on exit; LED then mirrors the mode.
  for (int i = 0; i < (on ? 3 : 1); i++) {
    digitalWrite(PIN_LED, HIGH); delay(on ? 120 : 600);
    digitalWrite(PIN_LED, LOW);  delay(120);
  }
}

void blinkLed(int times, int onMs) {
  for (int i = 0; i < times; i++) {
    digitalWrite(PIN_LED, HIGH); delay(onMs);
    digitalWrite(PIN_LED, LOW);  delay(150);
  }
}

void handleBootButton(uint32_t t) {
  bool changed = updateButton(btnBoot, t);
  if (btnBoot.stable) {                    // still held: show thresholds
    uint32_t held = t - btnBoot.downSince;
    int stage = held >= BOOT_BACK_MS ? 3 : held >= BOOT_NUDGE_MS ? 2
              : held >= BOOT_HOUR_MS ? 1 : 0;
    if (nudgeMode && stage > 2) stage = 2; // no fall-back from nudge mode
    if (stage > bootStage) {
      bootStage = stage;
      if (stage == 1) blinkLed(1, 150);    // one blink: hour
      if (stage == 2) blinkLed(3, 100);    // three blinks: nudge mode
      // stage 3: LED stays on (see loop): fall back
    }
    return;
  }
  if (!changed) return;                    // released just now: act
  int stage = bootStage;
  bootStage = 0;
  if (stage == 3) { fallBackHour(); blinkLed(1, 800); return; }
  if (stage == 2) { setNudgeMode(!nudgeMode); return; }
  int mins = (stage == 1) ? 60 : 1;
  if (nudgeMode) nudgeDrums(mins); else advanceClock(mins);
}

void handleButtons() {
  uint32_t t = millis();
  handleBootButton(t);
  bool chM = updateButton(btnMin, t);
  bool chH = updateButton(btnHour, t);

  if (btnMin.stable && btnHour.stable) {
    // Both down: this is a combo, never a time change.
    btnMin.suppressed = btnHour.suppressed = true;
    if (comboSince == 0) comboSince = t ? t : 1;
    if (!comboFired && t - comboSince >= COMBO_MS) {
      comboFired = true;
      setNudgeMode(!nudgeMode);
    }
  } else {
    comboSince = 0;
    comboFired = false;
  }

  Press pM = buttonEvent(btnMin, chM, t);
  Press pH = buttonEvent(btnHour, chH, t);

  if (nudgeMode) {
    if (pM != NONE) nudgeDrums(1);
    if (pH != NONE) nudgeDrums(60);
    if (millis() - nudgeLastUse > NUDGE_TIMEOUT_MS) setNudgeMode(false);
  } else {
    if (pM != NONE) advanceClock(1);
    if (pH != NONE) advanceClock(60);
  }
}

// Bench commands over serial (115200), for building and testing a kit:
//   p = print RTC time and where the firmware thinks the drums are
//   n = nudge drums 1 minute, N = nudge 10 (drums only, time unchanged)
//   m = clock +1 minute, H = clock +1 hour, B = clock back 1 hour
//   t = motor test: ~90 degrees at normal speed (~8 s), drums only
//   s = same at quarter speed (more torque, easier to watch)
//   d HHMM = record what the flaps actually show (nothing moves)
//   T HHMM = set the clock to HH:MM; the flaps catch up, forward only
void printStatus() {
  DateTime now = rtc.now();
  Serial.printf("RTC %02d:%02d:%02d, drums %02d:%02d%s\n",
                now.hour(), now.minute(), now.second(),
                shownMinute / 60, shownMinute % 60, nudgeMode ? ", nudge mode" : "");
}

void serialCommands() {
  while (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 'p': printStatus(); break;
      case 'n': nudgeDrums(1);  printStatus(); break;
      case 'N': nudgeDrums(10); printStatus(); break;
      case 'm': advanceClock(1);  printStatus(); break;
      case 'H': advanceClock(60); printStatus(); break;
      case 'B': fallBackHour(); printStatus(); break;
      case 't': case 's': {
        int d = (c == 't') ? STEP_DELAY_MS : STEP_DELAY_MS * 4;
        Serial.printf("Motor test: 1024 half-steps at %d ms each...\n", d);
        stepMotor(1024, d);
        Serial.println("Motor test done.");
        break;
      }
      case 'd': {   // d HHMM: the flaps show HH:MM (nothing moves)
        int v = Serial.parseInt();
        if (v < 0 || v / 100 > 23 || v % 100 > 59) { Serial.println("Use d HHMM"); break; }
        shownMinute = (v / 100) * 60 + v % 100;
        savePosition(shownMinute);
        // Clock adopts the flaps' time too, so nothing has to move. Use
        // T HHMM afterwards to set the real time (flaps catch up forward).
        rtc.adjust(DateTime(2026, 12, 25, v / 100, v % 100, 0));
        Serial.printf("OK: flaps recorded as %02d:%02d, clock set to match.\n", v / 100, v % 100);
        printStatus();
        break;
      }
      case 'T': {   // T HHMM: set the clock; flaps then catch up (forward only)
        int v = Serial.parseInt();
        if (v < 0 || v / 100 > 23 || v % 100 > 59) { Serial.println("Use T HHMM"); break; }
        int target = (v / 100) * 60 + v % 100;
        rtc.adjust(DateTime(2026, 12, 25, v / 100, v % 100, 0));
        int n = flipsNeeded(target);
        if (n < 0) Serial.printf("OK: time set to %02d:%02d; flaps are ahead, waiting.\n",
                                 v / 100, v % 100);
        else Serial.printf("OK: time set to %02d:%02d, flaps catching up %d flips.\n",
                           v / 100, v % 100, n);
        break;
      }
      case '\r': case '\n': case ' ': break;
      default: Serial.println("Commands: p n N m H B t s, d HHMM, T HHMM"); break;
    }
  }
}

void loop() {
  serialCommands();
  handleButtons();

  // Normal operation: flip whenever the RTC minute rolls over. Runs in
  // nudge mode too, so the drums keep time while you correct them.
  // Any gap, large or small, is flipped in full: skipping minutes would
  // leave the drums permanently behind.
  if (millis() - lastTimeCheck >= 250) {
    lastTimeCheck = millis();
    if (shownMinute >= 0 && rtc.lostPower()) {
      // The RTC dropped out while we were running (e.g. a loose wire) and
      // came back at 00:00. Don't chase that: restore it to the drums' time.
      rtc.adjust(DateTime(2026, 12, 25, shownMinute / 60, shownMinute % 60, 0));
      Serial.printf("RTC lost power while running: restored to %02d:%02d.\n",
                    shownMinute / 60, shownMinute % 60);
    }
    DateTime now = rtc.now();
    if (timeValid(now)) {
      int m = minutesSinceMidnight(now);
      if (shownMinute < 0) { shownMinute = m; savePosition(m); }
      int n = flipsNeeded(m);
      if (n < 0) {
        // Flaps a little AHEAD (clock set back, or flaps recorded ahead).
        // Never spin all the way round: wait for the time to catch up.
        static uint32_t lastWarn = 0;
        if (millis() - lastWarn > 60000UL) {
          lastWarn = millis();
          int ahead = ((shownMinute - m) % DISPLAY_CYCLE + DISPLAY_CYCLE) % DISPLAY_CYCLE;
          Serial.printf("Flaps are %d min ahead of the clock: waiting.\n", ahead);
        }
      } else {
        for (int i = 0; i < n; i++) flipOne(STEP_DELAY_MS);
      }
    }
  }

  digitalWrite(PIN_LED, (nudgeMode || bootStage == 3) ? HIGH : LOW);
  delay(10);   // poll fast enough to catch quick taps
}

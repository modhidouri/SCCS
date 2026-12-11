/**
 * Host-side simulation of the S.C.C.S. firmware.
 *
 * Compiles the REAL src/main.cpp and include/ headers against mocks of the
 * Arduino core, DHT22, LCD, GPIO and clock (test/host/mock). A virtual
 * clock is stepped in 10 ms increments, so every millis()-based timer is
 * exercised exactly like on the ESP32. The Wokwi circuit itself is NOT
 * covered by this test (see README: Wokwi scenarios must be run by you).
 *
 * Output: Serial log on stdout, test results on stderr.
 */
#include "../../src/main.cpp"   // setup(), loop() and the module objects
#include <stdlib.h>

extern uint32_t g_now;
extern int  g_pin[64];
extern int  g_toneFreq[64];
extern int  g_relayWrites, g_lcdWrites, g_lcdClears;
extern float g_dhtTemp, g_dhtHum;
extern char g_lcd[2][17];

using namespace Config;

static int g_pass = 0, g_fail = 0;
static void CHECK(const char *id, const char *what, bool ok) {
  fprintf(stderr, "%-5s| %-78s| %s\n", id, what, ok ? "PASS" : "FAIL");
  ok ? g_pass++ : g_fail++;
}

static void tick() { g_now += 10; loop(); }
struct Obs { uint32_t redOn = 0, greenOn = 0, buzOn = 0, total = 0; int redEdges = 0, greenEdges = 0; };
static Obs run(uint32_t ms) {
  Obs o; int pr = g_pin[PIN_LED_RED], pg = g_pin[PIN_LED_GREEN];
  for (uint32_t t = 0; t < ms; t += 10) {
    tick();
    if (g_pin[PIN_LED_RED]) o.redOn += 10;
    if (g_pin[PIN_LED_GREEN]) o.greenOn += 10;
    if (g_pin[PIN_BUZZER]) o.buzOn += 10;
    if (g_pin[PIN_LED_RED] && !pr) o.redEdges++;
    if (g_pin[PIN_LED_GREEN] && !pg) o.greenEdges++;
    pr = g_pin[PIN_LED_RED]; pg = g_pin[PIN_LED_GREEN];
  }
  o.total = ms; return o;
}
static void setDoor(bool open) { g_pin[PIN_DOOR] = open ? HIGH : LOW; }
static void faultSwitch(bool on) { g_pin[PIN_SENSOR_FAULT] = on ? LOW : HIGH; }
static bool relayOn() { return g_pin[PIN_RELAY] == RELAY_ACTIVE_LEVEL; }
static bool has(uint8_t code) { return (alarms.activeMask() & code) != 0; }
static bool row(int r, const char *txt) { return strncmp(g_lcd[r], txt, strlen(txt)) == 0; }
static bool rowContains(int r, const char *txt) { return strstr(g_lcd[r], txt) != nullptr; }

static int rolloverSession() {
  g_now = 0xFFFFFFFFu - 4000;
  g_pin[PIN_DOOR] = LOW; g_pin[PIN_SENSOR_FAULT] = HIGH;
  setup(); run(3000);
  setDoor(true); run(100);
  run(8800);   // 8.9 s after opening, clock wrapped through 2^32 meanwhile
  CHECK("R1", "millis() rollover: no door alarm 8.9 s after opening (timer survives wrap)", !has(ALARM_DOOR) && g_now < 20000);
  run(1400);
  CHECK("R2", "millis() rollover: door alarm raised ~10 s after opening", has(ALARM_DOOR));
  return g_fail;
}

int main(int argc, char **argv) {
  if (argc > 1 && strcmp(argv[1], "rollover") == 0) {
    rolloverSession();
    fprintf(stderr, "RESULT: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
  }

  g_pin[PIN_DOOR] = LOW; g_pin[PIN_SENSOR_FAULT] = HIGH;   // door closed, no fault
  g_dhtTemp = 5.0f; g_dhtHum = 60.0f;
  setup();

  // ---------- boot ----------
  run(500);
  CHECK("T01", "Boot: relay released, no alarm, LCD shows boot text, sensor INITIALIZING",
        !relayOn() && alarms.activeMask() == 0 && row(0, "S.C.C.S. Booting") &&
        tempSensor.state() == SensorState::INITIALIZING);

  // ---------- 1. normal ----------
  run(3000);
  CHECK("T02", "Normal 5.0C, door closed: cooling OFF, green steady, red+buzzer off, no alarm",
        tempSensor.isValid() && !relayOn() && alarms.activeMask() == 0 &&
        g_pin[PIN_LED_GREEN] && !g_pin[PIN_LED_RED] && !g_pin[PIN_BUZZER]);
  CHECK("T03", "Normal: LCD text correct (row0 'T:  5.0C H: 60%', row1 'D:CLS C:OFF OK  ')",
        row(0, "T:  5.0C H: 60%") && row(1, "D:CLS C:OFF OK  "));
  int w0 = g_lcdWrites, c0 = g_lcdClears;
  run(20000);
  CHECK("T04", "LCD anti-flicker: 0 LCD writes and 0 clear() during 20 s of stable state",
        g_lcdWrites == w0 && g_lcdClears == c0);

  // ---------- 2. above max / 7. cooling on ----------
  g_dhtTemp = 9.0f; run(2100);
  CHECK("T05", "T=9.0C (>8): cooling ON after next sensor read", relayOn());
  CHECK("T06", "T=9.0C: no temperature alarm before the 5 s delay (cooling gets time to act)", alarms.activeMask() == 0);
  run(5000);
  CHECK("T07", "T=9.0C for >5 s: TEMP HIGH warning active, level WARNING",
        has(ALARM_TEMP_HIGH) && alarms.level() == AlarmLevel::WARNING && row(1, "D:CLS C:ON  HIGH"));
  Obs o = run(2000);
  CHECK("T08", "HIGH warning pattern: red fast blink (~50% duty, >=3 pulses), buzzer follows red, green off",
        o.redEdges >= 3 && o.redOn >= 800 && o.redOn <= 1200 && o.buzOn == o.redOn && o.greenOn == 0);

  // ---------- hysteresis ----------
  g_dhtTemp = 5.0f; run(2100);
  CHECK("T09", "Hysteresis: T=5.0C (inside band) keeps cooling ON; HIGH alarm clears (<=7.5)", relayOn() && !has(ALARM_TEMP_HIGH));
  g_dhtTemp = 2.5f; run(2100);
  CHECK("T10", "Hysteresis: T=2.5C (still > 2.0) keeps cooling ON", relayOn());
  int rw = g_relayWrites;
  g_dhtTemp = 2.0f; run(2100);
  CHECK("T11", "Hysteresis: T=2.0C (reaches lower threshold) switches cooling OFF", !relayOn());
  g_dhtTemp = 7.0f; run(2100);
  CHECK("T12", "Hysteresis: T=7.0C after OFF keeps cooling OFF (no rapid cycling)", !relayOn());
  g_dhtTemp = 8.0f; run(2100);
  CHECK("T13", "Hysteresis: T=8.0C exactly (not > 8.0) keeps cooling OFF", !relayOn());
  g_dhtTemp = 8.1f; run(2100);
  CHECK("T14", "T=8.1C (>8.0) switches cooling ON again", relayOn());
  run(2500);
  g_dhtTemp = 5.0f; run(2100);
  CHECK("T15", "Short excursion (<5 s above max) never raised a temperature alarm; relay switched exactly twice (OFF at 2.0C, ON at 8.1C)",
        alarms.activeMask() == 0 && (g_relayWrites - rw) == 2);

  // ---------- 3. below min ----------
  g_dhtTemp = 1.5f; run(2100);
  CHECK("T16", "T=1.5C (<2.0): cooling OFF, no alarm yet (delay)", !relayOn() && alarms.activeMask() == 0);
  run(5200);
  CHECK("T17", "T=1.5C for >5 s: TEMP LOW warning active, row1 shows LOW", has(ALARM_TEMP_LOW) && row(1, "D:CLS C:OFF LOW "));
  g_dhtTemp = 2.4f; run(2100);
  CHECK("T18", "LOW alarm hysteresis: stays active at 2.4C (clears only at >=2.5C)", has(ALARM_TEMP_LOW));
  g_dhtTemp = 2.6f; run(2100);
  CHECK("T19", "LOW alarm clears at 2.6C", !has(ALARM_TEMP_LOW));
  g_dhtTemp = 5.0f; run(2100);

  // ---------- critical temperatures ----------
  g_dhtTemp = 13.0f; run(2100);
  Obs c = run(1000);
  CHECK("T20", "T=13C (>=12): CRITICAL immediately (no 5 s delay), cooling ON",
        has(ALARM_TEMP_CRITICAL) && alarms.level() == AlarmLevel::CRITICAL && relayOn());
  CHECK("T21", "CRITICAL pattern: red steady 100%, buzzer continuous at 2000 Hz, green off, plain HIGH suppressed",
        c.redOn == 1000 && c.buzOn == 1000 && c.greenOn == 0 && g_toneFreq[PIN_BUZZER] == 2000 && !has(ALARM_TEMP_HIGH));
  g_dhtTemp = 11.7f; run(2100);
  CHECK("T22", "CRITICAL hysteresis: still active at 11.7C", has(ALARM_TEMP_CRITICAL));
  g_dhtTemp = 11.0f; run(2100);
  CHECK("T23", "CRITICAL clears at 11.0C (<11.5C)", !has(ALARM_TEMP_CRITICAL));
  g_dhtTemp = 5.0f; run(8000);
  g_dhtTemp = -3.0f; run(2100);
  CHECK("T24", "T=-3C (<=-2): CRITICAL (too cold) immediately, cooling OFF", has(ALARM_TEMP_CRITICAL) && !relayOn());
  g_dhtTemp = 5.0f; run(8000);
  CHECK("T25", "Back to 5.0C: all alarms clear, green steady, buzzer silent",
        alarms.activeMask() == 0 && g_pin[PIN_LED_GREEN] && !g_pin[PIN_BUZZER] && !g_pin[PIN_LED_RED]);

  // ---------- 4. 5. 6. door ----------
  setDoor(true); Obs d = run(5000);
  CHECK("T26", "Door opened: detected, row1 shows OPN, green blinks (pre-alarm), no alarm at 5 s",
        tempSensor.isValid() && row(1, "D:OPN") && d.greenEdges >= 4 && alarms.activeMask() == 0);
  run(4000);
  CHECK("T27", "Door open ~9 s (< 10 s): still no door alarm", !has(ALARM_DOOR));
  run(1500);
  CHECK("T28", "Door open >10 s: DOOR alarm active, level WARNING", has(ALARM_DOOR) && alarms.level() == AlarmLevel::WARNING);
  Obs dd = run(3000);
  CHECK("T29", "DOOR pattern: slow short blinks (~20% duty), buzzer follows red, green off",
        dd.redEdges >= 2 && dd.redOn >= 450 && dd.redOn <= 750 && dd.buzOn == dd.redOn && dd.greenOn == 0);
  setDoor(false); run(200);
  CHECK("T30", "Door closed after alarm: alarm cleared, timer 0, green steady, buzzer off",
        alarms.activeMask() == 0 && door.openDurationMs(g_now) == 0 && g_pin[PIN_LED_GREEN] &&
        !g_pin[PIN_LED_RED] && !g_pin[PIN_BUZZER]);
  run(300);   // LCD refreshes every 250 ms: give it time before reading the screen
  CHECK("T30b", "Door closed: LCD row1 updated to 'D:CLS ... OK'", row(1, "D:CLS C:OFF OK  "));
  setDoor(true); run(6000); setDoor(false); run(200); setDoor(true); run(6000);
  CHECK("T31", "Timer reset: 6 s + closed + 6 s open = 12 s total but NO alarm (timer restarted)", !has(ALARM_DOOR));
  run(4500);
  CHECK("T32", "Timer reset: alarm raised ~10 s after the LAST opening", has(ALARM_DOOR));
  setDoor(false); run(200);
  // debounce
  setDoor(true); run(20); setDoor(false); run(200);
  CHECK("T33", "Debounce: 20 ms glitch on the door input is ignored", !door.isOpen());
  setDoor(true); run(100);
  CHECK("T34", "Debounce: stable >=50 ms level is accepted", door.isOpen());
  setDoor(false); run(200);

  // ---------- 8. sensor failure ----------
  faultSwitch(true); run(4100);
  CHECK("T35", "Sensor fault injected: after 2 bad reads still not declared faulty, no alarm", tempSensor.state() == SensorState::OK && alarms.activeMask() == 0);
  run(2500);
  CHECK("T36", "Sensor fault after 3 consecutive bad reads: state FAULT, SENS alarm, CRITICAL",
        tempSensor.state() == SensorState::FAULT && has(ALARM_SENSOR_FAULT) && alarms.level() == AlarmLevel::CRITICAL);
  CHECK("T37", "Sensor fault: relay forced ON (fail-safe), LCD shows '--.-' and SENS",
        relayOn() && rowContains(0, "--.-") && rowContains(1, "SENS"));
  faultSwitch(false); run(2100);
  CHECK("T38", "Fault removed: sensor recovers, SENS clears, back to normal (cooling kept by hysteresis)",
        tempSensor.isValid() && alarms.activeMask() == 0 && g_pin[PIN_LED_GREEN]);
  g_dhtTemp = NAN; run(6500);
  CHECK("T39", "Real read failure (DHT returns NaN) also leads to FAULT + SENS alarm",
        tempSensor.state() == SensorState::FAULT && has(ALARM_SENSOR_FAULT));
  g_dhtTemp = 5.0f; run(2100);
  CHECK("T40", "DHT valid again: fault cleared automatically", tempSensor.isValid() && alarms.activeMask() == 0);

  // ---------- multiple simultaneous alarms ----------
  g_dhtTemp = 9.0f; setDoor(true); run(12500);
  CHECK("T41", "Simultaneous HIGH + DOOR: both active in mask, level WARNING",
        has(ALARM_TEMP_HIGH) && has(ALARM_DOOR) && alarms.level() == AlarmLevel::WARNING);
  Obs m = run(2000);
  CHECK("T42", "HIGH + DOOR: temperature pattern wins (fast blink ~50% duty, higher priority than door)",
        m.redEdges >= 3 && m.redOn >= 800 && m.redOn <= 1200);
  bool sawHigh = false, sawDoor = false;
  for (int i = 0; i < 320; i++) { tick(); if (rowContains(1, "HIGH")) sawHigh = true; if (rowContains(1, "DOOR")) sawDoor = true; }
  CHECK("T43", "HIGH + DOOR: LCD alarm field rotates and shows both alarms", sawHigh && sawDoor);
  g_dhtTemp = 13.0f; run(2100); Obs m2 = run(1000);
  CHECK("T44", "CRITICAL temp + DOOR: both in mask, red steady, buzzer continuous (critical priority)",
        has(ALARM_TEMP_CRITICAL) && has(ALARM_DOOR) && m2.redOn == 1000 && m2.buzOn == 1000);
  faultSwitch(true); run(6500);
  CHECK("T45", "Sensor FAULT + DOOR: mask is exactly SENS+DOOR, still CRITICAL (temp alarms dropped: no valid data)",
        alarms.activeMask() == (ALARM_SENSOR_FAULT | ALARM_DOOR) && alarms.level() == AlarmLevel::CRITICAL);
  setDoor(false); run(200);
  CHECK("T46", "Door closed while fault persists: only SENS remains (alarms are independent)", alarms.activeMask() == ALARM_SENSOR_FAULT);
  faultSwitch(false); g_dhtTemp = 5.0f; run(2100);
  CHECK("T47", "All problems resolved: no alarm, green steady, buzzer silent",
        alarms.activeMask() == 0 && g_pin[PIN_LED_GREEN] && !g_pin[PIN_BUZZER]);
  g_dhtTemp = 2.0f; run(2100);
  CHECK("T48", "Cooling finally turns OFF when T<=2.0C after recovery", !relayOn());

  // rollover in a second process-free way is run separately (see script)
  fprintf(stderr, "RESULT: %d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}

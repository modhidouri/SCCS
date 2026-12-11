#include <Arduino.h>
#include "Config.h"
#include "TemperatureSensor.h"
#include "DoorSensor.h"
#include "CoolingSystem.h"
#include "AlarmSystem.h"
#include "DisplayManager.h"

TemperatureSensor tempSensor(Config::PIN_DHT, Config::PIN_SENSOR_FAULT);
DoorSensor        door(Config::PIN_DOOR);
CoolingSystem     cooling(Config::PIN_RELAY);
AlarmSystem       alarms(Config::PIN_LED_RED, Config::PIN_LED_GREEN, Config::PIN_BUZZER);
DisplayManager    display;

static bool    prevDoorOpen   = false;
static bool    prevCoolingOn  = false;
static uint8_t prevAlarmMask  = ALARM_NONE;
static SensorState prevSensorState = SensorState::INITIALIZING;
static uint32_t nextLogMs = 0;

static void alarmListToString(uint8_t mask, char *out, size_t size) {
  AlarmCode list[5];
  const uint8_t n = AlarmSystem::listActive(mask, list);
  out[0] = '\0';
  if (n == 0) { snprintf(out, size, "none"); return; }
  for (uint8_t i = 0; i < n; i++) {
    const char *name = AlarmSystem::shortName(list[i]);
    if (i > 0) strncat(out, "+", size - strlen(out) - 1);
    // shortName() pads to 4 chars: copy without the trailing space
    char tmp[5];
    snprintf(tmp, sizeof(tmp), "%.4s", name);
    for (int k = 3; k >= 0 && tmp[k] == ' '; k--) tmp[k] = '\0';
    strncat(out, tmp, size - strlen(out) - 1);
  }
}

static const char *levelName(AlarmLevel l) {
  switch (l) {
    case AlarmLevel::CRITICAL: return "CRITICAL";
    case AlarmLevel::WARNING:  return "WARNING";
    default:                   return "NORMAL";
  }
}

/** Event messages: printed only when something changes. */
static void logEvents(uint32_t now) {
  if (door.isOpen() != prevDoorOpen) {
    prevDoorOpen = door.isOpen();
    Serial.printf("[%8lu ms] DOOR %s\n", static_cast<unsigned long>(now),
                  prevDoorOpen ? "OPENED" : "CLOSED (timer reset)");
  }
  if (cooling.isOn() != prevCoolingOn) {
    prevCoolingOn = cooling.isOn();
    Serial.printf("[%8lu ms] COOLING %s (T=%.1f C)\n", static_cast<unsigned long>(now),
                  prevCoolingOn ? "ON" : "OFF", tempSensor.temperature());
  }
  if (tempSensor.state() != prevSensorState) {
    prevSensorState = tempSensor.state();
    Serial.printf("[%8lu ms] SENSOR state -> %s\n", static_cast<unsigned long>(now),
                  prevSensorState == SensorState::OK     ? "OK"
                  : prevSensorState == SensorState::FAULT ? "FAULT"
                                                          : "INITIALIZING");
  }
  if (alarms.activeMask() != prevAlarmMask) {
    prevAlarmMask = alarms.activeMask();
    char text[40];
    alarmListToString(prevAlarmMask, text, sizeof(text));
    Serial.printf("[%8lu ms] ALARMS -> %s (level %s)\n", static_cast<unsigned long>(now),
                  text, levelName(alarms.level()));
  }
}

static void logStatus(uint32_t now) {
  if (static_cast<int32_t>(now - nextLogMs) < 0) return;
  nextLogMs = now + Config::LOG_INTERVAL_MS;
  char text[40];
  alarmListToString(alarms.activeMask(), text, sizeof(text));
  if (tempSensor.isValid()) {
    Serial.printf("T=%.1fC H=%.0f%% | door=%s (open %lus) | cooling=%s | alarms=%s\n",
                  tempSensor.temperature(), tempSensor.humidity(),
                  door.isOpen() ? "OPEN" : "closed",
                  static_cast<unsigned long>(door.openDurationMs(now) / 1000),
                  cooling.isOn() ? "ON" : "OFF", text);
  } else {
    Serial.printf("T=--- (sensor %s, %u bad reads) | door=%s | cooling=%s | alarms=%s\n",
                  tempSensor.state() == SensorState::FAULT ? "FAULT" : "starting",
                  tempSensor.failCount(), door.isOpen() ? "OPEN" : "closed",
                  cooling.isOn() ? "ON" : "OFF", text);
  }
}

void setup() {
  Serial.begin(Config::SERIAL_BAUD);
  Serial.println();
  Serial.println(F("=== S.C.C.S. - Smart Cold Chain & Storage Monitoring System ==="));
  Serial.printf("Normal range %.1f..%.1f C | cooling ON > %.1f, OFF <= %.1f | door timeout %lu s\n",
                Config::TEMP_MIN, Config::TEMP_MAX, Config::COOLING_ON_TEMP,
                Config::COOLING_OFF_TEMP,
                static_cast<unsigned long>(Config::DOOR_OPEN_TIMEOUT_MS / 1000));

  const uint32_t now = millis();
  alarms.begin();
  cooling.begin();
  tempSensor.begin();
  door.begin(now);
  display.begin();

  prevDoorOpen = door.isOpen();
}

void loop() {
  const uint32_t now = millis();

  tempSensor.update(now);
  door.update(now);

  cooling.update(tempSensor.state(), tempSensor.temperature());
  alarms.evaluate(now, tempSensor.state(), tempSensor.temperature(),
                  door.isOpen(), door.isOpenTooLong(now));

  alarms.update(now);

  DisplayData data;
  data.sensorState = tempSensor.state();
  data.temperature = tempSensor.temperature();
  data.humidity    = tempSensor.humidity();
  data.doorOpen    = door.isOpen();
  data.coolingOn   = cooling.isOn();
  data.alarmMask   = alarms.activeMask();
  display.update(now, data);

  // 4. Report
  logEvents(now);
  logStatus(now);
}

#pragma once
#include <Arduino.h>
#include "Config.h"
#include "TemperatureSensor.h"

// Bit flags: several can be set at once.
enum AlarmCode : uint8_t {
  ALARM_NONE          = 0,
  ALARM_SENSOR_FAULT  = 1 << 0,
  ALARM_TEMP_CRITICAL = 1 << 1,
  ALARM_TEMP_HIGH     = 1 << 2,
  ALARM_TEMP_LOW      = 1 << 3,
  ALARM_DOOR          = 1 << 4
};

enum class AlarmLevel : uint8_t { NONE, WARNING, CRITICAL };

class AlarmSystem {
 public:
  AlarmSystem(uint8_t redPin, uint8_t greenPin, uint8_t buzzerPin)
      : _redPin(redPin), _greenPin(greenPin), _buzzerPin(buzzerPin) {}

  void begin() {
    pinMode(_redPin, OUTPUT);
    pinMode(_greenPin, OUTPUT);
    pinMode(_buzzerPin, OUTPUT);
    digitalWrite(_redPin, LOW);
    digitalWrite(_greenPin, LOW);
    setBuzzer(false);
  }

  /** Step 1 - decide which alarms are active (call every loop). */
  void evaluate(uint32_t now, SensorState sensorState, float temperature,
                bool doorOpen, bool doorTimeout) {
    _doorOpen = doorOpen;

    if (sensorState == SensorState::OK) {
      evaluateTemperature(now, temperature);
    } else {
      clearTemperatureState();  // no valid temperature -> no temperature alarm
    }

    uint8_t mask = ALARM_NONE;
    if (sensorState == SensorState::FAULT) mask |= ALARM_SENSOR_FAULT;
    if (_critHigh || _critLow) {
      mask |= ALARM_TEMP_CRITICAL;  // supersedes the plain HIGH / LOW warning
    } else {
      if (_high) mask |= ALARM_TEMP_HIGH;
      if (_low)  mask |= ALARM_TEMP_LOW;
    }
    if (doorTimeout) mask |= ALARM_DOOR;
    _mask = mask;

    if (mask & (ALARM_SENSOR_FAULT | ALARM_TEMP_CRITICAL)) _level = AlarmLevel::CRITICAL;
    else if (mask != ALARM_NONE)                            _level = AlarmLevel::WARNING;
    else                                                    _level = AlarmLevel::NONE;
  }

  /** Step 2 - drive LEDs and buzzer according to the current level (every loop). */
  void update(uint32_t now) {
    bool red = false, green = false, buzzer = false;

    switch (_level) {
      case AlarmLevel::CRITICAL:
        red = true;
        buzzer = true;
        break;
      case AlarmLevel::WARNING:
        if (_mask & (ALARM_TEMP_HIGH | ALARM_TEMP_LOW)) {
          red = phaseOn(now, Config::TEMP_BLINK_ON_MS, Config::TEMP_BLINK_OFF_MS);
        } else {  // door alarm only
          red = phaseOn(now, Config::DOOR_BLINK_ON_MS, Config::DOOR_BLINK_OFF_MS);
        }
        buzzer = red;  // the buzzer follows the red LED
        break;
      case AlarmLevel::NONE:
      default:
        green = _doorOpen ? phaseOn(now, Config::DOOR_PENDING_BLINK_MS,
                                    Config::DOOR_PENDING_BLINK_MS)
                          : true;
        break;
    }

    digitalWrite(_redPin, red ? HIGH : LOW);
    digitalWrite(_greenPin, green ? HIGH : LOW);
    setBuzzer(buzzer);
  }

  uint8_t    activeMask() const { return _mask; }
  AlarmLevel level() const { return _level; }
  bool       isActive(AlarmCode code) const { return (_mask & code) != 0; }
  bool       buzzerOn() const { return _buzzerOn; }

  /** Name of one alarm (max 4 characters, for the LCD and the serial log). */
  static const char *shortName(AlarmCode code) {
    switch (code) {
      case ALARM_SENSOR_FAULT:  return "SENS";
      case ALARM_TEMP_CRITICAL: return "CRIT";
      case ALARM_TEMP_HIGH:     return "HIGH";
      case ALARM_TEMP_LOW:      return "LOW ";
      case ALARM_DOOR:          return "DOOR";
      default:                  return "OK  ";
    }
  }

  /** Active alarms ordered by priority (highest first). Returns how many. */
  static uint8_t listActive(uint8_t mask, AlarmCode out[5]) {
    static const AlarmCode order[5] = {ALARM_SENSOR_FAULT, ALARM_TEMP_CRITICAL,
                                       ALARM_TEMP_HIGH, ALARM_TEMP_LOW, ALARM_DOOR};
    uint8_t n = 0;
    for (uint8_t i = 0; i < 5; i++) {
      if (mask & order[i]) out[n++] = order[i];
    }
    return n;
  }

 private:
  /** Temperature alarms with hysteresis and a delay before WARNING. */
  void evaluateTemperature(uint32_t now, float t) {
    const float h = Config::ALARM_HYSTERESIS;

    // --- critical limits: immediate, cleared with hysteresis ---
    if (!_critHigh && t >= Config::TEMP_CRITICAL_HIGH) _critHigh = true;
    else if (_critHigh && t < Config::TEMP_CRITICAL_HIGH - h) _critHigh = false;

    if (!_critLow && t <= Config::TEMP_CRITICAL_LOW) _critLow = true;
    else if (_critLow && t > Config::TEMP_CRITICAL_LOW + h) _critLow = false;

    // --- too warm: must last TEMP_ALARM_DELAY_MS (cooling needs time to act) ---
    if (t > Config::TEMP_MAX) {
      if (!_highPending) { _highPending = true; _highSinceMs = now; }
      if (!_high && (now - _highSinceMs) >= Config::TEMP_ALARM_DELAY_MS) _high = true;
    } else {
      _highPending = false;
      if (t <= Config::TEMP_MAX - h) _high = false;
    }

    // --- too cold ---
    if (t < Config::TEMP_MIN) {
      if (!_lowPending) { _lowPending = true; _lowSinceMs = now; }
      if (!_low && (now - _lowSinceMs) >= Config::TEMP_ALARM_DELAY_MS) _low = true;
    } else {
      _lowPending = false;
      if (t >= Config::TEMP_MIN + h) _low = false;
    }
  }

  void clearTemperatureState() {
    _critHigh = _critLow = _high = _low = false;
    _highPending = _lowPending = false;
  }

  /** Square-wave helper: true during the "on" part of a repeating on/off cycle. */
  static bool phaseOn(uint32_t now, uint32_t onMs, uint32_t offMs) {
    return (now % (onMs + offMs)) < onMs;
  }

  void setBuzzer(bool on) {
    if (on == _buzzerOn) return;  // touch the hardware only on change
    _buzzerOn = on;
    if (on) tone(_buzzerPin, Config::BUZZER_FREQUENCY_HZ);
    else    noTone(_buzzerPin);
  }

  uint8_t _redPin, _greenPin, _buzzerPin;

  bool     _critHigh = false, _critLow = false;
  bool     _high = false, _low = false;
  bool     _highPending = false, _lowPending = false;
  uint32_t _highSinceMs = 0, _lowSinceMs = 0;

  bool       _doorOpen = false;
  bool       _buzzerOn = false;
  uint8_t    _mask  = ALARM_NONE;
  AlarmLevel _level = AlarmLevel::NONE;
};

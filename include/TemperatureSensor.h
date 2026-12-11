#pragma once
#include <Arduino.h>
#include <DHT.h>
#include <math.h>
#include "Config.h"

enum class SensorState : uint8_t {
  INITIALIZING,  // no valid reading yet (start-up)
  OK,            // temperature and humidity are valid
  FAULT          // too many consecutive failed readings
};

class TemperatureSensor {
 public:
  TemperatureSensor(uint8_t dataPin, uint8_t faultSwitchPin)
      : _dht(dataPin, DHT22), _faultSwitchPin(faultSwitchPin) {}

  void begin() {
    pinMode(_faultSwitchPin, INPUT_PULLUP);
    _dht.begin();
    _nextReadMs = millis() + 1000;  // DHT22 needs ~1 s after power-up
  }

  /** Call every loop(). Returns true when a new reading attempt was made. */
  bool update(uint32_t now) {
    if (static_cast<int32_t>(now - _nextReadMs) < 0) return false;  // not yet
    _nextReadMs = now + Config::SENSOR_READ_INTERVAL_MS;

    float t = NAN;
    float h = NAN;
    if (readValidated(t, h)) {
      _temperature = t;
      _humidity    = h;
      _failCount   = 0;
      _state       = SensorState::OK;
    } else {
      if (_failCount < 255) _failCount++;
      if (_failCount >= Config::SENSOR_FAIL_LIMIT) _state = SensorState::FAULT;
    }
    return true;
  }

  SensorState state() const { return _state; }
  bool  isValid() const { return _state == SensorState::OK; }
  float temperature() const { return _temperature; }
  float humidity() const { return _humidity; }
  uint8_t failCount() const { return _failCount; }

 private:
  /** One validated read. Returns false on any problem. */
  bool readValidated(float &t, float &h) {
    // Simulated fault (Wokwi): behave as if the sensor did not answer.
    if (digitalRead(_faultSwitchPin) == Config::FAULT_SWITCH_ACTIVE_LEVEL) return false;

    t = _dht.readTemperature();
    h = _dht.readHumidity();
    if (isnan(t) || isnan(h)) return false;
    if (t < Config::SENSOR_TEMP_RANGE_MIN || t > Config::SENSOR_TEMP_RANGE_MAX) return false;
    if (h < 0.0f || h > 100.0f) return false;
    return true;
  }

  DHT         _dht;
  uint8_t     _faultSwitchPin;
  SensorState _state       = SensorState::INITIALIZING;
  float       _temperature = NAN;
  float       _humidity    = NAN;
  uint8_t     _failCount   = 0;
  uint32_t    _nextReadMs  = 0;
};

#pragma once
#include <Arduino.h>
#include "Config.h"
#include "TemperatureSensor.h"

class CoolingSystem {
 public:
  explicit CoolingSystem(uint8_t relayPin) : _pin(relayPin) {}

  void begin() {
    pinMode(_pin, OUTPUT);
    apply(false);  // always start with the compressor off
  }

  void update(SensorState state, float temperature) {
    switch (state) {
      case SensorState::FAULT:
        apply(Config::COOLING_ON_SENSOR_FAULT);
        break;
      case SensorState::OK:
        if (temperature > Config::COOLING_ON_TEMP)        apply(true);
        else if (temperature <= Config::COOLING_OFF_TEMP) apply(false);
        // else: inside the hysteresis band -> do nothing
        break;
      case SensorState::INITIALIZING:
      default:
        break;
    }
  }

  bool isOn() const { return _on; }

 private:
  void apply(bool on) {
    _on = on;
    const uint8_t inactive = (Config::RELAY_ACTIVE_LEVEL == HIGH) ? LOW : HIGH;
    digitalWrite(_pin, on ? Config::RELAY_ACTIVE_LEVEL : inactive);
  }

  uint8_t _pin;
  bool    _on = false;
};

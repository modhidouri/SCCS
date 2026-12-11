#pragma once
#include <Arduino.h>
#include "Config.h"

class DoorSensor {
 public:
  explicit DoorSensor(uint8_t pin) : _pin(pin) {}

  void begin(uint32_t now) {
    pinMode(_pin, INPUT_PULLUP);
    _lastRaw     = digitalRead(_pin);
    _rawChangeMs = now;
    _stable      = _lastRaw;
    _isOpen      = (_stable == Config::DOOR_OPEN_LEVEL);
    _openSinceMs = now;
  }

  /** Call every loop(). */
  void update(uint32_t now) {
    const uint8_t raw = digitalRead(_pin);
    if (raw != _lastRaw) {          
      _lastRaw     = raw;
      _rawChangeMs = now;
    }
    if (raw != _stable && (now - _rawChangeMs) >= Config::DOOR_DEBOUNCE_MS) {
      _stable = raw;
      const bool nowOpen = (_stable == Config::DOOR_OPEN_LEVEL);
      if (nowOpen && !_isOpen) _openSinceMs = now;  // start timing
      _isOpen = nowOpen;                            // closing resets the timer implicitly
    }
  }

  bool isOpen() const { return _isOpen; }

  uint32_t openDurationMs(uint32_t now) const { return _isOpen ? (now - _openSinceMs) : 0; }

  bool isOpenTooLong(uint32_t now) const {
    return _isOpen && (now - _openSinceMs) >= Config::DOOR_OPEN_TIMEOUT_MS;
  }

 private:
  uint8_t  _pin;
  uint8_t  _lastRaw     = HIGH;
  uint8_t  _stable      = HIGH;
  bool     _isOpen      = false;
  uint32_t _rawChangeMs = 0;
  uint32_t _openSinceMs = 0;
};

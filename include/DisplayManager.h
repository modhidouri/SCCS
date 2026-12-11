#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <stdio.h>
#include <string.h>
#include "Config.h"
#include "AlarmSystem.h"
#include "TemperatureSensor.h"

struct DisplayData {
  SensorState sensorState;
  float       temperature;
  float       humidity;
  bool        doorOpen;
  bool        coolingOn;
  uint8_t     alarmMask;
};

class DisplayManager {
 public:
  DisplayManager()
      : _lcd(Config::LCD_I2C_ADDRESS, Config::LCD_COLUMNS, Config::LCD_ROWS) {}

  void begin() {
    Wire.begin(Config::PIN_I2C_SDA, Config::PIN_I2C_SCL);
    _lcd.init();
    _lcd.backlight();
    _lcd.clear();
  }

  void update(uint32_t now, const DisplayData &d) {
    if (static_cast<int32_t>(now - _nextRefreshMs) < 0) return;
    _nextRefreshMs = now + Config::LCD_REFRESH_MS;

    char row0[Config::LCD_COLUMNS + 1];
    char row1[Config::LCD_COLUMNS + 1];
    buildRow0(d, row0);
    buildRow1(now, d, row1);
    writeIfChanged(0, row0);
    writeIfChanged(1, row1);
  }

 private:
  void buildRow0(const DisplayData &d, char *out) const {
    char line[40];
    if (d.sensorState == SensorState::OK) {
      snprintf(line, sizeof(line), "T:%5.1fC H:%3.0f%%", d.temperature, d.humidity);
    } else if (d.sensorState == SensorState::FAULT) {
      snprintf(line, sizeof(line), "T: --.-C H: --%%");
    } else {
      snprintf(line, sizeof(line), "S.C.C.S. Booting");
    }
    padTo16(line, out);
  }

  void buildRow1(uint32_t now, const DisplayData &d, char *out) const {
    if (d.sensorState == SensorState::INITIALIZING && d.alarmMask == ALARM_NONE) {
      padTo16("Reading sensor..", out);
      return;
    }
    AlarmCode list[5];
    const uint8_t n = AlarmSystem::listActive(d.alarmMask, list);
    const char *alarmText = "OK  ";
    if (n > 0) {
      const uint8_t idx = (now / Config::LCD_ALARM_ROTATE_MS) % n;
      alarmText = AlarmSystem::shortName(list[idx]);
    }
    char line[40];
    snprintf(line, sizeof(line), "D:%s C:%s %s", d.doorOpen ? "OPN" : "CLS",
             d.coolingOn ? "ON " : "OFF", alarmText);
    padTo16(line, out);
  }

  static void padTo16(const char *in, char *out) {
    uint8_t i = 0;
    for (; i < Config::LCD_COLUMNS && in[i] != '\0'; i++) out[i] = in[i];
    for (; i < Config::LCD_COLUMNS; i++) out[i] = ' ';
    out[Config::LCD_COLUMNS] = '\0';
  }

  void writeIfChanged(uint8_t row, const char *text) {
    if (strncmp(_shown[row], text, Config::LCD_COLUMNS) == 0) return;
    _lcd.setCursor(0, row);
    _lcd.print(text);
    memcpy(_shown[row], text, Config::LCD_COLUMNS + 1);
  }

  LiquidCrystal_I2C _lcd;
  char     _shown[Config::LCD_ROWS][Config::LCD_COLUMNS + 1] = {};
  uint32_t _nextRefreshMs = 0;
};

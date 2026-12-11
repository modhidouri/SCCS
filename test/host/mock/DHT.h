// Host mock of Adafruit DHT: returns whatever the test sets.
#pragma once
#include <Arduino.h>
#define DHT22 22
extern float g_dhtTemp, g_dhtHum;
class DHT {
 public:
  DHT(uint8_t, uint8_t, uint8_t = 6) {}
  void begin() {}
  float readTemperature() { return g_dhtTemp; }
  float readHumidity() { return g_dhtHum; }
};

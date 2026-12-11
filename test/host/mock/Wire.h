#pragma once
#include <Arduino.h>
class TwoWire { public:
  void begin(){} void begin(int,int){} void beginTransmission(uint8_t){} uint8_t endTransmission(){return 0;}
  size_t write(uint8_t){return 1;} size_t write(const uint8_t*,size_t){return 0;} };
extern TwoWire Wire;

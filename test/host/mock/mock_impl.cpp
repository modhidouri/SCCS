#include <Arduino.h>
#include <Wire.h>
#include "DHT.h"
#include "LiquidCrystal_I2C.h"
uint32_t g_now = 0;
int  g_pin[64];
int  g_mode[64];
int  g_toneFreq[64];
int  g_relayWrites = 0;
float g_dhtTemp = 5.0f, g_dhtHum = 60.0f;
char g_lcd[2][17];
int  g_lcdWrites = 0, g_lcdClears = 0;
HardwareSerial Serial;
TwoWire Wire;
uint32_t millis() { return g_now; }
void pinMode(uint8_t p, uint8_t m) { g_mode[p] = m; }
int  digitalRead(uint8_t p) { return g_pin[p]; }
void digitalWrite(uint8_t p, uint8_t v) { if (p == 26 && g_pin[p] != v) g_relayWrites++; g_pin[p] = v; }
void tone(uint8_t p, unsigned int f) { g_toneFreq[p] = f; g_pin[p] = 1; }
void noTone(uint8_t p) { g_toneFreq[p] = 0; g_pin[p] = 0; }

#pragma once
#include <Arduino.h>

namespace Config {


constexpr uint8_t PIN_DHT          = 4;   // DHT22 data
constexpr uint8_t PIN_I2C_SDA      = 21;  // LCD I2C data
constexpr uint8_t PIN_I2C_SCL      = 22;  // LCD I2C clock
constexpr uint8_t PIN_DOOR         = 27;  // Door reed switch (to GND = closed)
constexpr uint8_t PIN_SENSOR_FAULT = 13;  // Fault-injection switch (to GND = fault)
constexpr uint8_t PIN_RELAY        = 26;  // Relay IN (refrigeration unit)
constexpr uint8_t PIN_BUZZER       = 25;  // Buzzer
constexpr uint8_t PIN_LED_RED      = 32;  // Red LED   (alarm)
constexpr uint8_t PIN_LED_GREEN    = 33;  // Green LED (normal)


constexpr uint8_t  LCD_I2C_ADDRESS     = 0x27;
constexpr uint8_t  LCD_COLUMNS         = 16;
constexpr uint8_t  LCD_ROWS            = 2;
constexpr uint32_t LCD_REFRESH_MS      = 250;   // how often we *check* for changes
constexpr uint32_t LCD_ALARM_ROTATE_MS = 1500;  // rotation period when several alarms


constexpr float TEMP_MIN           = 2.0f;   // lower limit of the normal range
constexpr float TEMP_MAX           = 8.0f;   // upper limit of the normal range
constexpr float TEMP_CRITICAL_LOW  = -2.0f;  // critical: goods freezing
constexpr float TEMP_CRITICAL_HIGH = 12.0f;  // critical: goods spoiling


constexpr float COOLING_ON_TEMP    = TEMP_MAX;
constexpr float COOLING_OFF_TEMP   = TEMP_MIN;

constexpr float ALARM_HYSTERESIS   = 0.5f;


constexpr uint32_t SENSOR_READ_INTERVAL_MS = 2000;   // DHT22 needs >= 2 s
constexpr uint32_t TEMP_ALARM_DELAY_MS     = 5000;   // out-of-range time before WARNING
                                                     // (critical alarms are immediate)
constexpr uint32_t DOOR_DEBOUNCE_MS        = 50;
constexpr uint32_t DOOR_OPEN_TIMEOUT_MS    = 10000;  // demo value (e.g. 60000 in real life)
constexpr uint8_t  SENSOR_FAIL_LIMIT       = 3;      // consecutive bad reads => sensor fault

constexpr float SENSOR_TEMP_RANGE_MIN = -40.0f;
constexpr float SENSOR_TEMP_RANGE_MAX = 80.0f;


constexpr bool COOLING_ON_SENSOR_FAULT = true;


constexpr uint8_t RELAY_ACTIVE_LEVEL        = HIGH;  // Wokwi relay: HIGH = energised
constexpr uint8_t DOOR_OPEN_LEVEL           = HIGH;  // INPUT_PULLUP: switch open => HIGH => door open
constexpr uint8_t FAULT_SWITCH_ACTIVE_LEVEL = LOW;   // switch to GND => simulated sensor fault


constexpr uint32_t TEMP_BLINK_ON_MS      = 250;   // temperature WARNING: fast blink
constexpr uint32_t TEMP_BLINK_OFF_MS     = 250;
constexpr uint32_t DOOR_BLINK_ON_MS      = 300;   // door alarm: slow, short beeps
constexpr uint32_t DOOR_BLINK_OFF_MS     = 1200;
constexpr uint32_t DOOR_PENDING_BLINK_MS = 500;   // green blink while door open (no alarm yet)
constexpr uint16_t BUZZER_FREQUENCY_HZ   = 2000;


constexpr unsigned long SERIAL_BAUD   = 115200;
constexpr uint32_t      LOG_INTERVAL_MS = 2000;

}  
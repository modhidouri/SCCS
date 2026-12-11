# S.C.C.S. - Smart Cold Chain & Storage Monitoring System

ESP32 + Arduino framework (C++), PlatformIO project, simulated in Wokwi.
2GII - Mini-projet systemes programmables - 2026-2027.

> **Honest status (read first)**
>
> | Item | Status |
> |---|---|
> | Source code, `platformio.ini`, `diagram.json`, `wokwi.toml` | Written |
> | Syntax / warnings check (`-Wall -Wextra`) of all code against the **real** DHT and LiquidCrystal_I2C headers | Done, 0 errors, 0 warnings |
> | Control-logic simulation on a PC (real `main.cpp` + headers, mocked hardware, virtual clock) | **51/51 checks pass** |
> | **PlatformIO build for the ESP32** (`pio run`) | **NOT DONE** - the ESP32 toolchain could not be downloaded in my environment. You must run it (step 1 below). |
> | **Wokwi simulation** (circuit wiring, LCD, buzzer, switches) | **NOT RUN** - I cannot run Wokwi. `diagram.json` is unverified. No public link exists. |
>
> Every "Wokwi" test below is marked **NOT RUN** until you run it and fill in the result.

---

## 1. Quick start

1. Install VS Code, the **PlatformIO IDE** extension and the **Wokwi for VS Code** extension (free licence key: `F1` -> *Wokwi: Request a New License*).
2. Open the `SCCS` folder in VS Code (File -> Open Folder).
3. Build: click the PlatformIO check mark, or run `pio run`. PlatformIO downloads the ESP32 platform (pinned `espressif32@6.9.0`) and the 3 libraries automatically. Expected output ends with `SUCCESS` and creates `.pio/build/esp32dev/firmware.bin` and `firmware.elf`.
4. Simulate: press `F1` -> **Wokwi: Start Simulator**. `wokwi.toml` already points to the firmware built in step 3.
5. (Alternative, no VS Code) On wokwi.com create an *ESP32* project, paste `diagram.json`, copy the files of `include/` and `src/main.cpp`, and add a `libraries.txt` containing:
   `DHT sensor library`, `Adafruit Unified Sensor`, `LiquidCrystal I2C`.
6. Optional PC-only logic test (needs just `g++`): `bash test/host/run_tests.sh`

If `pio run` reports an error, send me the exact message and I will fix it.

## 2. What the system does

| Function | Behaviour |
|---|---|
| Temperature | DHT22 read every 2 s, every reading validated (NaN, plausible range). Normal range 2.0 to 8.0 C. |
| Cooling | Relay ON when T > 8.0 C, OFF when T <= 2.0 C, unchanged in between (hysteresis band 6 C). |
| Door | Reed switch with 50 ms debounce. Open time measured with `millis()`, alarm after 10 s, timer reset when the door closes. |
| Alarms | Five independent alarms, several can be active together; pattern follows the highest priority. |
| LCD | Temperature, humidity, door, cooling, alarm. Rows rewritten only when their text changes. |
| Sensor failure | 3 consecutive bad reads -> FAULT: critical alarm, relay forced ON (fail-safe), auto-recovery. |

### Alarm priority and outputs

| Priority | Alarm | Condition | LCD | Red LED | Buzzer |
|---|---|---|---|---|---|
| 1 critical | Sensor fault | 3 bad reads in a row | `SENS` | steady | continuous |
| 1 critical | Critical temperature | T >= 12.0 C or T <= -2.0 C (immediate) | `CRIT` | steady | continuous |
| 2 warning | Temperature high | T > 8.0 C for 5 s | `HIGH` | fast blink (250/250 ms) | beeps with LED |
| 2 warning | Temperature low | T < 2.0 C for 5 s | `LOW` | fast blink | beeps with LED |
| 3 warning | Door open too long | door open >= 10 s | `DOOR` | slow short blink (300 ms every 1.5 s) | beeps with LED |
| none | Normal | - | `OK` | off | off |

* **Green LED**: steady = everything normal; blinking = door open but timeout not reached; off = any alarm.
* With several alarms the LCD alarm field **rotates** through all of them every 1.5 s (highest priority first).
* Alarms clear automatically when the cause disappears, with a 0.5 C hysteresis on temperature alarms.
* Critical alarms are immediate; HIGH/LOW wait 5 s so the cooling has time to act and short spikes do not alarm.

### LCD layout

```
T:  5.2C H: 45%        row 0: temperature, humidity  ("T: --.-C H: --%" if no valid reading)
D:CLS C:OFF OK         row 1: Door CLS/OPN, Cooling ON/OFF, alarm (OK/HIGH/LOW/CRIT/DOOR/SENS)
```

## 3. Hardware and GPIO map

| Component (Wokwi part) | Pin | ESP32 GPIO | Notes |
|---|---|---|---|
| DHT22 (`wokwi-dht22`) | SDA | **GPIO 4** | VCC 3V3, GND |
| LCD 16x2 I2C (`wokwi-lcd1602`, `pins: i2c`) | SDA | **GPIO 21** | address 0x27, VCC = VIN (5 V) |
| | SCL | **GPIO 22** | |
| Door switch (`wokwi-slide-switch` standing in for a reed switch) | common | **GPIO 27** | internal pull-up, to GND = door closed |
| Sensor-fault switch (`wokwi-slide-switch`) | common | **GPIO 13** | internal pull-up, to GND = simulated fault |
| Relay module (`wokwi-relay-module`) | IN | **GPIO 26** | active HIGH, VCC = VIN |
| Buzzer (`wokwi-buzzer`) | + | **GPIO 25** | driven with `tone()` at 2 kHz |
| Red LED + 220 ohm (`wokwi-led`, `wokwi-resistor`) | anode via R | **GPIO 32** | cathode to GND |
| Green LED + 220 ohm | anode via R | **GPIO 33** | cathode to GND |

The boot-strapping pins GPIO 0, 2, 5, 12 and 15 are not used. GPIO 34-39 (input only) are not needed.
The fault switch is the only "extra" component: a DHT22 cannot be unplugged in Wokwi, so it is needed to test sensor failure.

## 4. Software architecture

```
SCCS/
├── platformio.ini        board esp32dev, Arduino, pinned platform + 3 libraries
├── wokwi.toml            firmware/elf paths used by the Wokwi extension
├── diagram.json          circuit (GPIOs identical to Config.h)
├── src/main.cpp          wires modules together: inputs -> decisions -> outputs -> logs
├── include/
│   ├── Config.h              ALL pins, thresholds and timings
│   ├── TemperatureSensor.h   DHT22 read, validation, fault detection, fault injection
│   ├── DoorSensor.h          debounce, open-time measurement, timeout
│   ├── CoolingSystem.h       relay + hysteresis + fail-safe
│   ├── AlarmSystem.h         alarm detection, priority, LEDs, buzzer
│   └── DisplayManager.h      LCD rendering, anti-flicker, alarm rotation
└── test/host/            PC simulation (mocks + 51 scenario checks), not part of the firmware
```

Design decisions:
* **Non-blocking**: no `delay()` anywhere. Every timer compares `millis()` with a stored deadline using unsigned subtraction, which stays correct when `millis()` wraps after 49.7 days (tested).
* **Separation**: sensors only measure, `CoolingSystem` and `AlarmSystem` only decide/act, `main.cpp` only connects them.
* **Fail-safe**: on sensor failure the compressor keeps running, to protect goods (`COOLING_ON_SENSOR_FAULT`; set to `false` if the assignment wants the opposite).
* **Door wiring**: reed switch to GND with pull-up, so a cut wire reads as "open" (safe side).
* **Header-only classes** keep the project small and easy to read for a 2GII student.

## 5. Configuration (`include/Config.h`)

| Parameter | Default | Meaning |
|---|---|---|
| `TEMP_MIN` / `TEMP_MAX` | 2.0 / 8.0 C | normal range (LOW / HIGH alarms outside) |
| `COOLING_ON_TEMP` / `COOLING_OFF_TEMP` | 8.0 / 2.0 C | hysteresis: ON above, OFF at or below |
| `TEMP_CRITICAL_HIGH` / `_LOW` | 12.0 / -2.0 C | critical limits (immediate) |
| `ALARM_HYSTERESIS` | 0.5 C | margin before an alarm clears |
| `TEMP_ALARM_DELAY_MS` | 5000 | time out of range before HIGH/LOW |
| `DOOR_OPEN_TIMEOUT_MS` | 10000 | door open time before alarm (demo value) |
| `DOOR_DEBOUNCE_MS` | 50 | debounce time |
| `SENSOR_READ_INTERVAL_MS` | 2000 | DHT22 period (do not go below 2000) |
| `SENSOR_FAIL_LIMIT` | 3 | bad reads in a row before FAULT |
| `COOLING_ON_SENSOR_FAULT` | true | relay state when the sensor is lost |
| `BUZZER_FREQUENCY_HZ` | 2000 | alarm tone |
| `LCD_I2C_ADDRESS` | 0x27 | LCD address |

## 6. Assumptions (the prompt gave no numbers)

* Cold-room range 2-8 C (typical food/pharma cold chain); critical limits 12 C and -2 C.
* "Deactivate cooling when the temperature reaches the lower threshold" -> OFF at T <= 2.0 C, so the hysteresis band is the whole 2-8 C range.
* Door timeout is 10 s only to make demos short.
* DHT22, I2C LCD, relay, buzzer and the two LEDs as listed in the brief.
* A slide switch represents the reed switch (Wokwi has no reed switch part).

## 7. How to run the scenarios in Wokwi (to be executed by you)

Controls: **click the DHT22** to open its temperature/humidity sliders; **click a slide switch** to toggle it. Serial Monitor shows a log (status every 2 s plus events).

| Switch | Left (default) | Right |
|---|---|---|
| Door switch (pin 2 -> GPIO 27, pin 1 -> GND) | door **closed** | door **open** |
| Fault switch (pin 2 -> GPIO 13, pin 3 -> GND) | normal | sensor **fault** |

(If the left/right meaning is the other way round in your Wokwi version, simply flip the two connections `swDoor:1`<->`swDoor:3` and `swFault:3`<->`swFault:1` in `diagram.json`.)

The simulated room does **not** cool down by itself: you move the temperature slider yourself to imitate the effect of the cooling.

| # | Scenario | Initial conditions | Do this | Expected result |
|---|---|---|---|---|
| W1 | Normal | slider 5 C, door closed | start | Green steady, relay off, LCD `T:  5.0C H: 60%` / `D:CLS C:OFF OK` |
| W2 | Above max | normal | slider to 9 C | within 2 s relay clicks ON, `C:ON`; after 5 s `HIGH`, red blinks fast, buzzer beeps |
| W3 | Hysteresis | cooling ON | slider 5 C, then 2.5 C, then 2 C | stays ON at 5 and 2.5, OFF at 2.0 |
| W4 | Below min | normal | slider to 1 C | relay OFF, after 5 s `LOW`, red fast blink |
| W5 | Door opened | normal | door switch to open | `D:OPN`, green blinks |
| W6 | Door too long | door just opened | wait 10 s | `DOOR`, red slow blink, short beeps |
| W7 | Door closed after alarm | W6 | door switch to closed | alarm clears, green steady, buzzer stops |
| W8 | Critical temperature | normal | slider to 13 C | `CRIT` immediately, red steady, buzzer continuous |
| W9 | Sensor failure | normal | fault switch on, wait 6 s | `SENS`, LCD `--.-`, red steady, relay ON |
| W10 | Multiple alarms | normal | slider 9 C + door open, wait 12 s | LCD field alternates `HIGH`/`DOOR`, fast-blink pattern |
| W11 | Escalation | W10 | slider to 13 C | `CRIT`+`DOOR` alternate, red steady, buzzer continuous |

## 8. Test results

### 8.1 Wokwi tests - NOT RUN

| # | Scenario | Expected | Actual | Status |
|---|---|---|---|---|
| W1-W11 | see section 7 | see section 7 | *(fill in after running)* | **NOT RUN** |

### 8.2 Compile checks

| Check | Result |
|---|---|
| `pio run` (real ESP32 build) | **NOT RUN** (toolchain download blocked in my environment) |
| `g++ -fsyntax-only -Wall -Wextra` on `src/main.cpp` with the real `DHT.h` v1.4.7 and `LiquidCrystal_I2C.h` v1.1.4 and a mock Arduino core | 0 errors, 0 warnings |
| Library versions in `platformio.ini` exist | DHT 1.4.7, Unified Sensor 1.1.15, LiquidCrystal_I2C 1.1.4 (checked in the GitHub sources; registry lookup not possible) |

### 8.3 PC logic simulation - executed, 51/51 PASS

Method: `test/host/test_sim.cpp` includes the **real** `src/main.cpp` and headers and runs them against mocks of GPIO, DHT22, LCD and `millis()`; a virtual clock advances in 10 ms steps and the tests set the temperature, door and fault inputs, then check relay, LEDs, buzzer, alarm mask and LCD text. This proves the **logic and timing**; it does **not** prove the Wokwi wiring or the real ESP32 build.

| Spec scenario | Checks | Expected | Actual | Status |
|---|---|---|---|---|
| 1. Normal temperature | T01-T04 | cooling off, green, LCD text, no LCD rewrites in steady state | as expected | PASS |
| 2. Above max + cooling ON | T05-T08 | relay ON, alarm only after 5 s, fast blink + buzzer | as expected | PASS |
| 3. Below min | T16-T19 | relay OFF, LOW after 5 s, clears at >= 2.5 C | as expected | PASS |
| 4/5. Door open, open too long | T26-T29 | OPN, green blinks, DOOR alarm at ~10 s, slow beeps | as expected | PASS |
| 6. Door closed after alarm | T30-T34 | alarm clears, timer reset, debounce works | as expected | PASS |
| 7. Cooling activation/deactivation/hysteresis | T09-T15 | ON > 8.0, OFF <= 2.0, no change in band, 2 switchings | as expected | PASS |
| 8. Multiple alarms | T41-T47 | both in mask, priority pattern, LCD rotation, independent clearing | as expected | PASS |
| Critical temperature | T20-T25 | immediate CRIT, steady red, continuous buzzer, hysteresis | as expected | PASS |
| Sensor failure | T35-T40 | FAULT after 3 bad reads, relay ON, auto-recovery | as expected | PASS |
| millis() rollover | R1-R2 | door timer correct across 2^32 | as expected | PASS |

Full list of executed checks:

| ID | Check | Status |
|---|---|---|
| T01 | Boot: relay released, no alarm, LCD shows boot text, sensor INITIALIZING | PASS |
| T02 | Normal 5.0C, door closed: cooling OFF, green steady, red+buzzer off, no alarm | PASS |
| T03 | Normal: LCD text correct (row0 'T:  5.0C H: 60%', row1 'D:CLS C:OFF OK  ') | PASS |
| T04 | LCD anti-flicker: 0 LCD writes and 0 clear() during 20 s of stable state | PASS |
| T05 | T=9.0C (>8): cooling ON after next sensor read | PASS |
| T06 | T=9.0C: no temperature alarm before the 5 s delay (cooling gets time to act) | PASS |
| T07 | T=9.0C for >5 s: TEMP HIGH warning active, level WARNING | PASS |
| T08 | HIGH warning pattern: red fast blink (~50% duty, >=3 pulses), buzzer follows red, green off | PASS |
| T09 | Hysteresis: T=5.0C (inside band) keeps cooling ON; HIGH alarm clears (<=7.5) | PASS |
| T10 | Hysteresis: T=2.5C (still > 2.0) keeps cooling ON | PASS |
| T11 | Hysteresis: T=2.0C (reaches lower threshold) switches cooling OFF | PASS |
| T12 | Hysteresis: T=7.0C after OFF keeps cooling OFF (no rapid cycling) | PASS |
| T13 | Hysteresis: T=8.0C exactly (not > 8.0) keeps cooling OFF | PASS |
| T14 | T=8.1C (>8.0) switches cooling ON again | PASS |
| T15 | Short excursion (<5 s above max) never raised a temperature alarm; relay switched exactly twice (OFF at 2.0C, ON at 8.1C) | PASS |
| T16 | T=1.5C (<2.0): cooling OFF, no alarm yet (delay) | PASS |
| T17 | T=1.5C for >5 s: TEMP LOW warning active, row1 shows LOW | PASS |
| T18 | LOW alarm hysteresis: stays active at 2.4C (clears only at >=2.5C) | PASS |
| T19 | LOW alarm clears at 2.6C | PASS |
| T20 | T=13C (>=12): CRITICAL immediately (no 5 s delay), cooling ON | PASS |
| T21 | CRITICAL pattern: red steady 100%, buzzer continuous at 2000 Hz, green off, plain HIGH suppressed | PASS |
| T22 | CRITICAL hysteresis: still active at 11.7C | PASS |
| T23 | CRITICAL clears at 11.0C (<11.5C) | PASS |
| T24 | T=-3C (<=-2): CRITICAL (too cold) immediately, cooling OFF | PASS |
| T25 | Back to 5.0C: all alarms clear, green steady, buzzer silent | PASS |
| T26 | Door opened: detected, row1 shows OPN, green blinks (pre-alarm), no alarm at 5 s | PASS |
| T27 | Door open ~9 s (< 10 s): still no door alarm | PASS |
| T28 | Door open >10 s: DOOR alarm active, level WARNING | PASS |
| T29 | DOOR pattern: slow short blinks (~20% duty), buzzer follows red, green off | PASS |
| T30 | Door closed after alarm: alarm cleared, timer 0, green steady, buzzer off | PASS |
| T30b | Door closed: LCD row1 updated to 'D:CLS ... OK' | PASS |
| T31 | Timer reset: 6 s + closed + 6 s open = 12 s total but NO alarm (timer restarted) | PASS |
| T32 | Timer reset: alarm raised ~10 s after the LAST opening | PASS |
| T33 | Debounce: 20 ms glitch on the door input is ignored | PASS |
| T34 | Debounce: stable >=50 ms level is accepted | PASS |
| T35 | Sensor fault injected: after 2 bad reads still not declared faulty, no alarm | PASS |
| T36 | Sensor fault after 3 consecutive bad reads: state FAULT, SENS alarm, CRITICAL | PASS |
| T37 | Sensor fault: relay forced ON (fail-safe), LCD shows '--.-' and SENS | PASS |
| T38 | Fault removed: sensor recovers, SENS clears, back to normal (cooling kept by hysteresis) | PASS |
| T39 | Real read failure (DHT returns NaN) also leads to FAULT + SENS alarm | PASS |
| T40 | DHT valid again: fault cleared automatically | PASS |
| T41 | Simultaneous HIGH + DOOR: both active in mask, level WARNING | PASS |
| T42 | HIGH + DOOR: temperature pattern wins (fast blink ~50% duty, higher priority than door) | PASS |
| T43 | HIGH + DOOR: LCD alarm field rotates and shows both alarms | PASS |
| T44 | CRITICAL temp + DOOR: both in mask, red steady, buzzer continuous (critical priority) | PASS |
| T45 | Sensor FAULT + DOOR: mask is exactly SENS+DOOR, still CRITICAL (temp alarms dropped: no valid data) | PASS |
| T46 | Door closed while fault persists: only SENS remains (alarms are independent) | PASS |
| T47 | All problems resolved: no alarm, green steady, buzzer silent | PASS |
| T48 | Cooling finally turns OFF when T<=2.0C after recovery | PASS |
| R1 | millis() rollover: no door alarm 8.9 s after opening (timer survives wrap) | PASS |
| R2 | millis() rollover: door alarm raised ~10 s after opening | PASS |

## 9. Known limitations

* Not verified: real ESP32 build and the Wokwi circuit (see top). Pin names of the Wokwi parts and the left/right meaning of the slide switch are from my knowledge of Wokwi and may need a small fix.
* The Wokwi room does not respond to cooling; temperature is set manually with the slider.
* The DHT22 cannot be unplugged in Wokwi, hence the fault-injection switch (it makes the firmware treat reads as failed; it is not a hardware fault).
* The reed switch is represented by a slide switch.
* No compressor minimum-off time: relay chatter is prevented only by the hysteresis band.
* Between 1 and 2 failed reads the last valid value is kept and displayed (the fault is declared on the 3rd).
* On a real board add a 10 kohm pull-up on the DHT22 data line (bare sensor) and drive a 5 V relay through a transistor/opto-coupled module; the Wokwi relay module hides this.
* Buzzer sound in Wokwi requires the browser/VS Code audio to be enabled.
* This README is technical documentation only; the university report is not included.

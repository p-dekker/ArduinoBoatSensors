# ArduinoBoatSensors

An Arduino MKR WiFi 1010 sketch that reads a BMP280, a DS18B20, and a
Victron BLE battery monitor (e.g. a SmartShunt), and publishes cabin
temperature, atmospheric pressure, outside temperature, and house/engine
battery data onto a boat's NMEA 2000 (CAN) bus via an Arduino MKR CAN Shield.

This is an Arduino **sketchbook**: `arduino-cli` resolves libraries straight
from `libraries/` in this repo, so everything needed to build is vendored
in-tree - no separate library install step.

## Hardware

- Arduino MKR WiFi 1010
- Arduino MKR CAN Shield (MCP2515, 16 MHz crystal; CS on D3, INT on D7),
  wired to the NMEA 2000 backbone
- BMP280 (I2C) - cabin temperature and atmospheric pressure
- DS18B20 (1-Wire, data pin 2 with a 4.7k pull-up) - outside temperature
- A Victron device with Instant Readout via Bluetooth enabled (e.g. a
  SmartShunt) - read over BLE via the MKR's onboard u-blox NINA-W102 module.
  For the engine battery voltage, set the SmartShunt's aux input to
  "Starter battery" in VictronConnect.

## NMEA 2000 messages

| PGN | Content | Source | Period |
|---|---|---|---|
| 130316 instance 1 | Main cabin temperature | BMP280 | 2 s |
| 130316 instance 2 | Outside temperature | DS18B20 | 2 s |
| 130314 | Atmospheric pressure | BMP280 | 2 s |
| 130311 | Cabin temperature + pressure (humidity N/A) | BMP280 | 0.5 s |
| 127508 instance 0 | House battery voltage + current | Victron | 1.5 s |
| 127508 instance 1 | Engine (starter) battery voltage | Victron aux input | 1.5 s |
| 127506 instance 0 | House battery state of charge + time remaining | Victron | 1.5 s |

A value that is stale or not reported goes out as N/A, never as a retained or
zero value.

## Layout

```
ArduinoMKRSensors/ArduinoMKRSensors.ino   the sketch
libraries/Sensor/                         first-party: abstract setup()/loop() contract
libraries/BmpSensor/                      first-party: BMP280 wrapper, : public Sensor
libraries/DsSensor/                       first-party: DS18B20 wrapper, same shape as BmpSensor
libraries/VictronBleSensor/               first-party: Victron BLE battery monitor wrapper, same shape
libraries/{NMEA2000,NMEA2000_mcp,CAN_BUS_Shield-master}/          vendored (CAN_BUS_Shield patched, see below)
libraries/{Adafruit_BMP280_Library,Adafruit_BusIO,Adafruit_Unified_Sensor}/  vendored
libraries/{OneWire,DallasTemperature}/    vendored
libraries/VictronBLE/                     vendored (from a fork adding an Arduino MKR backend)
libraries/{ArduinoBLE,Arduino_SpiNINA}/   vendored
```

Every sensor implements a common `Sensor` interface (`setup()`/`loop()`
only) and is driven generically from an array in the sketch, so adding a
new sensor never requires touching the sketch's `setup()`/`loop()`. See
`CLAUDE.md` for the full design rationale, known gotchas, and what's still
open.

### Local patch to `CAN_BUS_Shield-master`

`mcp_can.cpp` hard-codes a 10 MHz SPI clock. The SAMD21 core rounds that up
to 12 MHz (48 MHz / 4), above the MCP2515's 10 MHz limit, so every register
read is garbled and the bus never opens (`CAN device failed to open`). Line 53
is changed to 8 MHz. If this library is ever re-vendored, re-apply that
one-line change.

## Build & upload

```bash
# Compile (run from the repo root)
arduino-cli compile --fqbn arduino:samd:mkrwifi1010 \
  --libraries ./libraries ArduinoMKRSensors

# List attached boards, then upload
arduino-cli board list
arduino-cli upload -p /dev/cu.usbmodemXXXX \
  --fqbn arduino:samd:mkrwifi1010 ArduinoMKRSensors

# Watch it run - every NMEA 2000 message the node sends is forwarded to
# Serial as a text line (PGN, source, raw data bytes), so this works without
# a live NMEA 2000 bus connected
arduino-cli monitor -p /dev/cu.usbmodemXXXX --config baudrate=115200
```

The sketch waits at most 3 s for a serial monitor at startup, then runs
without one. On the bench with nothing else on the bus, expect
`PGN ... send failed` after a few seconds: CAN frames need another node to
acknowledge them.

## Status

- The Victron sensor is switched off (`const bool VictronEnabled = false` in
  the sketch) until it can be tested against a real SmartShunt. Its MAC and
  encryption key in the sketch are placeholders - fill them in from the
  VictronConnect app first. See `libraries/VictronBleSensor/examples/ReadSensor`
  for a MAC-discovery walkthrough.
- The NMEA 2000 node address isn't persisted across reboots (SAMD has no
  EEPROM). Accepted as-is for this boat's bus layout - see `CLAUDE.md` for
  details.

## License

This repo is licensed under Apache-2.0. The vendored libraries under
`libraries/` carry their own upstream licenses (mostly MIT/LGPL) - check
each library's own `LICENSE` file before reusing it outside this project.

// VictronBleSensor.h - self-updating wrapper around a single Victron BLE
// battery monitor (e.g. a SmartShunt), keeping its latest reading as
// internal state.
//
// Usage:
//
//   #include <VictronBleSensor.h>
//
//   VictronBleSensor sensor("aabbccddeeff", "000102030405060708090a0b0c0d0e0f");
//
//   void setup() {
//     if (!sensor.setup()) {
//       // BLE radio failed to start, or the mac/hexKey was rejected
//     }
//   }
//
//   void loop() {
//     sensor.loop();
//     if (sensor.isValid()) {
//       double v   = sensor.batteryVoltage();        // Volts, main (house) battery
//       double a   = sensor.batteryCurrent();        // Amps, + charging / - discharging
//       double aux = sensor.auxVoltage();            // Volts, starter battery on the aux input
//       double soc = sensor.stateOfCharge();         // percent
//       double ttg = sensor.timeRemainingSeconds();  // seconds
//     }
//   }
//
// Unlike BmpSensor/DsSensor, there is no on-demand read: the underlying
// VictronBLE library only decodes a reading when the monitored device's own
// BLE advertisement arrives (a SmartShunt broadcasts roughly once a second),
// so isValid() stays false until the first one shows up after setup() -
// there is nothing to force or block on to prime it early.
//
// Each value is range-checked on arrival, independently: VictronBLE passes
// Victron's "not available" raw codes through as plain numbers (e.g. a
// voltage of 327.67 V, SOC of 102.3 %, 65535 min to go), so a value outside
// its plausible range is stored as NAN instead. isValid() only says that an
// advertisement arrived recently; a getter can still return NAN for a field
// the device did not report (e.g. auxVoltage() when the aux input is set to
// midpoint or temperature rather than starter battery).
//
// Only one VictronBleSensor may exist at a time: VictronBLE's callback is a
// plain function pointer with no user-data argument, so this class routes
// it through a single static instance pointer.

#ifndef VICTRON_BLE_SENSOR_H
#define VICTRON_BLE_SENSOR_H

#include <Arduino.h>
#include <stdint.h>

#include <Sensor.h>
#include <VictronBLE.h>

class VictronBleSensor : public Sensor {
 public:
  /* isValid() turns false once the last good reading is older than this. */
  static const uint32_t DefaultStaleTimeoutMs = 6500;

  /* mac: 12 hex chars, colons optional. hexKey: 32 hex chars. Both come from
     the VictronConnect app (Settings > Product info > Instant readout via
     Bluetooth > Encryption key). */
  VictronBleSensor(const char* mac, const char* hexKey, const char* name = "Victron",
                    uint32_t staleTimeoutMs = DefaultStaleTimeoutMs);

  /* Starts the BLE radio and registers the device. Returns false if the
     radio failed to start or mac/hexKey was rejected (wrong length). */
  bool setup() override;

  /* Call every pass through the sketch's loop(). Non-blocking: just pumps
     VictronBLE's scan/advertisement handling. */
  void loop() override;

  /* Store one decoded battery-monitor reading, range-checking each field.
     Normally called from the BLE callback; public so the range checks can be
     exercised without a real device. */
  void update(const VictronBatteryData& data);

  /* True if a reading arrived within the stale timeout. */
  bool isValid() const;

  /* Main (house) battery voltage, Volts. NAN when !isValid() or not reported. */
  double batteryVoltage() const;

  /* Main battery current, Amps: positive while charging, negative while
     discharging. NAN when !isValid() or not reported. */
  double batteryCurrent() const;

  /* Aux input voltage, Volts - the starter battery when the device's aux
     input is configured as "Starter battery". NAN when !isValid() or when
     the aux input is in another mode. */
  double auxVoltage() const;

  /* State of charge, percent (0-100). NAN when !isValid() or not reported. */
  double stateOfCharge() const;

  /* Time remaining at the current draw, seconds. NAN when !isValid() or not
     reported (Victron also reports it as unavailable while charging). */
  double timeRemainingSeconds() const;

  /* Diagnostics. */
  uint32_t goodReadings() const { return _goodReadings; }

 private:
  static void onData(const VictronDevice* device);

  // Return v if it is within [min, max], NAN otherwise.
  static double inRange(double v, double min, double max);

  VictronBLE _victron;
  const char* _mac;
  const char* _hexKey;
  const char* _name;
  uint32_t _staleTimeoutMs;

  uint32_t _lastGoodMs;
  bool _hasGoodReading;
  double _batteryVoltageV;
  double _batteryCurrentA;
  double _auxVoltageV;
  double _stateOfChargePct;
  double _timeRemainingS;
  uint32_t _goodReadings;

  static VictronBleSensor* s_instance;
};

#endif  // VICTRON_BLE_SENSOR_H

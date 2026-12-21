#include "VictronBleSensor.h"

VictronBleSensor* VictronBleSensor::s_instance = NULL;

// Plausibility limits. VictronBLE does not flag Victron's "not available"
// raw codes, it decodes them as numbers - these ranges are what turns them
// back into NAN:
//   voltage 0x7FFF  -> 327.67 V   (outside 0..70 V)
//   SOC     0x3FF   -> 102.3 %    (outside 0..100 %)
//   TTG     0xFFFF  -> 65535 min  (excluded explicitly)
// 70 V covers every SmartShunt/BMV system voltage (12/24/48 V). A reading of
// exactly 0 V is rejected too: the shunt is powered by the battery it
// measures, and VictronBLE reports 0 for the aux voltage when the aux input
// is in midpoint or temperature mode.
static const double MaxVoltageV = 70.0;
static const double MaxCurrentA = 2000.0;  // largest SmartShunt rating
static const uint16_t TimeRemainingNA = 0xFFFF;

VictronBleSensor::VictronBleSensor(const char* mac, const char* hexKey, const char* name,
                                    uint32_t staleTimeoutMs)
    : _victron(),
      _mac(mac),
      _hexKey(hexKey),
      _name(name),
      _staleTimeoutMs(staleTimeoutMs),
      _lastGoodMs(0),
      _hasGoodReading(false),
      _batteryVoltageV(NAN),
      _batteryCurrentA(NAN),
      _auxVoltageV(NAN),
      _stateOfChargePct(NAN),
      _timeRemainingS(NAN),
      _goodReadings(0) {}

bool VictronBleSensor::setup() {
  s_instance = this;

  if (!_victron.begin()) return false;

  _victron.setCallback(&VictronBleSensor::onData);
  if (!_victron.addDevice(_name, _mac, _hexKey, DEVICE_TYPE_BATTERY_MONITOR)) return false;

  return true;
}

void VictronBleSensor::loop() { _victron.loop(); }

double VictronBleSensor::inRange(double v, double min, double max) {
  return (!isnan(v) && v >= min && v <= max) ? v : NAN;
}

void VictronBleSensor::update(const VictronBatteryData& data) {
  // 0 V excluded (see above); the smallest step VictronBLE reports is 0.01 V.
  _batteryVoltageV = inRange(data.voltage, 0.01, MaxVoltageV);
  _batteryCurrentA = inRange(data.current, -MaxCurrentA, MaxCurrentA);
  _auxVoltageV = inRange(data.auxVoltage, 0.01, MaxVoltageV);
  _stateOfChargePct = inRange(data.soc, 0.0, 100.0);
  _timeRemainingS =
      (data.remainingMinutes == TimeRemainingNA) ? NAN : data.remainingMinutes * 60.0;

  _lastGoodMs = millis();
  _hasGoodReading = true;
  if (_goodReadings < 0xFFFFFFFFUL) _goodReadings++;
}

bool VictronBleSensor::isValid() const {
  if (!_hasGoodReading) return false;
  return (uint32_t)(millis() - _lastGoodMs) <= _staleTimeoutMs;
}

double VictronBleSensor::batteryVoltage() const { return isValid() ? _batteryVoltageV : NAN; }

double VictronBleSensor::batteryCurrent() const { return isValid() ? _batteryCurrentA : NAN; }

double VictronBleSensor::auxVoltage() const { return isValid() ? _auxVoltageV : NAN; }

double VictronBleSensor::stateOfCharge() const { return isValid() ? _stateOfChargePct : NAN; }

double VictronBleSensor::timeRemainingSeconds() const {
  return isValid() ? _timeRemainingS : NAN;
}

void VictronBleSensor::onData(const VictronDevice* device) {
  if (s_instance == NULL || device == NULL) return;
  if (device->deviceType != DEVICE_TYPE_BATTERY_MONITOR) return;

  s_instance->update(device->battery);
}

/*
 * XDB401 Sensor Library - Host Test
 * Created by Don Gibson, Greybeard Precision Studio
 * Copyright (c) 2026 Don Gibson, Greybeard Precision Studio
 * SPDX-License-Identifier: MIT
 *
 * You're welcome to use, modify, and share this code.
 * When distributing this code or substantial portions of it,
 * including modified versions or code incorporated into another
 * project, please retain this attribution and the licence notice.
 */
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

#include <Wire.h>
#include "../../src/XDB401.h"

TestWire Wire;

// Encode physical units into the same signed, big-endian bytes as the sensor.
void setReading(float pressureKpa, int16_t temperatureRaw) {
  int32_t raw = static_cast<int32_t>(std::round(pressureKpa * 8388608.0f / 200.0f));
  uint32_t bits = static_cast<uint32_t>(raw) & 0xFFFFFF;
  Wire.bytes[0] = bits >> 16;
  Wire.bytes[1] = bits >> 8;
  Wire.bytes[2] = bits;
  uint16_t temperature = static_cast<uint16_t>(temperatureRaw);
  Wire.bytes[3] = temperature >> 8;
  Wire.bytes[4] = temperature;
}

int main() {
  using Result = XDB401::ReadResult;
  XDB401 sensor;
  XDB401::Measurement measurement{123, 456, 789};

  Wire.failBegin = true;
  assert(!sensor.begin());
  Wire.failBegin = false;
  assert(sensor.begin());
  setReading(-0.07f, -384); // -1.5 C before the configured correction.

  // Nine successful reads are not enough, and failures must not count.
  for (int i = 0; i < 9; ++i) assert(sensor.read(measurement) == Result::Zeroing);
  assert(measurement.pressureKpa == 123 && measurement.temperatureC == 456 &&
         measurement.pressureRawKpa == 789);
  Wire.failCommand = true;
  assert(sensor.read(measurement) == Result::CommandNotAcknowledged);
  Wire.failCommand = false;
  Wire.failRegister = true;
  assert(sensor.read(measurement) == Result::RegisterReadFailed);
  Wire.failRegister = false;
  assert(sensor.read(measurement) == Result::Ok);
  assert(measurement.pressureKpa == 0);
  assert(std::fabs(measurement.pressureRawKpa) < 0.0001f);
  assert(std::fabs(measurement.temperatureC - (XDB401_TEMPERATURE_OFFSET_C - 1.5f)) < 0.0001f);

  // The newest of 10 samples has weight 10 out of the total weight of 55.
  setReading(0.59f, -384);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.12f) < 0.0001f);
  assert(std::fabs(measurement.pressureRawKpa - 0.66f) < 0.0001f);
  setReading(-0.07f, -384);
  for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);

  // A second instance must start its own calibration and not reset the first.
  XDB401 other;
  assert(other.begin());
  setReading(2, 0);
  assert(other.read(measurement) == Result::Zeroing);
  setReading(-0.03f, 0);
  for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
  assert(measurement.pressureKpa == 0);
  assert(std::fabs(measurement.pressureRawKpa - 0.04f) < 0.0001f);
  setReading(-0.11f, 0);
  for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
  assert(measurement.pressureKpa == 0);
  assert(std::fabs(measurement.pressureRawKpa + 0.04f) < 0.0001f);

  // Test hysteresis on both sides: 0.08 stays zero until 0.12 is reached,
  // then remains visible at 0.08 before returning to zero at 0.04.
  for (int sign = 1; sign >= -1; sign -= 2) {
    setReading(-0.07f + sign * 0.08f, 0);
    for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
    assert(measurement.pressureKpa == 0);
    setReading(-0.07f + sign * 0.12f, 0);
    for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
    assert(std::fabs(measurement.pressureKpa - sign * 0.12f) < 0.0001f);
    setReading(-0.07f + sign * 0.08f, 0);
    for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
    assert(std::fabs(measurement.pressureKpa - sign * 0.08f) < 0.0001f);
    setReading(-0.07f + sign * 0.04f, 0);
    for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
    assert(measurement.pressureKpa == 0);
  }

  // Pressures outside the deadband remain signed and retain their magnitude.
  setReading(0.13f, 0);
  for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.2f) < 0.0001f);
  setReading(-0.27f, 0);
  for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa + 0.2f) < 0.0001f);

  // Re-zeroing starts a fresh calibration without initializing the bus.
  Wire.failBegin = true;
  sensor.zero();
  setReading(1.0f, 0);
  for (int i = 0; i < 9; ++i) assert(sensor.read(measurement) == Result::Zeroing);
  Wire.failRegister = true;
  assert(sensor.read(measurement) == Result::RegisterReadFailed);
  Wire.failRegister = false;
  assert(sensor.read(measurement) == Result::Ok);
  assert(measurement.pressureKpa == 0 && std::fabs(measurement.pressureRawKpa) < 0.0001f);
  setReading(1.08f, 0);
  for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
  assert(measurement.pressureKpa == 0); // Re-zero resets the hysteresis state.
  setReading(1.16f, 0);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureRawKpa - 0.16f) < 0.0001f);
  assert(measurement.pressureKpa == 0); // First filtered step is below 0.10 kPa.

  // Reinitialization also requires a fresh ambient-pressure calibration.
  Wire.failBegin = false;
  assert(sensor.begin());
  assert(sensor.read(measurement) == Result::Zeroing);

  // Calibration always uses ten weighted samples, even with a shorter
  // averaging window. Reconfiguration restarts calibration.
  assert(sensor.configureFilter(1, 0.0f, 0.0f));
  setReading(0.0f, 0);
  for (int i = 0; i < 9; ++i) assert(sensor.read(measurement) == Result::Zeroing);
  setReading(0.55f, 0);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.45f) < 0.0001f);
  setReading(0.2f, 0);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.1f) < 0.0001f);

  // Invalid settings leave the current calibration and filter unchanged.
  assert(!sensor.configureFilter(0, 0.1f, 0.05f));
  assert(!sensor.configureFilter(101, 0.1f, 0.05f));
  assert(!sensor.configureFilter(1, -0.1f, 0.0f));
  assert(!sensor.configureFilter(1, 0.1f, -0.05f));
  assert(!sensor.configureFilter(1, 0.05f, 0.1f));
  assert(!sensor.configureFilter(1, std::numeric_limits<float>::quiet_NaN(), 0.0f));
  assert(!sensor.configureFilter(1, 0.1f, std::numeric_limits<float>::infinity()));
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.1f) < 0.0001f);

  // Longer windows publish after calibration, using the available samples.
  assert(sensor.configureFilter(20, 0.0f, 0.0f));
  setReading(0.0f, 0);
  for (int i = 0; i < 9; ++i) assert(sensor.read(measurement) == Result::Zeroing);
  setReading(0.55f, 0);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa) < 0.0001f);
  setReading(0.2f, 0);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - (1.0f / 60.0f)) < 0.0001f);

  assert(sensor.configureFilter(1, 0.2f, 0.1f));
  setReading(0.0f, 0);
  for (int i = 0; i < 9; ++i) assert(sensor.read(measurement) == Result::Zeroing);
  assert(sensor.read(measurement) == Result::Ok);
  setReading(0.15f, 0);
  assert(sensor.read(measurement) == Result::Ok && measurement.pressureKpa == 0);
  setReading(0.25f, 0);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.25f) < 0.0001f);
  setReading(0.15f, 0);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.15f) < 0.0001f);
  setReading(0.05f, 0);
  assert(sensor.read(measurement) == Result::Ok && measurement.pressureKpa == 0);

  // The maximum window is valid and does not alter the other instance.
  assert(sensor.configureFilter(XDB401::MAX_PRESSURE_WINDOW_SIZE, 0.2f, 0.1f));
  setReading(2, 0);
  for (int i = 0; i < 8; ++i) assert(other.read(measurement) == Result::Zeroing);
  assert(other.read(measurement) == Result::Ok);
  setReading(2.15f, 0);
  for (int i = 0; i < 10; ++i) assert(other.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.15f) < 0.0001f);

  // Sensor settings apply per instance and restart calibration.
  assert(sensor.configureFilter(1, 0.0f, 0.0f));
  assert(sensor.configureSensor(400.0f, -2.0f));
  setReading(1.0f, -384);
  for (int i = 0; i < 9; ++i) assert(sensor.read(measurement) == Result::Zeroing);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.temperatureC + 3.5f) < 0.0001f);
  setReading(2.0f, -384);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureRawKpa - 2.0f) < 0.0001f);
  assert(std::fabs(measurement.pressureKpa - 2.0f) < 0.0001f);
  assert(other.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.temperatureC - (XDB401_TEMPERATURE_OFFSET_C - 1.5f)) < 0.0001f);

  // Invalid sensor settings preserve both configuration and calibration.
  assert(!sensor.configureSensor(0.0f, 0.0f));
  assert(!sensor.configureSensor(-1.0f, 0.0f));
  assert(!sensor.configureSensor(std::numeric_limits<float>::infinity(), 0.0f));
  assert(!sensor.configureSensor(std::numeric_limits<float>::max(), 0.0f));
  assert(!sensor.configureSensor(200.0f, std::numeric_limits<float>::quiet_NaN()));
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureRawKpa - 2.0f) < 0.0001f);
  assert(std::fabs(measurement.temperatureC + 3.5f) < 0.0001f);

  assert(sensor.configureSensor(200.0f, 0.0f));
  for (int i = 0; i < 9; ++i) assert(sensor.read(measurement) == Result::Zeroing);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.temperatureC + 1.5f) < 0.0001f);
}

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
  XDB401::Measurement measurement{123, 456};

  Wire.failBegin = true;
  assert(!sensor.begin());
  Wire.failBegin = false;
  assert(sensor.begin());
  setReading(-0.07f, -384); // -1.5 C before the configured correction.

  // Nine successful reads are not enough, and failures must not count.
  for (int i = 0; i < 9; ++i) assert(sensor.read(measurement) == Result::Zeroing);
  assert(measurement.pressureKpa == 123 && measurement.temperatureC == 456);
  Wire.failCommand = true;
  assert(sensor.read(measurement) == Result::CommandNotAcknowledged);
  Wire.failCommand = false;
  Wire.failRegister = true;
  assert(sensor.read(measurement) == Result::RegisterReadFailed);
  Wire.failRegister = false;
  assert(sensor.read(measurement) == Result::Ok);
  assert(measurement.pressureKpa == 0);
  assert(std::fabs(measurement.temperatureC - (XDB401_TEMPERATURE_OFFSET_C - 1.5f)) < 0.0001f);

  // The newest of 10 samples has weight 10 out of the total weight of 55.
  setReading(0.48f, -384);
  assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.1f) < 0.0001f);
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
  setReading(-0.11f, 0);
  for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
  assert(measurement.pressureKpa == 0);

  // Pressures outside the deadband remain signed and retain their magnitude.
  setReading(0.13f, 0);
  for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa - 0.2f) < 0.0001f);
  setReading(-0.27f, 0);
  for (int i = 0; i < 10; ++i) assert(sensor.read(measurement) == Result::Ok);
  assert(std::fabs(measurement.pressureKpa + 0.2f) < 0.0001f);

  // Reinitialization requires a fresh ambient-pressure calibration.
  assert(sensor.begin());
  assert(sensor.read(measurement) == Result::Zeroing);
}
